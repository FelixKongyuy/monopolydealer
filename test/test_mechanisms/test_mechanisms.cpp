// Unit tests for the lift, roller, carousel and tray colours.
// Run on a laptop with:  pio test -e native

#include <unity.h>

#include "../mocks/FakeMotion.h"
#include "StepperCarousel.h"
#include "StepperLift.h"
#include "StepperRoller.h"
#include "TrayColors.h"
#include "config/calibration.h"

namespace {

// The real tray colours and match settings from calibration.h.
constexpr uint8_t kTarget = 3;  // the $20 tray

// Reading exactly on a tray's colour (clear = 1000, so RGB/C = RGB).
ColorReading trayReading(uint8_t tray) {
  return ColorReading{static_cast<uint16_t>(kTrayColors[tray].red + 0.5f),
                      static_cast<uint16_t>(kTrayColors[tray].green + 0.5f),
                      static_cast<uint16_t>(kTrayColors[tray].blue + 0.5f),
                      1000};
}

const ColorReading kDark{20, 20, 20, 100};  // the gap between patches
// 20 away from $20: too far to count as it, but close enough to slow down.
const ColorReading kNearTarget{386, 369, 221, 1000};
// Halfway between $1 and $20: neither wins by the margin.
const ColorReading kBetween{361, 362, 234, 1000};

uint32_t gNowMs = 0;
uint32_t fakeClock() { return gNowMs; }

CarouselConfig carouselConfig() {
  return CarouselConfig{kCarouselStepIntervalUs,   kCarouselForward,
                        kCarouselBurstSteps,       kCarouselFineSteps,
                        kCarouselFineRange,        kCarouselFineSweeps,
                        kCarouselFineCooldownSteps, kCarouselRequiredMatches,
                        kCarouselNearDistance,     kCarouselSearchTimeoutMs,
                        kCarouselMaxSearchSteps,   kTrayColors,
                        kTrayColorMatch,           fakeClock};
}

struct CarouselRig {
  FakeStepper motor;
  FakeColorSensor sensor;
  StepperCarousel carousel;

  explicit CarouselRig(const CarouselConfig& config = carouselConfig())
      : carousel(motor, sensor, config) {
    gNowMs = 0;
    carousel.begin();
    carousel.startHoming();
  }

  void runUntilIdle() {
    for (int i = 0; i < 20000 && carousel.isBusy(); ++i) carousel.update();
  }

  void search(uint8_t slot) {
    carousel.moveToSlot(slot, Station::Output);
    runUntilIdle();
  }
};

// A colour sensor that reads the target's colour only while the carousel is
// between patchStart and patchEnd (forward steps, from the motor's moves),
// and dark everywhere else. Lets the centring be checked against a real
// patch position.
class PatchSensor final : public IColorSensor {
 public:
  PatchSensor(const FakeStepper& motor, int32_t start, int32_t end)
      : motor_(motor), start_(start), end_(end) {}
  Result begin() override { return Result::Ok; }
  void update() override {
    if (!pending_) return;
    pending_ = false;
    ready_ = true;
  }
  Result requestReading() override {
    pending_ = true;
    ready_ = false;
    ++requests;
    return Result::Ok;
  }
  bool readingReady() const override { return ready_; }
  ColorReading lastReading() const override {
    const int32_t p = position();
    return p >= start_ && p <= end_ ? trayReading(kTarget) : kDark;
  }
  Result lastResult() const override { return Result::Ok; }
  bool billPresent() const override { return false; }

  int32_t position() const {
    int32_t p = 0;
    for (int32_t m : motor_.moves) p += m;
    return p;
  }
  int requests = 0;

 private:
  const FakeStepper& motor_;
  int32_t start_;
  int32_t end_;
  bool pending_ = false;
  bool ready_ = false;
};

CarouselConfig centringConfig() {
  CarouselConfig config = carouselConfig();
  config.edgeSteps = 4;
  config.backlashSteps = 16;
  config.maxPatchSteps = 400;
  return config;
}

struct PatchRig {
  FakeStepper motor;
  PatchSensor sensor;
  StepperCarousel carousel;

  PatchRig(int32_t start, int32_t end,
           const CarouselConfig& config = centringConfig())
      : sensor(motor, start, end), carousel(motor, sensor, config) {
    gNowMs = 0;
    carousel.begin();
    carousel.startHoming();
  }

  void search(uint8_t slot) {
    carousel.moveToSlot(slot, Station::Output);
    for (int i = 0; i < 50000 && carousel.isBusy(); ++i) carousel.update();
  }
};

}  // namespace

void setUp() {}
void tearDown() {}

// ---------- Tray colours ----------

void test_classify_every_tray() {
  for (uint8_t tray = 0; tray < kSlotCount; ++tray) {
    const TrayMatch match =
        classifyTray(trayReading(tray), kTrayColors, kTrayColorMatch);
    TEST_ASSERT_EQUAL_INT8(tray, match.tray);
    TEST_ASSERT_TRUE(match.best <= 15.0f);
    TEST_ASSERT_TRUE(match.margin >= 6.0f);
  }
}

void test_classify_brightness_does_not_matter() {
  // Same colour, twice the light.
  const ColorReading r = trayReading(kTarget);
  const ColorReading bright{static_cast<uint16_t>(r.red * 2),
                            static_cast<uint16_t>(r.green * 2),
                            static_cast<uint16_t>(r.blue * 2), 2000};
  TEST_ASSERT_EQUAL_INT8(kTarget,
                         classifyTray(bright, kTrayColors, kTrayColorMatch).tray);
}

void test_classify_dark_or_saturated_is_unknown() {
  const ColorReading r = trayReading(kTarget);
  const ColorReading tooDark{r.red, r.green, r.blue, 249};
  const ColorReading saturated{21000, 100, 100, 20000};
  const TrayMatch dark = classifyTray(tooDark, kTrayColors, kTrayColorMatch);
  TEST_ASSERT_EQUAL_INT8(kUnknownTray, dark.tray);
  TEST_ASSERT_EQUAL_FLOAT(9999.0f, dark.best);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dark.margin);
  TEST_ASSERT_EQUAL_INT8(
      kUnknownTray, classifyTray(saturated, kTrayColors, kTrayColorMatch).tray);
}

void test_classify_needs_distance_and_margin() {
  // Close-ish to $20 but over MAX_DISTANCE.
  TEST_ASSERT_EQUAL_INT8(
      kUnknownTray, classifyTray(kNearTarget, kTrayColors, kTrayColorMatch).tray);
  // Between two trays: no clear winner.
  const TrayMatch between = classifyTray(kBetween, kTrayColors, kTrayColorMatch);
  TEST_ASSERT_EQUAL_INT8(kUnknownTray, between.tray);
  TEST_ASSERT_TRUE(between.margin < 6.0f);
}

// ---------- Lift ----------

void test_lift_raises_then_lowers_by_measured_steps() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, 1});
  lift.begin();

  TEST_ASSERT_TRUE(lift.startRaise() == Result::Ok);
  TEST_ASSERT_TRUE(lift.isBusy());
  TEST_ASSERT_FALSE(lift.isRaised());
  lift.update();
  TEST_ASSERT_FALSE(lift.isBusy());
  TEST_ASSERT_TRUE(lift.isRaised());

  TEST_ASSERT_TRUE(lift.startLower() == Result::Ok);
  lift.update();
  TEST_ASSERT_FALSE(lift.isRaised());

  TEST_ASSERT_EQUAL_INT(2, motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(1650, motor.moves[0]);
  TEST_ASSERT_EQUAL_INT32(-1650, motor.moves[1]);
  TEST_ASSERT_EQUAL_UINT16(2000, motor.lastInterval);
}

void test_lift_direction_can_be_flipped() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, -1});
  lift.begin();
  lift.startRaise();
  TEST_ASSERT_EQUAL_INT32(-1650, motor.moves[0]);
}

void test_lift_already_there_does_nothing() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, 1});
  lift.begin();
  TEST_ASSERT_TRUE(lift.startLower() == Result::Ok);  // already down
  TEST_ASSERT_EQUAL_INT(0, motor.moves.size());
}

void test_lift_stop_mid_move_loses_position() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, 1});
  lift.begin();
  lift.startRaise();
  lift.stop();
  TEST_ASSERT_TRUE(lift.startLower() == Result::HardwareFault);
}

void test_lift_home_lowers_a_full_move_even_when_down() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, 1});
  lift.begin();
  TEST_ASSERT_TRUE(lift.startHomeLower() == Result::Ok);
  TEST_ASSERT_TRUE(lift.isBusy());
  lift.update();
  TEST_ASSERT_FALSE(lift.isRaised());
  TEST_ASSERT_EQUAL_INT(1, motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(-1650, motor.moves[0]);
}

void test_lift_home_clears_lost_position() {
  FakeStepper motor;
  StepperLift lift(motor, LiftConfig{1650, 2000, 1});
  lift.begin();
  lift.startRaise();
  lift.stop();
  TEST_ASSERT_TRUE(lift.startHomeLower() == Result::Ok);
  lift.update();
  TEST_ASSERT_TRUE(lift.startRaise() == Result::Ok);
}

// ---------- Roller ----------

void test_roller_feeds_one_bill_in_measured_steps() {
  FakeStepper motor;
  StepperRoller roller(motor, RollerConfig{7500, 2000, 1});
  roller.begin();

  TEST_ASSERT_TRUE(roller.startFeedOne() == Result::Ok);
  TEST_ASSERT_TRUE(roller.isBusy());
  TEST_ASSERT_TRUE(roller.startFeedOne() == Result::Busy);
  roller.update();
  TEST_ASSERT_FALSE(roller.isBusy());
  TEST_ASSERT_TRUE(roller.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_INT32(7500, motor.moves[0]);
  TEST_ASSERT_EQUAL_UINT16(2000, motor.lastInterval);
}

// ---------- Carousel ----------

void test_carousel_move_before_homing_is_refused() {
  FakeStepper motor;
  FakeColorSensor sensor;
  StepperCarousel carousel(motor, sensor, carouselConfig());
  carousel.begin();
  TEST_ASSERT_TRUE(carousel.moveToSlot(kTarget, Station::Output) ==
                   Result::NotReady);
}

void test_carousel_homing_fails_without_sensor() {
  FakeStepper motor;
  FakeColorSensor sensor;
  sensor.beginResult = Result::HardwareFault;
  StepperCarousel carousel(motor, sensor, carouselConfig());
  TEST_ASSERT_TRUE(carousel.begin() == Result::HardwareFault);
  TEST_ASSERT_TRUE(carousel.startHoming() == Result::HardwareFault);
  TEST_ASSERT_FALSE(carousel.isHomed());
}

void test_carousel_bad_slot_is_refused() {
  CarouselRig r;
  TEST_ASSERT_TRUE(r.carousel.moveToSlot(kSlotCount, Station::Output) ==
                   Result::InvalidArgument);
}

void test_carousel_already_on_tray_needs_three_matches() {
  CarouselRig r;
  r.sensor.readings = {trayReading(kTarget)};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(kTarget, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT(3, r.sensor.requests);  // read 3 times, never moved
  TEST_ASSERT_EQUAL_size_t(0, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT(0, r.motor.releases);  // coils hold on the tray
}

void test_carousel_bursts_forward_until_found() {
  CarouselRig r;
  r.sensor.readings = {kDark, trayReading(0), trayReading(kTarget)};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_size_t(2, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(24, r.motor.moves[0]);
  TEST_ASSERT_EQUAL_INT32(24, r.motor.moves[1]);
  TEST_ASSERT_EQUAL_UINT16(1000, r.motor.lastInterval);
  TEST_ASSERT_EQUAL_UINT32(48, r.carousel.searchSteps());
}

void test_carousel_one_bad_reading_restarts_the_count() {
  CarouselRig r;
  r.sensor.readings = {trayReading(kTarget), trayReading(kTarget), kDark,
                       trayReading(kTarget)};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  // Fine search was already on, so the miss backs up 4 steps.
  TEST_ASSERT_EQUAL_size_t(1, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(-4, r.motor.moves[0]);
  TEST_ASSERT_EQUAL_INT(6, r.sensor.requests);  // 2 + miss + 3 in a row
}

void test_carousel_near_target_switches_to_fine_steps() {
  CarouselRig r;
  r.sensor.readings = {kNearTarget, trayReading(kTarget)};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_size_t(1, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(-4, r.motor.moves[0]);  // fine search starts backward
}

void test_carousel_fine_search_sweeps_then_resumes() {
  CarouselRig r;
  r.sensor.readings.push_back(kNearTarget);
  for (int i = 0; i < 42; ++i) r.sensor.readings.push_back(kDark);
  r.sensor.readings.push_back(kNearTarget);  // repeats from here on
  r.carousel.moveToSlot(kTarget, Station::Output);
  for (int i = 0; i < 20000 && r.motor.moves.size() < 45; ++i) {
    r.carousel.update();
  }
  TEST_ASSERT_EQUAL_size_t(45, r.motor.moves.size());
  // Back to -24, forward to +24, back to -24, forward to +24.
  for (size_t i = 0; i < 6; ++i) TEST_ASSERT_EQUAL_INT32(-4, r.motor.moves[i]);
  for (size_t i = 6; i < 18; ++i) TEST_ASSERT_EQUAL_INT32(4, r.motor.moves[i]);
  for (size_t i = 18; i < 30; ++i) TEST_ASSERT_EQUAL_INT32(-4, r.motor.moves[i]);
  for (size_t i = 30; i < 42; ++i) TEST_ASSERT_EQUAL_INT32(4, r.motor.moves[i]);
  // Inconclusive: forward bursts, and no fine search for 48 forward steps.
  TEST_ASSERT_EQUAL_INT32(24, r.motor.moves[42]);
  TEST_ASSERT_EQUAL_INT32(24, r.motor.moves[43]);  // near, but cooling down
  TEST_ASSERT_EQUAL_INT32(-4, r.motor.moves[44]);  // fine search again
}

void test_carousel_gives_up_after_max_steps() {
  CarouselRig r;
  r.sensor.readings = {kDark};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::HardwareFault);
  TEST_ASSERT_EQUAL_UINT32(8192, r.carousel.searchSteps());
  // 341 bursts of 24 = 8184, then the last 8 steps up to the limit.
  TEST_ASSERT_EQUAL_size_t(342, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(8, r.motor.moves.back());
  TEST_ASSERT_EQUAL_INT(1, r.motor.releases);  // coils off after a fault
  TEST_ASSERT_TRUE(r.carousel.isHomed());      // can search again
}

void test_carousel_gives_up_after_timeout() {
  CarouselRig r;
  r.sensor.readings = {kDark};
  gNowMs = 1000;
  r.carousel.moveToSlot(kTarget, Station::Output);
  for (int i = 0; i < 10; ++i) r.carousel.update();
  gNowMs = 1000 + 179999;
  r.carousel.update();
  TEST_ASSERT_TRUE(r.carousel.isBusy());
  gNowMs = 1000 + 180000;
  r.carousel.update();
  TEST_ASSERT_FALSE(r.carousel.isBusy());
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::HardwareFault);
  TEST_ASSERT_EQUAL_INT(1, r.motor.releases);
}

void test_carousel_read_failure_is_a_fault() {
  CarouselRig r;
  r.sensor.readings = {kDark};
  r.sensor.failOnRead = 2;
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::HardwareFault);
  TEST_ASSERT_EQUAL_size_t(1, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT(1, r.motor.releases);
  // Like the test sketch, the sensor stays faulted until a reset.
  TEST_ASSERT_TRUE(r.carousel.moveToSlot(kTarget, Station::Output) ==
                   Result::HardwareFault);
}

void test_carousel_forward_can_be_flipped() {
  CarouselConfig config = carouselConfig();
  config.forward = -1;
  CarouselRig r(config);
  r.sensor.readings = {kDark, kNearTarget, trayReading(kTarget)};
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_INT32(-24, r.motor.moves[0]);
  TEST_ASSERT_EQUAL_INT32(4, r.motor.moves[1]);  // fine starts the other way
}

void test_carousel_stop_releases_and_unhomes() {
  CarouselRig r;
  r.sensor.readings = {kDark};
  r.carousel.moveToSlot(kTarget, Station::Output);
  r.carousel.update();
  r.carousel.stop();
  TEST_ASSERT_FALSE(r.carousel.isBusy());
  TEST_ASSERT_FALSE(r.carousel.isHomed());
  TEST_ASSERT_EQUAL_INT(1, r.motor.releases);
}

// ---------- Carousel centring ----------

void test_centring_stops_in_the_middle_of_the_patch() {
  PatchRig r(100, 300);  // found near the leading edge, middle is 200
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_INT32_WITHIN(4, 200, r.sensor.position());
}

void test_centring_final_move_is_always_forward() {
  PatchRig r(100, 300);
  r.search(kTarget);
  TEST_ASSERT_EQUAL_INT32(16, r.motor.moves.back());  // backlash approach
}

void test_centring_already_on_the_patch() {
  PatchRig r(-150, 50);  // starts inside the patch, middle is -50
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_INT32_WITHIN(4, -50, r.sensor.position());
}

void test_centring_narrow_patch() {
  PatchRig r(500, 520);
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_INT32_WITHIN(4, 510, r.sensor.position());
}

void test_centring_cuts_off_a_too_wide_patch() {
  CarouselConfig config = centringConfig();
  config.maxPatchSteps = 100;
  PatchRig r(0, 5000, config);
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_TRUE(r.carousel.searchSteps() < 8192);
}

void test_centring_off_stops_at_first_match() {
  PatchRig r(100, 300, carouselConfig());  // edgeSteps = 0
  r.search(kTarget);
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_TRUE(r.sensor.position() >= 100 && r.sensor.position() < 124);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_classify_every_tray);
  RUN_TEST(test_classify_brightness_does_not_matter);
  RUN_TEST(test_classify_dark_or_saturated_is_unknown);
  RUN_TEST(test_classify_needs_distance_and_margin);
  RUN_TEST(test_carousel_move_before_homing_is_refused);
  RUN_TEST(test_carousel_homing_fails_without_sensor);
  RUN_TEST(test_carousel_bad_slot_is_refused);
  RUN_TEST(test_carousel_already_on_tray_needs_three_matches);
  RUN_TEST(test_carousel_bursts_forward_until_found);
  RUN_TEST(test_carousel_one_bad_reading_restarts_the_count);
  RUN_TEST(test_carousel_near_target_switches_to_fine_steps);
  RUN_TEST(test_carousel_fine_search_sweeps_then_resumes);
  RUN_TEST(test_carousel_gives_up_after_max_steps);
  RUN_TEST(test_carousel_gives_up_after_timeout);
  RUN_TEST(test_carousel_read_failure_is_a_fault);
  RUN_TEST(test_carousel_forward_can_be_flipped);
  RUN_TEST(test_carousel_stop_releases_and_unhomes);
  RUN_TEST(test_centring_stops_in_the_middle_of_the_patch);
  RUN_TEST(test_centring_final_move_is_always_forward);
  RUN_TEST(test_centring_already_on_the_patch);
  RUN_TEST(test_centring_narrow_patch);
  RUN_TEST(test_centring_cuts_off_a_too_wide_patch);
  RUN_TEST(test_centring_off_stops_at_first_match);
  RUN_TEST(test_lift_raises_then_lowers_by_measured_steps);
  RUN_TEST(test_lift_direction_can_be_flipped);
  RUN_TEST(test_lift_already_there_does_nothing);
  RUN_TEST(test_lift_stop_mid_move_loses_position);
  RUN_TEST(test_lift_home_lowers_a_full_move_even_when_down);
  RUN_TEST(test_lift_home_clears_lost_position);
  RUN_TEST(test_roller_feeds_one_bill_in_measured_steps);
  return UNITY_END();
}

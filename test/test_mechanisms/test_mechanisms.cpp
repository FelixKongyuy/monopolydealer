// Unit tests for the lift, roller, carousel and tray colours.
// Run on a laptop with:  pio test -e native

#include <unity.h>

#include "../mocks/FakeMotion.h"
#include "StepperCarousel.h"
#include "StepperLift.h"
#include "StepperRoller.h"
#include "TrayColors.h"

namespace {

// Tray n's reference colour is red = 100 + 60n, so neighbours are 60 apart.
constexpr TrayColor kColors[kSlotCount] = {
    {100, 300, 300}, {160, 300, 300}, {220, 300, 300}, {280, 300, 300},
    {340, 300, 300}, {400, 300, 300}, {460, 300, 300},
};

// A reading whose normalised colour is exactly tray n's.
ColorReading trayReading(uint8_t tray) {
  return ColorReading{kColors[tray].red, kColors[tray].green,
                      kColors[tray].blue, 1000};
}

const ColorReading kDark{0, 0, 0, 5};
const ColorReading kBetween{130, 300, 300, 1000};  // 30 from trays 0 and 1

CarouselConfig carouselConfig() {
  return CarouselConfig{4096, 1000, 1, 32, 0, 3, true, kColors, 20, 20};
}

struct CarouselRig {
  FakeStepper motor;
  FakeColorSensor sensor;
  StepperCarousel carousel;

  explicit CarouselRig(const CarouselConfig& config = carouselConfig())
      : carousel(motor, sensor, config) {
    carousel.begin();
  }

  void runUntilIdle() {
    for (int i = 0; i < 5000 && carousel.isBusy(); ++i) carousel.update();
  }

  void homeAt(uint8_t tray) {
    sensor.readings.push_back(trayReading(tray));
    carousel.startHoming();
    runUntilIdle();
  }
};

}  // namespace

void setUp() {}
void tearDown() {}

// ---------- Tray colours ----------

void test_classify_exact_match() {
  TEST_ASSERT_EQUAL_UINT8(3, classifyTray(trayReading(3), kColors, 20, 20));
}

void test_classify_brightness_does_not_matter() {
  // Same colour, half the light.
  const ColorReading dim{140, 150, 150, 500};
  TEST_ASSERT_EQUAL_UINT8(3, classifyTray(dim, kColors, 20, 20));
}

void test_classify_dark_or_between_is_no_tray() {
  TEST_ASSERT_EQUAL_UINT8(kNoTray, classifyTray(kDark, kColors, 20, 20));
  TEST_ASSERT_EQUAL_UINT8(kNoTray, classifyTray(kBetween, kColors, 20, 20));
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

void test_carousel_steps_between_slots() {
  CarouselRig r;
  TEST_ASSERT_EQUAL_INT32(585, r.carousel.stepsBetween(0, 1));
  TEST_ASSERT_EQUAL_INT32(1755, r.carousel.stepsBetween(2, 5));
  TEST_ASSERT_EQUAL_INT32(1755, r.carousel.stepsBetween(5, 1));  // wraps
  TEST_ASSERT_EQUAL_INT32(0, r.carousel.stepsBetween(4, 4));
}

void test_carousel_move_before_homing_is_refused() {
  CarouselRig r;
  TEST_ASSERT_TRUE(r.carousel.moveToSlot(3, Station::Output) ==
                   Result::NotReady);
}

void test_carousel_homing_reads_the_tray_in_place() {
  CarouselRig r;
  r.homeAt(3);
  TEST_ASSERT_TRUE(r.carousel.isHomed());
  TEST_ASSERT_EQUAL_UINT8(3, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT(0, r.motor.moves.size());
}

void test_carousel_homing_creeps_until_it_sees_a_tray() {
  CarouselRig r;
  r.sensor.readings = {kDark, kBetween, trayReading(5)};
  r.carousel.startHoming();
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.isHomed());
  TEST_ASSERT_EQUAL_UINT8(5, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT(2, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(32, r.motor.moves[0]);
}

void test_carousel_centres_after_catching_a_marker_edge() {
  CarouselConfig config = carouselConfig();
  config.edgeToCentreSteps = 40;
  CarouselRig r(config);
  r.sensor.readings = {kDark, trayReading(2)};
  r.carousel.startHoming();
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_INT(2, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(40, r.motor.moves[1]);
}

void test_carousel_homing_gives_up_if_no_tray() {
  CarouselRig r;
  r.sensor.readings = {kDark};
  r.carousel.startHoming();
  r.runUntilIdle();
  TEST_ASSERT_FALSE(r.carousel.isHomed());
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::HardwareFault);
}

void test_carousel_turns_default_amount_and_checks_colour() {
  CarouselRig r;
  r.homeAt(2);
  r.sensor.readings.push_back(trayReading(5));
  TEST_ASSERT_TRUE(r.carousel.moveToSlot(5, Station::Output) == Result::Ok);
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(5, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT(1, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(1755, r.motor.moves[0]);
  TEST_ASSERT_EQUAL_UINT16(1000, r.motor.lastInterval);
}

void test_carousel_corrects_when_it_lands_on_wrong_tray() {
  CarouselRig r;
  r.homeAt(2);
  r.sensor.readings.push_back(trayReading(4));  // fell one short
  r.sensor.readings.push_back(trayReading(5));
  r.carousel.moveToSlot(5, Station::Output);
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(5, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT(2, r.motor.moves.size());
  TEST_ASSERT_EQUAL_INT32(585, r.motor.moves[1]);  // one tray more
}

void test_carousel_gives_up_after_too_many_corrections() {
  CarouselRig r;
  r.homeAt(2);
  r.sensor.readings.push_back(trayReading(4));  // never reaches tray 5
  r.carousel.moveToSlot(5, Station::Output);
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::HardwareFault);
}

void test_carousel_already_there_only_checks() {
  CarouselRig r;
  r.homeAt(4);
  r.sensor.readings.push_back(trayReading(4));
  r.carousel.moveToSlot(4, Station::Output);
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_INT(0, r.motor.moves.size());
}

void test_carousel_turns_the_other_way_if_flipped() {
  CarouselConfig config = carouselConfig();
  config.direction = -1;
  CarouselRig r(config);
  r.homeAt(0);
  r.sensor.readings.push_back(trayReading(1));
  r.carousel.moveToSlot(1, Station::Output);
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_INT32(-585, r.motor.moves[0]);
}

void test_carousel_sensor_failure_is_a_fault() {
  CarouselRig r;
  r.sensor.failRequests = true;
  TEST_ASSERT_TRUE(r.carousel.startHoming() == Result::HardwareFault);
  TEST_ASSERT_FALSE(r.carousel.isBusy());
}

void test_carousel_without_colour_trusts_steps() {
  CarouselConfig config = carouselConfig();
  config.checkColor = false;
  CarouselRig r(config);

  TEST_ASSERT_TRUE(r.carousel.startHoming() == Result::Ok);
  TEST_ASSERT_TRUE(r.carousel.isHomed());
  TEST_ASSERT_EQUAL_UINT8(0, r.carousel.currentSlot());

  r.carousel.moveToSlot(3, Station::Output);
  r.runUntilIdle();
  TEST_ASSERT_TRUE(r.carousel.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(3, r.carousel.currentSlot());
  TEST_ASSERT_EQUAL_INT32(1755, r.motor.moves[0]);

  r.carousel.moveToSlot(3, Station::Output);  // already there
  TEST_ASSERT_FALSE(r.carousel.isBusy());
  TEST_ASSERT_EQUAL_INT(0, r.sensor.requests);  // sensor never used
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_classify_exact_match);
  RUN_TEST(test_classify_brightness_does_not_matter);
  RUN_TEST(test_classify_dark_or_between_is_no_tray);
  RUN_TEST(test_lift_raises_then_lowers_by_measured_steps);
  RUN_TEST(test_lift_direction_can_be_flipped);
  RUN_TEST(test_lift_already_there_does_nothing);
  RUN_TEST(test_lift_stop_mid_move_loses_position);
  RUN_TEST(test_roller_feeds_one_bill_in_measured_steps);
  RUN_TEST(test_carousel_steps_between_slots);
  RUN_TEST(test_carousel_move_before_homing_is_refused);
  RUN_TEST(test_carousel_homing_reads_the_tray_in_place);
  RUN_TEST(test_carousel_homing_creeps_until_it_sees_a_tray);
  RUN_TEST(test_carousel_centres_after_catching_a_marker_edge);
  RUN_TEST(test_carousel_homing_gives_up_if_no_tray);
  RUN_TEST(test_carousel_turns_default_amount_and_checks_colour);
  RUN_TEST(test_carousel_corrects_when_it_lands_on_wrong_tray);
  RUN_TEST(test_carousel_gives_up_after_too_many_corrections);
  RUN_TEST(test_carousel_already_there_only_checks);
  RUN_TEST(test_carousel_turns_the_other_way_if_flipped);
  RUN_TEST(test_carousel_sensor_failure_is_a_fault);
  RUN_TEST(test_carousel_without_colour_trusts_steps);
  return UNITY_END();
}

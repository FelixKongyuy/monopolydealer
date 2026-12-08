// StepperCarousel.h - ICarousel that finds each tray by its colour.
// Owner: Milo.
//
// Step counts alone drift (4096 steps does not land in exactly the same
// place every turn), so moveToSlot() searches for the tray's colour patch
// instead, using the search from sensor-tests/carousel-search unchanged:
//  1. Read the colour with the carousel still. A reading is only taken
//     freshMs after the motor stops (inside the colour sensor driver).
//  2. The target tray: count a match and read again without moving. After
//     requiredMatches in a row, stop with the coils holding. Done.
//  3. Anything else: turn burstSteps forward and read again.
//  4. Fine search: the first reading that is the target, or close to it
//     (within nearDistance, no further than the best tray + 0.1, and a clear
//     margin), switches to fineSteps moves. It first works backward until
//     fineRange steps behind where it was first seen, then forward until
//     fineRange steps past it, fineSweeps times. If it still hasn't matched
//     3 in a row, it goes back to forward bursts and won't switch to fine
//     again for the next fineCooldownSteps forward steps.
//  5. Over searchTimeoutMs, or over maxSearchSteps of travel: the coils are
//     released and the move ends with HardwareFault.
//
// 6. Centring (on when edgeSteps > 0). Step 2 only proves the sensor is
//    somewhere on the patch, usually near an edge. So after the target is
//    confirmed it:
//      a. backs up in 2 x edgeSteps moves until the colour is gone (2 misses
//         in a row), so it is just before the patch;
//      b. creeps forward edgeSteps at a time, recording the first match
//         (edge A) and the last match before 2 misses in a row (edge B).
//         Both edges are measured moving forward, so gear slack is the same
//         for both;
//      c. goes back to backlashSteps before the middle, (A + B) / 2, then
//         forward backlashSteps onto it, so the slack is always taken up the
//         same way;
//      d. checks requiredMatches readings in a row there. Any miss starts
//         the centring again from (a).
//    A patch wider than maxPatchSteps is cut off there. Every step counts
//    towards maxSearchSteps and the timeout, so centring can't loop forever.
//
// Homing only checks that the colour sensor answered: the search finds any
// tray from wherever the carousel is, so no home position is needed.
// Station is ignored: there is only the output roller now.
//
// Plain C++ only, so the laptop tests can run it with fakes. update() also
// updates its motor and its colour sensor.

#pragma once

#include <stdint.h>

#include "ICarousel.h"
#include "IColorSensor.h"
#include "IStepper.h"
#include "Money.h"
#include "TrayColors.h"

struct CarouselConfig {
  uint16_t stepIntervalUs;    // time between steps
  int8_t forward;             // +1 or -1: the carousel's forward direction
  uint8_t burstSteps;         // move between readings while searching
  uint8_t fineSteps;          // move between readings near the target
  int16_t fineRange;          // fine search reach either side of first sighting
  uint8_t fineSweeps;         // back-and-forth sweeps before giving up on fine
  uint8_t fineCooldownSteps;  // forward steps before fine search may restart
  uint8_t requiredMatches;    // readings in a row that must say the target
  float nearDistance;         // close enough to the target to slow down
  uint32_t searchTimeoutMs;   // longest one search may take
  uint32_t maxSearchSteps;    // most steps one search may travel

  // Colour of the patch under each tray, and how to match them.
  const TrayColor* trayColors;  // kSlotCount entries, tray 0 first
  ColorMatchSettings match;

  uint32_t (*nowMs)();  // the clock (millis() on the Arduino)

  // Centring on the patch (step 6). Left out (zero) = off.
  uint8_t edgeSteps;       // forward creep while measuring the edges
  uint8_t backlashSteps;   // last move onto the middle is this far forward
  uint16_t maxPatchSteps;  // widest a patch is allowed to be
};

class StepperCarousel final : public ICarousel {
 public:
  StepperCarousel(IStepper& motor, IColorSensor& sensor,
                  const CarouselConfig& config);

  Result begin() override;
  void update() override;

  Result startHoming() override;
  Result moveToSlot(uint8_t slot, Station station) override;
  void stop() override;

  bool isBusy() const override;
  bool isHomed() const override;
  uint8_t currentSlot() const override;
  Result lastResult() const override;

  // Steps travelled by the last search.
  uint32_t searchSteps() const;

 private:
  enum class State : uint8_t {
    Idle,     // not searching
    Waiting,  // carousel still, waiting for a colour reading
    Moving,   // a burst or fine move is running
  };

  enum class Phase : uint8_t {
    Search,     // steps 1-4: find the target anywhere on its patch
    LeavePatch, // 6a: backing up off the patch
    MeasureEdges,  // 6b: creeping forward, recording edges A and B
    GoToMiddle, // 6c: backing up to backlashSteps before the middle
    Verify,     // 6d: on the middle, checking the colour
  };

  void startReading();
  void handleReading();
  void handleCentring(bool isTarget);
  void startCentring();
  void moveBy(int32_t forwardSteps);  // signed, in forward steps
  void startMoveSteps(uint8_t steps);
  void finishMove();
  void fault();
  void finish(Result outcome);

  IStepper& motor_;
  IColorSensor& sensor_;
  CarouselConfig config_;

  State state_;
  bool sensorOk_;
  bool homed_;
  uint8_t currentSlot_;
  uint8_t target_;
  Result lastResult_;

  // Search state, named as in the test sketch.
  int8_t direction_;     // +forward or -forward for the move running now
  uint8_t moveSteps_;    // steps in the move running now
  uint8_t matches_;
  uint32_t moved_;
  uint32_t searchStartMs_;
  bool fine_;
  bool fineForward_;
  int16_t fineOffset_;
  uint8_t fineSweeps_;
  uint8_t fineCooldown_;

  // Centring state. Positions are in forward steps since the search began.
  Phase phase_;
  int32_t position_;
  int32_t edgeA_;
  int32_t edgeB_;
  bool haveEdgeA_;
  uint8_t misses_;     // non-target readings in a row
  int32_t leaveStart_; // where LeavePatch began
  int32_t middle_;
};

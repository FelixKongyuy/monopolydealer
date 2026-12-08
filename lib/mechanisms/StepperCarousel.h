// StepperCarousel.h - ICarousel for the carousel stepper, checked by colour.
// Owner: Milo.
//
// Dead reckoning alone drifts (4096 steps does not land in exactly the same
// place every turn), so every move is checked against the colour marker
// under the tray:
//  1. Turn the default amount: (slots ahead) x stepsPerRev / 7.
//  2. Read the colour under the tray and look it up (classifyTray).
//     - The right tray: done.
//     - A different tray: now we know where we really are, so turn the
//       default amount again from there.
//     - No tray (between markers): turn a small search step and read again,
//       up to one slot's worth of steps. A tray found this way was caught at
//       its edge, so turn edgeToCentreSteps more to centre it.
//  3. Too many corrections, or nothing found: stop with HardwareFault.
//
// Homing works the same way: read the colour, searching forward until any
// tray is recognised. No home switch is needed.
//
// With checkColor off (before the markers are measured), the colour sensor
// is never used: homing assumes tray 0 is in position at power-up, and each
// move trusts the step count.
//
// The carousel only ever turns one way, so gear slack is always taken up on
// the same side. Station is ignored: there is only the output roller now.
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
  int32_t stepsPerRev;        // steps for one full turn
  uint16_t stepIntervalUs;    // time between steps
  int8_t direction;           // +1 or -1: the one way the carousel turns
  int32_t searchStepSize;     // small turn while looking for a marker
  int32_t edgeToCentreSteps;  // extra turn after catching a marker's edge
  uint8_t maxCorrections;     // re-aims allowed before giving up
  bool checkColor;            // false = trust step counts, no colour sensor

  // Colour of the marker under each tray, and how to match them.
  const TrayColor* trayColors;  // kSlotCount entries, tray 0 first
  uint16_t maxColorDistance;
  uint16_t minClear;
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

  // Steps the default move takes to get from one slot to another.
  int32_t stepsBetween(uint8_t from, uint8_t to) const;

 private:
  enum class State : uint8_t {
    Idle,       // not moving (homed or not)
    Turning,    // a default move or a search step is running
    Reading,    // waiting for the colour sensor
    Centring,   // final small turn after catching a marker's edge
  };

  static constexpr uint8_t kAnyTray = 0xFE;  // homing target

  Result startTurn(int32_t steps);
  void startReading();
  void handleReading();
  void finish(Result outcome);
  uint8_t classify(const ColorReading& reading) const;

  IStepper& motor_;
  IColorSensor& sensor_;
  CarouselConfig config_;

  State state_;
  bool homed_;
  uint8_t currentSlot_;
  uint8_t target_;          // slot being moved to, or kAnyTray when homing
  int32_t searchedSteps_;   // search steps since the last marker
  int32_t searchLimit_;
  uint8_t corrections_;
  Result lastResult_;
};

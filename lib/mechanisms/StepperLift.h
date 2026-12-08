// StepperLift.h - ILift for the rack and pinion, driven by one stepper.
// Owner: Felix.
//
// Plain C++ only: it talks to an IStepper, never to pins, so the laptop
// tests can run it with a fake motor. update() also updates its motor.

#pragma once

#include <stdint.h>

#include "ILift.h"
#include "IStepper.h"

struct LiftConfig {
  int32_t raiseSteps;       // steps from down to up
  uint16_t stepIntervalUs;  // time between steps
  int8_t raiseDirection;    // +1 or -1: which way the motor turns to raise
};

class StepperLift final : public ILift {
 public:
  StepperLift(IStepper& motor, const LiftConfig& config);

  Result begin() override;
  void update() override;

  Result startRaise() override;
  Result startLower() override;
  void stop() override;

  // Power-up calibration. The lift has no sensor, so this always drives a
  // full raiseSteps downward. If it is already down, the motor pushes
  // against the bottom for the length of the move, which the 28BYJ-48
  // handles by skipping steps. Clears a lost position.
  Result startHomeLower() override;

  bool isBusy() const override;
  bool isRaised() const override;
  Result lastResult() const override;

 private:
  Result startTo(bool raise);

  IStepper& motor_;
  LiftConfig config_;
  bool moving_;
  bool raised_;       // where the lift is, or is heading
  bool positionLost_; // stop() was called mid-move
  Result lastResult_;
};

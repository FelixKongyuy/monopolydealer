// StepperRoller.h - IRoller for the output roller, driven by one stepper.
// Owner: Milo.
//
// One feed = a fixed number of steps that pushes one whole bill out.
// Plain C++ only, so the laptop tests can run it with a fake motor.
// update() also updates its motor.

#pragma once

#include <stdint.h>

#include "IRoller.h"
#include "IStepper.h"

struct RollerConfig {
  int32_t feedSteps;        // steps that push out one whole bill
  uint16_t stepIntervalUs;  // time between steps
  int8_t feedDirection;     // +1 or -1: which way pushes the bill out
};

class StepperRoller final : public IRoller {
 public:
  StepperRoller(IStepper& motor, const RollerConfig& config);

  Result begin() override;
  void update() override;

  Result startFeedOne() override;
  void stop() override;

  bool isBusy() const override;
  Result lastResult() const override;

 private:
  IStepper& motor_;
  RollerConfig config_;
  bool feeding_;
  Result lastResult_;
};

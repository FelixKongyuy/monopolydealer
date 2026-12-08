#include "StepperLift.h"

StepperLift::StepperLift(IStepper& motor, const LiftConfig& config)
    : motor_(motor),
      config_(config),
      moving_(false),
      raised_(false),
      positionLost_(false),
      lastResult_(Result::Ok) {}

Result StepperLift::begin() {
  // No sensor: the lift must be down at power-up.
  moving_ = false;
  raised_ = false;
  positionLost_ = false;
  lastResult_ = Result::Ok;
  return motor_.begin();
}

void StepperLift::update() {
  motor_.update();
  if (moving_ && !motor_.isBusy()) {
    moving_ = false;
    lastResult_ = Result::Ok;
  }
}

Result StepperLift::startRaise() { return startTo(true); }

Result StepperLift::startLower() { return startTo(false); }

void StepperLift::stop() {
  motor_.stop();
  if (moving_) positionLost_ = true;
  moving_ = false;
}

Result StepperLift::startHomeLower() {
  if (moving_) return Result::Busy;
  positionLost_ = false;
  raised_ = true;  // assume the worst: fully up
  return startTo(false);
}

bool StepperLift::isBusy() const { return moving_; }

bool StepperLift::isRaised() const { return raised_ && !moving_; }

Result StepperLift::lastResult() const { return lastResult_; }

Result StepperLift::startTo(bool raise) {
  if (positionLost_) return Result::HardwareFault;
  if (moving_) return Result::Busy;
  if (raised_ == raise) return Result::Ok;

  const int32_t direction = raise ? config_.raiseDirection
                                  : -config_.raiseDirection;
  const Result started =
      motor_.startMove(direction * config_.raiseSteps, config_.stepIntervalUs);
  if (started != Result::Ok) {
    lastResult_ = started;
    return started;
  }
  raised_ = raise;
  moving_ = true;
  return Result::Ok;
}

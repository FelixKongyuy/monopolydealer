#include "StepperRoller.h"

StepperRoller::StepperRoller(IStepper& motor, const RollerConfig& config)
    : motor_(motor),
      config_(config),
      feeding_(false),
      lastResult_(Result::Ok) {}

Result StepperRoller::begin() {
  feeding_ = false;
  lastResult_ = Result::Ok;
  return motor_.begin();
}

void StepperRoller::update() {
  motor_.update();
  if (feeding_ && !motor_.isBusy()) {
    feeding_ = false;
    lastResult_ = Result::Ok;
  }
}

Result StepperRoller::startFeedOne() {
  if (feeding_) return Result::Busy;
  const Result started = motor_.startMove(
      config_.feedDirection * config_.feedSteps, config_.stepIntervalUs);
  if (started != Result::Ok) {
    lastResult_ = started;
    return started;
  }
  feeding_ = true;
  return Result::Ok;
}

void StepperRoller::stop() {
  motor_.stop();
  feeding_ = false;
}

bool StepperRoller::isBusy() const { return feeding_; }

Result StepperRoller::lastResult() const { return lastResult_; }

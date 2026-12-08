#include "Uln2003Stepper.h"

#include <Arduino.h>

namespace {

// Which of IN1-IN4 are on for each half-step.
constexpr uint8_t kHalfStep[8][4] = {
    {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
    {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1},
};

}  // namespace

Uln2003Stepper::Uln2003Stepper(uint8_t in1, uint8_t in2, uint8_t in3,
                               uint8_t in4, bool holdWhenIdle)
    : pins_{in1, in2, in3, in4},
      holdWhenIdle_(holdWhenIdle),
      phase_(0),
      direction_(1),
      remaining_(0),
      intervalUs_(0),
      lastStepUs_(0) {}

Result Uln2003Stepper::begin() {
  for (uint8_t i = 0; i < 4; ++i) pinMode(pins_[i], OUTPUT);
  release();
  remaining_ = 0;
  return Result::Ok;
}

void Uln2003Stepper::update() {
  if (remaining_ == 0) return;

  const uint32_t now = micros();
  if (now - lastStepUs_ < intervalUs_) return;
  lastStepUs_ = now;  // one step per update, even if the loop ran late

  phase_ = static_cast<uint8_t>((phase_ + (direction_ > 0 ? 1 : 7)) & 7);
  writePhase();

  if (--remaining_ == 0 && !holdWhenIdle_) release();
}

Result Uln2003Stepper::startMove(int32_t steps, uint16_t stepIntervalUs) {
  if (remaining_ != 0) return Result::Busy;
  if (stepIntervalUs == 0) return Result::InvalidArgument;
  if (steps == 0) return Result::Ok;

  direction_ = steps > 0 ? 1 : -1;
  remaining_ = steps > 0 ? steps : -steps;
  intervalUs_ = stepIntervalUs;
  writePhase();  // power the coils where the motor already is
  lastStepUs_ = micros();
  return Result::Ok;
}

void Uln2003Stepper::stop() {
  remaining_ = 0;
  if (!holdWhenIdle_) release();
}

bool Uln2003Stepper::isBusy() const { return remaining_ != 0; }

int32_t Uln2003Stepper::stepsRemaining() const { return remaining_; }

void Uln2003Stepper::writePhase() {
  for (uint8_t i = 0; i < 4; ++i) {
    digitalWrite(pins_[i], kHalfStep[phase_][i] ? HIGH : LOW);
  }
}

void Uln2003Stepper::release() {
  for (uint8_t i = 0; i < 4; ++i) digitalWrite(pins_[i], LOW);
}

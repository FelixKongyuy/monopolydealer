// Uln2003Stepper.h - IStepper for a 28BYJ-48 on a ULN2003 driver board.
// Owner: Felix.
//
// Half-step drive: 8 coil patterns per cycle, about 4096 steps per turn.
// The driver board's LEDs A-D show IN1-IN4.
//
// Arduino-only: lives in lib/drivers so the laptop tests never compile it.

#pragma once

#include <stdint.h>

#include "IStepper.h"

class Uln2003Stepper final : public IStepper {
 public:
  // holdWhenIdle keeps the coils powered after a move so the motor holds its
  // position against a load (the lift), or so it stays put between moves
  // (the carousel). It uses power and warms the motor, so the roller leaves
  // it off.
  Uln2003Stepper(uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4,
                 bool holdWhenIdle);

  Result begin() override;
  void update() override;

  Result startMove(int32_t steps, uint16_t stepIntervalUs) override;
  void stop() override;
  void release() override;

  bool isBusy() const override;
  int32_t stepsRemaining() const override;

 private:
  void writePhase();

  uint8_t pins_[4];
  bool holdWhenIdle_;
  uint8_t phase_;          // 0-7, position in the half-step pattern
  int8_t direction_;       // +1 or -1
  int32_t remaining_;      // steps left in this move
  uint16_t intervalUs_;
  uint32_t lastStepUs_;
};

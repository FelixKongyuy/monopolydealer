// IStepper.h - one stepper motor (28BYJ-48 on a ULN2003 driver board).
// Owner: Felix. Driver: Uln2003Stepper.
//
// A stepper has no speed input. It moves one fixed step each time it is
// told to, so:
//  - how FAR it moves = how many steps (4096 half-steps is about one turn)
//  - how FAST it moves = the time between steps (stepIntervalUs)
//
// Contract:
//  - begin() once in setup(). update() every loop(); never blocks. Each
//    update() takes at most one step, once the step interval has passed.
//  - startMove(steps, stepIntervalUs) starts a move and returns at once.
//    Positive steps turn one way, negative steps the other. Returns Busy if
//    a move is already running and InvalidArgument if stepIntervalUs is 0.
//    steps == 0 is Ok and finishes straight away.
//  - isBusy() is true until every step is done. stop() ends a move at once.
//  - release() turns every coil off, so the motor no longer holds.

#pragma once

#include <stdint.h>

#include "Types.h"

class IStepper {
 public:
  virtual Result begin() = 0;
  virtual void update() = 0;

  virtual Result startMove(int32_t steps, uint16_t stepIntervalUs) = 0;
  virtual void stop() = 0;
  virtual void release() = 0;

  virtual bool isBusy() const = 0;
  virtual int32_t stepsRemaining() const = 0;

 protected:
  ~IStepper() = default;
};

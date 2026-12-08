// ILift.h - the rack and pinion that raises the roller wheel onto a bill.
// Owner: Felix. Implementation: StepperLift.
//
// Contract:
//  - begin() once in setup(). update() every loop(); never blocks.
//  - The lift has no position sensor, so it must be DOWN at power-up.
//  - startRaise() / startLower() start a move and return at once. They
//    return Busy while a move runs, and Ok with nothing to do if the lift is
//    already there.
//  - isRaised() is true once a raise has finished and false as soon as a
//    lower starts.
//  - startHomeLower() drives a full move down whatever the lift thinks its
//    position is, so it always ends at the bottom. Use it at power-up and
//    after every bill. It also clears a lost position.
//  - stop() halts the motor. The lift no longer knows where it is, so every
//    later command returns HardwareFault until the board restarts.

#pragma once

#include "Types.h"

class ILift {
 public:
  virtual Result begin() = 0;
  virtual void update() = 0;

  virtual Result startRaise() = 0;
  virtual Result startLower() = 0;
  virtual Result startHomeLower() = 0;
  virtual void stop() = 0;

  virtual bool isBusy() const = 0;
  virtual bool isRaised() const = 0;
  virtual Result lastResult() const = 0;

 protected:
  ~ILift() = default;
};

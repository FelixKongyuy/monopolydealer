// IColorSensor.h - reads the colour marker under the carousel tray that is
// in position. Owner: Osy. Implementation: Tcs34725ColorSensor.
//
// FROZEN v1 (2026-11-15). Change only through a pull request reviewed by
// Felix and by the owner of every module that uses it.
//
// Contract:
//  - begin() once in setup(). Returns HardwareFault if the sensor does not
//    answer on I2C.
//  - update() every loop(). Never blocks.
//  - requestReading() starts one colour measurement, taken only from light
//    gathered after the request. Returns Busy if one is already running and
//    NotReady if the sensor has faulted.
//  - readingReady() becomes true when the measurement is done; lastReading()
//    then returns it. Turning a reading into a tray is classifyTray()'s job
//    (TrayColors.h), not this class's.
//  - lastResult() is Busy while a measurement runs, Ok after a good one and
//    HardwareFault if the read failed (readingReady() stays false).
//  - billPresent() was for the cut input side. Implementations may return
//    false.

#pragma once

#include "Types.h"

class IColorSensor {
 public:
  virtual Result begin() = 0;
  virtual void update() = 0;

  virtual Result requestReading() = 0;
  virtual bool readingReady() const = 0;
  virtual ColorReading lastReading() const = 0;
  virtual Result lastResult() const = 0;

  virtual bool billPresent() const = 0;

 protected:
  ~IColorSensor() = default;
};

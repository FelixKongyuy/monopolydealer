// Tcs34725ColorSensor.h - IColorSensor for the TCS34725 under the carousel.
// Owner: Osy.
//
// Wiring: SDA -> D20, SCL -> D21, VIN -> 5V, GND -> GND. The board's own
// LED lights the patch under the tray.
//
// Same setup and register reads as sensor-tests/carousel-search: 50 ms
// integration, gain 1x, and a direct read of the colour registers so it
// never waits on the library's blocking delay. A reading is taken freshMs
// after requestReading() (110 ms = more than two 50 ms integrations), so
// it never uses light measured while the carousel was still turning.
//
// After a failed read the sensor stays faulted until reset, like the test.
//
// Arduino-only: lives in lib/drivers so the laptop tests never compile it.

#pragma once

#include <stdint.h>

#include <Adafruit_TCS34725.h>

#include "IColorSensor.h"

class Tcs34725ColorSensor final : public IColorSensor {
 public:
  explicit Tcs34725ColorSensor(uint16_t freshMs);

  Result begin() override;
  void update() override;

  Result requestReading() override;
  bool readingReady() const override;
  ColorReading lastReading() const override;
  Result lastResult() const override;

  bool billPresent() const override;

 private:
  bool readRegisters(uint8_t reg, uint8_t count, uint8_t* out);
  bool readColour(ColorReading& reading);

  Adafruit_TCS34725 sensor_;
  uint16_t freshMs_;
  bool ok_;
  bool pending_;
  bool ready_;
  uint32_t requestMs_;
  ColorReading reading_;
  Result lastResult_;
};

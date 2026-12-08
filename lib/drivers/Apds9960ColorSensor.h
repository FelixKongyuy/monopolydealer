// Apds9960ColorSensor.h - IColorSensor for the APDS9960 under the carousel.
// Owner: Osy.
//
// Wiring: SDA -> D20, SCL -> D21, VCC -> 3.3V, GND -> GND. The marker under
// a tray is in the dark, so a white LED next to the sensor (ledPin) lights
// it only while a reading is taken.
//
// A reading always uses light measured after requestReading(), never a
// sample from while the carousel was still turning.
//
// Arduino-only: lives in lib/drivers so the laptop tests never compile it.

#pragma once

#include <stdint.h>

#include <Adafruit_APDS9960.h>

#include "IColorSensor.h"

class Apds9960ColorSensor final : public IColorSensor {
 public:
  explicit Apds9960ColorSensor(uint8_t ledPin);

  Result begin() override;
  void update() override;

  Result requestReading() override;
  bool readingReady() const override;
  ColorReading lastReading() const override;

  bool billPresent() const override;

 private:
  static constexpr uint16_t kIntegrationMs = 50;  // light gathered per sample

  Adafruit_APDS9960 apds_;
  uint8_t ledPin_;
  bool ok_;
  bool pending_;
  bool ready_;
  uint32_t requestMs_;
  ColorReading reading_;
};

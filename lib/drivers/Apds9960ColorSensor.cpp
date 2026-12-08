#include "Apds9960ColorSensor.h"

#include <Arduino.h>

Apds9960ColorSensor::Apds9960ColorSensor(uint8_t ledPin)
    : ledPin_(ledPin),
      ok_(false),
      pending_(false),
      ready_(false),
      requestMs_(0),
      reading_{0, 0, 0, 0} {}

Result Apds9960ColorSensor::begin() {
  pinMode(ledPin_, OUTPUT);
  digitalWrite(ledPin_, LOW);
  ok_ = apds_.begin(kIntegrationMs);
  if (!ok_) return Result::HardwareFault;
  apds_.enableColor(true);
  return Result::Ok;
}

void Apds9960ColorSensor::update() {
  if (!pending_) return;
  // Wait two sample times so the sample was taken entirely after the
  // request, with the LED on and the carousel still.
  if (millis() - requestMs_ < 2u * kIntegrationMs + 5u) return;
  if (!apds_.colorDataReady()) return;

  uint16_t r = 0, g = 0, b = 0, c = 0;
  apds_.getColorData(&r, &g, &b, &c);
  reading_ = ColorReading{r, g, b, c};
  digitalWrite(ledPin_, LOW);
  pending_ = false;
  ready_ = true;
}

Result Apds9960ColorSensor::requestReading() {
  if (!ok_) return Result::NotReady;
  if (pending_) return Result::Busy;
  digitalWrite(ledPin_, HIGH);
  requestMs_ = millis();
  pending_ = true;
  ready_ = false;
  return Result::Ok;
}

bool Apds9960ColorSensor::readingReady() const { return ready_; }

ColorReading Apds9960ColorSensor::lastReading() const { return reading_; }

bool Apds9960ColorSensor::billPresent() const { return false; }

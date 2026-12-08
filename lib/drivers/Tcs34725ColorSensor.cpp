#include "Tcs34725ColorSensor.h"

#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t kAddress = 0x29;
}  // namespace

Tcs34725ColorSensor::Tcs34725ColorSensor(uint16_t freshMs)
    : sensor_(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_1X),
      freshMs_(freshMs),
      ok_(false),
      pending_(false),
      ready_(false),
      requestMs_(0),
      reading_{0, 0, 0, 0},
      lastResult_(Result::NotReady) {}

Result Tcs34725ColorSensor::begin() {
  Wire.begin();
#if defined(WIRE_HAS_TIMEOUT)
  Wire.setWireTimeout(25000, true);
#endif
  ok_ = sensor_.begin();
  lastResult_ = ok_ ? Result::NotReady : Result::HardwareFault;
  return ok_ ? Result::Ok : Result::HardwareFault;
}

void Tcs34725ColorSensor::update() {
  if (!pending_) return;
  if (millis() - requestMs_ < freshMs_) return;

  pending_ = false;
  if (!readColour(reading_)) {
    ok_ = false;
    lastResult_ = Result::HardwareFault;
    return;
  }
  ready_ = true;
  lastResult_ = Result::Ok;
}

Result Tcs34725ColorSensor::requestReading() {
  if (!ok_) return Result::NotReady;
  if (pending_) return Result::Busy;
  requestMs_ = millis();
  pending_ = true;
  ready_ = false;
  lastResult_ = Result::Busy;
  return Result::Ok;
}

bool Tcs34725ColorSensor::readingReady() const { return ready_; }

ColorReading Tcs34725ColorSensor::lastReading() const { return reading_; }

Result Tcs34725ColorSensor::lastResult() const { return lastResult_; }

bool Tcs34725ColorSensor::billPresent() const { return false; }

// ---------- private ----------

// TCS34725: command bit 0x80, auto-increment 0x20.
bool Tcs34725ColorSensor::readRegisters(uint8_t reg, uint8_t count,
                                        uint8_t* out) {
  Wire.beginTransmission(kAddress);
  Wire.write(static_cast<uint8_t>(0xA0 | reg));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kAddress, count) != count) return false;
  for (uint8_t i = 0; i < count; ++i) out[i] = Wire.read();
  return true;
}

// Status register 0x13 (bit 0 = a reading is valid), then CDATAL 0x14
// onward: clear, red, green, blue, low byte first.
bool Tcs34725ColorSensor::readColour(ColorReading& reading) {
  uint8_t status = 0;
  uint8_t data[8];
  if (!readRegisters(0x13, 1, &status) || !(status & 1)) return false;
  if (!readRegisters(0x14, 8, data)) return false;
  reading.clear = static_cast<uint16_t>(data[0] | (data[1] << 8));
  reading.red = static_cast<uint16_t>(data[2] | (data[3] << 8));
  reading.green = static_cast<uint16_t>(data[4] | (data[5] << 8));
  reading.blue = static_cast<uint16_t>(data[6] | (data[7] << 8));
  return true;
}

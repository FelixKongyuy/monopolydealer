// FakeMotion.h - fake motors, colour sensor and mechanisms for laptop tests.
//
// Every fake records what it was asked to do. Moves finish on the next
// update(), so a test runs a whole sequence just by ticking.

#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "ICarousel.h"
#include "IColorSensor.h"
#include "ILift.h"
#include "IRoller.h"
#include "IStepper.h"

// ---------- Low level: one stepper, one colour sensor ----------

class FakeStepper final : public IStepper {
 public:
  Result begin() override { return Result::Ok; }
  void update() override { remaining = 0; }
  Result startMove(int32_t steps, uint16_t stepIntervalUs) override {
    if (remaining != 0) return Result::Busy;
    if (stepIntervalUs == 0) return Result::InvalidArgument;
    moves.push_back(steps);
    lastInterval = stepIntervalUs;
    remaining = steps < 0 ? -steps : steps;
    return Result::Ok;
  }
  void stop() override {
    remaining = 0;
    ++stops;
  }
  void release() override { ++releases; }
  bool isBusy() const override { return remaining != 0; }
  int32_t stepsRemaining() const override { return remaining; }

  std::vector<int32_t> moves;  // every startMove, in order
  uint16_t lastInterval = 0;
  int32_t remaining = 0;
  int stops = 0;
  int releases = 0;
};

// Hands out queued readings one per request, ready on the next update().
// When the queue runs out it keeps returning the last one.
class FakeColorSensor final : public IColorSensor {
 public:
  Result begin() override { return beginResult; }
  void update() override {
    if (!pending_) return;
    pending_ = false;
    if (requests == failOnRead) {
      result_ = Result::HardwareFault;
      return;
    }
    ready_ = true;
    result_ = Result::Ok;
    if (next_ < readings.size()) current_ = readings[next_++];
  }
  Result requestReading() override {
    if (failRequests) return Result::NotReady;
    pending_ = true;
    ready_ = false;
    result_ = Result::Busy;
    ++requests;
    return Result::Ok;
  }
  bool readingReady() const override { return ready_; }
  ColorReading lastReading() const override { return current_; }
  Result lastResult() const override { return result_; }
  bool billPresent() const override { return false; }

  std::vector<ColorReading> readings;
  int requests = 0;
  bool failRequests = false;
  int failOnRead = 0;  // 1 = the first read fails, 0 = never
  Result beginResult = Result::Ok;

 private:
  size_t next_ = 0;
  bool pending_ = false;
  bool ready_ = false;
  Result result_ = Result::NotReady;
  ColorReading current_{0, 0, 0, 0};
};

// ---------- High level: for testing the bank ----------
// All three write to one shared log so a test can check the order:
//   "M3" = carousel moved to slot 3, "U" = lift up, "F" = feed, "D" = down.

class FakeCarousel final : public ICarousel {
 public:
  explicit FakeCarousel(std::string& log) : log_(log) {}
  Result begin() override { return Result::Ok; }
  void update() override {
    if (!busy_) return;
    busy_ = false;
    if (homing_) {
      homing_ = false;
      homed = homeResult == Result::Ok;
      result_ = homeResult;
    } else {
      current = target_;
      result_ = moveResult;
    }
  }
  Result startHoming() override {
    busy_ = true;
    homing_ = true;
    return Result::Ok;
  }
  Result moveToSlot(uint8_t slot, Station) override {
    if (busy_) return Result::Busy;
    if (!homed) return Result::NotReady;
    log_ += "M" + std::to_string(slot) + " ";
    target_ = slot;
    busy_ = true;
    return Result::Ok;
  }
  void stop() override { busy_ = false; }
  bool isBusy() const override { return busy_; }
  bool isHomed() const override { return homed; }
  uint8_t currentSlot() const override { return current; }
  Result lastResult() const override { return result_; }

  bool homed = false;
  uint8_t current = 0;
  Result homeResult = Result::Ok;
  Result moveResult = Result::Ok;

 private:
  std::string& log_;
  bool busy_ = false;
  bool homing_ = false;
  uint8_t target_ = 0;
  Result result_ = Result::Ok;
};

class FakeLift final : public ILift {
 public:
  explicit FakeLift(std::string& log) : log_(log) {}
  Result begin() override { return Result::Ok; }
  void update() override {
    if (!busy_) return;
    busy_ = false;
    raised_ = goingUp_;
  }
  Result startRaise() override {
    if (busy_) return Result::Busy;
    log_ += "U ";
    busy_ = true;
    goingUp_ = true;
    return Result::Ok;
  }
  Result startLower() override {
    if (busy_) return Result::Busy;
    log_ += "D ";
    busy_ = true;
    goingUp_ = false;
    raised_ = false;
    return Result::Ok;
  }
  Result startHomeLower() override {
    if (busy_) return Result::Busy;
    log_ += "H ";
    busy_ = true;
    goingUp_ = false;
    raised_ = false;
    return Result::Ok;
  }
  void stop() override { busy_ = false; }
  bool isBusy() const override { return busy_; }
  bool isRaised() const override { return raised_ && !busy_; }
  Result lastResult() const override { return Result::Ok; }

 private:
  std::string& log_;
  bool busy_ = false;
  bool goingUp_ = false;
  bool raised_ = false;
};

class FakeRoller final : public IRoller {
 public:
  explicit FakeRoller(std::string& log) : log_(log) {}
  Result begin() override { return Result::Ok; }
  void update() override {
    if (!busy_) return;
    busy_ = false;
    ++fed;
    result_ = fed == jamOnFeed ? Result::Jam : Result::Ok;
  }
  Result startFeedOne() override {
    if (busy_) return Result::Busy;
    log_ += "F ";
    busy_ = true;
    return Result::Ok;
  }
  void stop() override { busy_ = false; }
  bool isBusy() const override { return busy_; }
  Result lastResult() const override { return result_; }

  int fed = 0;
  int jamOnFeed = 0;  // 1 = the first feed jams, 0 = never

 private:
  std::string& log_;
  bool busy_ = false;
  Result result_ = Result::Ok;
};

#include "StepperCarousel.h"

StepperCarousel::StepperCarousel(IStepper& motor, IColorSensor& sensor,
                                 const CarouselConfig& config)
    : motor_(motor),
      sensor_(sensor),
      config_(config),
      state_(State::Idle),
      homed_(false),
      currentSlot_(0),
      target_(0),
      searchedSteps_(0),
      searchLimit_(0),
      corrections_(0),
      lastResult_(Result::NotReady) {}

Result StepperCarousel::begin() {
  state_ = State::Idle;
  homed_ = false;
  currentSlot_ = 0;
  lastResult_ = Result::NotReady;
  return motor_.begin();
}

void StepperCarousel::update() {
  motor_.update();
  sensor_.update();

  switch (state_) {
    case State::Idle:
      return;

    case State::Turning:
      if (motor_.isBusy()) return;
      if (config_.checkColor) {
        startReading();
      } else {
        currentSlot_ = target_;  // trust the step count
        finish(Result::Ok);
      }
      return;

    case State::Reading:
      if (sensor_.readingReady()) handleReading();
      return;

    case State::Centring:
      if (!motor_.isBusy()) finish(Result::Ok);
      return;
  }
}

Result StepperCarousel::startHoming() {
  if (isBusy()) return Result::Busy;
  homed_ = false;
  target_ = kAnyTray;
  searchedSteps_ = 0;
  // A full turn plus one slot is enough to pass every marker.
  searchLimit_ = config_.stepsPerRev + config_.stepsPerRev / kSlotCount;
  corrections_ = 0;
  lastResult_ = Result::Ok;
  if (!config_.checkColor) {
    // No sensor: tray 0 must be lined up with the roller at power-up.
    currentSlot_ = 0;
    homed_ = true;
    return Result::Ok;
  }
  startReading();
  return state_ == State::Idle ? lastResult_ : Result::Ok;
}

Result StepperCarousel::moveToSlot(uint8_t slot, Station) {
  if (isBusy()) return Result::Busy;
  if (!homed_) return Result::NotReady;
  if (slot >= kSlotCount) return Result::InvalidArgument;

  target_ = slot;
  searchedSteps_ = 0;
  searchLimit_ = config_.stepsPerRev / kSlotCount;  // one slot's worth
  corrections_ = 0;
  lastResult_ = Result::Ok;

  if (slot == currentSlot_) {
    if (config_.checkColor) startReading();  // already there: just check
  } else {
    const Result started = startTurn(stepsBetween(currentSlot_, slot));
    if (started != Result::Ok) {
      finish(started);
      return started;
    }
  }
  return state_ == State::Idle ? lastResult_ : Result::Ok;
}

void StepperCarousel::stop() {
  motor_.stop();
  state_ = State::Idle;
  homed_ = false;
}

bool StepperCarousel::isBusy() const { return state_ != State::Idle; }

bool StepperCarousel::isHomed() const { return homed_; }

uint8_t StepperCarousel::currentSlot() const { return currentSlot_; }

Result StepperCarousel::lastResult() const { return lastResult_; }

int32_t StepperCarousel::stepsBetween(uint8_t from, uint8_t to) const {
  const int32_t slotsAhead = (to + kSlotCount - from) % kSlotCount;
  // Rounded to the nearest step, so seven moves add up to one turn.
  return (slotsAhead * config_.stepsPerRev + kSlotCount / 2) / kSlotCount;
}

// ---------- private ----------

Result StepperCarousel::startTurn(int32_t steps) {
  const Result started =
      motor_.startMove(config_.direction * steps, config_.stepIntervalUs);
  if (started == Result::Ok) state_ = State::Turning;
  return started;
}

void StepperCarousel::startReading() {
  if (sensor_.requestReading() != Result::Ok) {
    finish(Result::HardwareFault);
    return;
  }
  state_ = State::Reading;
}

void StepperCarousel::handleReading() {
  const uint8_t tray = classify(sensor_.lastReading());

  if (tray == kNoTray) {
    // Between markers: creep forward and look again.
    if (searchedSteps_ >= searchLimit_) {
      homed_ = false;
      finish(Result::HardwareFault);
      return;
    }
    searchedSteps_ += config_.searchStepSize;
    const Result started = startTurn(config_.searchStepSize);
    if (started != Result::Ok) finish(started);
    return;
  }

  const bool caughtEdge = searchedSteps_ > 0;
  searchedSteps_ = 0;
  currentSlot_ = tray;
  homed_ = true;

  if (target_ == kAnyTray || tray == target_) {
    if (caughtEdge && config_.edgeToCentreSteps > 0) {
      const Result started = motor_.startMove(
          config_.direction * config_.edgeToCentreSteps,
          config_.stepIntervalUs);
      if (started != Result::Ok) {
        finish(started);
        return;
      }
      state_ = State::Centring;
      return;
    }
    finish(Result::Ok);
    return;
  }

  // Landed on the wrong tray. We now know where we are, so aim again.
  if (corrections_ >= config_.maxCorrections) {
    finish(Result::HardwareFault);
    return;
  }
  ++corrections_;
  const Result started = startTurn(stepsBetween(tray, target_));
  if (started != Result::Ok) finish(started);
}

void StepperCarousel::finish(Result outcome) {
  lastResult_ = outcome;
  state_ = State::Idle;
}

uint8_t StepperCarousel::classify(const ColorReading& reading) const {
  return classifyTray(reading, config_.trayColors, config_.maxColorDistance,
                      config_.minClear);
}

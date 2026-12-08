#include "StepperCarousel.h"

StepperCarousel::StepperCarousel(IStepper& motor, IColorSensor& sensor,
                                 const CarouselConfig& config)
    : motor_(motor),
      sensor_(sensor),
      config_(config),
      state_(State::Idle),
      sensorOk_(false),
      homed_(false),
      currentSlot_(0),
      target_(0),
      lastResult_(Result::NotReady),
      direction_(config.forward),
      moveSteps_(0),
      matches_(0),
      moved_(0),
      searchStartMs_(0),
      fine_(false),
      fineForward_(false),
      fineOffset_(0),
      fineSweeps_(0),
      fineCooldown_(0),
      phase_(Phase::Search),
      position_(0),
      edgeA_(0),
      edgeB_(0),
      haveEdgeA_(false),
      misses_(0),
      leaveStart_(0),
      middle_(0) {}

Result StepperCarousel::begin() {
  state_ = State::Idle;
  homed_ = false;
  currentSlot_ = 0;
  lastResult_ = Result::NotReady;
  const Result motor = motor_.begin();
  sensorOk_ = sensor_.begin() == Result::Ok;
  return motor != Result::Ok ? motor
                             : (sensorOk_ ? Result::Ok : Result::HardwareFault);
}

void StepperCarousel::update() {
  motor_.update();
  sensor_.update();

  if (state_ == State::Idle) return;

  if (state_ == State::Moving && !motor_.isBusy()) {
    finishMove();
    if (state_ == State::Idle) return;  // the reading couldn't start
  }

  // Same limits as the test: checked on every pass while searching.
  if (config_.nowMs() - searchStartMs_ >= config_.searchTimeoutMs ||
      moved_ >= config_.maxSearchSteps) {
    fault();
    return;
  }

  if (state_ == State::Waiting) {
    if (sensor_.readingReady()) {
      handleReading();
    } else if (sensor_.lastResult() == Result::HardwareFault) {
      sensorOk_ = false;
      fault();
    }
  }
}

Result StepperCarousel::startHoming() {
  if (isBusy()) return Result::Busy;
  homed_ = sensorOk_;
  lastResult_ = sensorOk_ ? Result::Ok : Result::HardwareFault;
  return lastResult_;
}

Result StepperCarousel::moveToSlot(uint8_t slot, Station) {
  if (isBusy()) return Result::Busy;
  if (!homed_) return Result::NotReady;
  if (slot >= kSlotCount) return Result::InvalidArgument;
  if (!sensorOk_) {
    homed_ = false;
    lastResult_ = Result::HardwareFault;
    return lastResult_;
  }

  target_ = slot;
  matches_ = 0;
  moved_ = 0;
  fine_ = false;
  fineOffset_ = 0;
  fineSweeps_ = 0;
  fineCooldown_ = 0;
  direction_ = config_.forward;
  searchStartMs_ = config_.nowMs();
  phase_ = Phase::Search;
  position_ = 0;
  misses_ = 0;
  lastResult_ = Result::Ok;
  startReading();  // read first: it may already be there
  return state_ == State::Idle ? lastResult_ : Result::Ok;
}

void StepperCarousel::stop() {
  motor_.stop();
  motor_.release();
  state_ = State::Idle;
  homed_ = false;
}

bool StepperCarousel::isBusy() const { return state_ != State::Idle; }

bool StepperCarousel::isHomed() const { return homed_; }

uint8_t StepperCarousel::currentSlot() const { return currentSlot_; }

Result StepperCarousel::lastResult() const { return lastResult_; }

uint32_t StepperCarousel::searchSteps() const { return moved_; }

// ---------- private ----------

void StepperCarousel::startReading() {
  if (sensor_.requestReading() != Result::Ok) {
    sensorOk_ = false;
    fault();
    return;
  }
  state_ = State::Waiting;
}

void StepperCarousel::handleReading() {
  const ColorReading reading = sensor_.lastReading();
  const TrayMatch found =
      classifyTray(reading, config_.trayColors, config_.match);

  if (phase_ != Phase::Search) {
    handleCentring(found.tray == static_cast<int8_t>(target_));
    return;
  }

  // One likely target reading starts the fine search, even if still unknown.
  float targetDistance = 9999.0f;
  if (usableReading(reading, config_.match)) {
    targetDistance = distanceToTray(reading, config_.trayColors[target_]);
  }
  const bool isTarget = found.tray == static_cast<int8_t>(target_);
  const bool likelyTarget =
      isTarget || (targetDistance <= config_.nearDistance &&
                   targetDistance <= found.best + 0.1f &&
                   found.margin >= config_.match.minMargin);
  if (!fine_ && !fineCooldown_ && likelyTarget) {
    fine_ = true;
    fineOffset_ = 0;
    fineForward_ = false;
    fineSweeps_ = 0;
  }

  if (isTarget) {
    if (++matches_ >= config_.requiredMatches) {
      if (config_.edgeSteps > 0) {
        startCentring();
        return;
      }
      currentSlot_ = target_;
      finish(Result::Ok);  // coils stay on, holding the tray in place
      return;
    }
    startReading();  // read again without moving
    return;
  }

  matches_ = 0;
  if (fine_) {
    if (!fineForward_ && fineOffset_ <= -config_.fineRange) fineForward_ = true;
    if (fineForward_ && fineOffset_ >= config_.fineRange) {
      if (++fineSweeps_ < config_.fineSweeps) {
        fineForward_ = false;
      } else {
        fine_ = false;
        fineCooldown_ = config_.fineCooldownSteps;
      }
    }
  }
  direction_ = fine_ && !fineForward_ ? static_cast<int8_t>(-config_.forward)
                                      : config_.forward;
  startMoveSteps(fine_ ? config_.fineSteps : config_.burstSteps);
}

// ---------- Centring (step 6) ----------

void StepperCarousel::startCentring() {
  phase_ = Phase::LeavePatch;
  misses_ = 0;
  leaveStart_ = position_;
  moveBy(-2 * static_cast<int32_t>(config_.edgeSteps));
}

void StepperCarousel::handleCentring(bool isTarget) {
  const int32_t edge = config_.edgeSteps;
  const int32_t maxPatch = config_.maxPatchSteps;

  switch (phase_) {
    case Phase::LeavePatch:
      misses_ = isTarget ? 0 : static_cast<uint8_t>(misses_ + 1);
      if (misses_ >= 2 || leaveStart_ - position_ >= maxPatch) {
        phase_ = Phase::MeasureEdges;
        haveEdgeA_ = false;
        misses_ = 0;
        moveBy(edge);
      } else {
        moveBy(-2 * edge);
      }
      return;

    case Phase::MeasureEdges: {
      if (isTarget) {
        if (!haveEdgeA_) {
          edgeA_ = position_;
          haveEdgeA_ = true;
        }
        edgeB_ = position_;
        misses_ = 0;
      } else if (haveEdgeA_) {
        ++misses_;
      }
      const bool wideEnough = haveEdgeA_ && position_ - edgeA_ >= maxPatch;
      if ((haveEdgeA_ && misses_ >= 2) || wideEnough) {
        middle_ = edgeA_ + (edgeB_ - edgeA_) / 2;
        phase_ = Phase::GoToMiddle;
        moveBy(middle_ - config_.backlashSteps - position_);
        return;
      }
      if (!haveEdgeA_ && position_ - leaveStart_ >= maxPatch) {
        // Never saw it again moving forward: search from scratch.
        phase_ = Phase::Search;
        matches_ = 0;
        fine_ = false;
        startReading();
        return;
      }
      moveBy(edge);
      return;
    }

    case Phase::GoToMiddle:
      // Long moves come in pieces; finish the trip back, then approach.
      if (position_ != middle_ - config_.backlashSteps) {
        moveBy(middle_ - config_.backlashSteps - position_);
        return;
      }
      phase_ = Phase::Verify;
      matches_ = 0;
      moveBy(config_.backlashSteps);
      return;

    case Phase::Verify:
      if (position_ != middle_) {
        moveBy(middle_ - position_);
        return;
      }
      if (!isTarget) {
        startCentring();  // slipped off: measure again
        return;
      }
      if (++matches_ >= config_.requiredMatches) {
        currentSlot_ = target_;
        finish(Result::Ok);  // coils stay on, holding the tray in place
        return;
      }
      startReading();
      return;

    case Phase::Search:
      return;
  }
}

void StepperCarousel::moveBy(int32_t forwardSteps) {
  if (forwardSteps == 0) {
    startReading();
    return;
  }
  const int32_t size = forwardSteps < 0 ? -forwardSteps : forwardSteps;
  direction_ = forwardSteps > 0 ? config_.forward
                                : static_cast<int8_t>(-config_.forward);
  startMoveSteps(static_cast<uint8_t>(size > 255 ? 255 : size));
}

void StepperCarousel::startMoveSteps(uint8_t steps) {
  // Never travel past the step limit, so the limit stops it at exactly
  // maxSearchSteps like the test does.
  const uint32_t left = config_.maxSearchSteps - moved_;
  moveSteps_ = steps < left ? steps : static_cast<uint8_t>(left);
  const Result started = motor_.startMove(
      static_cast<int32_t>(direction_) * moveSteps_, config_.stepIntervalUs);
  if (started != Result::Ok) {
    fault();
    return;
  }
  state_ = State::Moving;
}

// Counts the move that just finished, the same way the test counts each
// step: travel, the fine search offset, and the forward cooldown.
void StepperCarousel::finishMove() {
  moved_ += moveSteps_;
  position_ += direction_ == config_.forward ? moveSteps_ : -moveSteps_;
  if (fine_) {
    fineOffset_ = static_cast<int16_t>(
        fineOffset_ + (direction_ == config_.forward ? moveSteps_ : -moveSteps_));
  } else if (direction_ == config_.forward) {
    fineCooldown_ = fineCooldown_ > moveSteps_
                        ? static_cast<uint8_t>(fineCooldown_ - moveSteps_)
                        : 0;
  }
  moveSteps_ = 0;
  startReading();
}

void StepperCarousel::fault() {
  motor_.stop();
  motor_.release();
  finish(Result::HardwareFault);
}

void StepperCarousel::finish(Result outcome) {
  lastResult_ = outcome;
  state_ = State::Idle;
}

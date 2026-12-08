// CarouselBank.cpp - see CarouselBank.h.
// Owner: Aung.

#include "CarouselBank.h"

#include "ChangeMaker.h"

CarouselBank::CarouselBank(ICarousel& carousel, ILift& lift,
                           IRoller& outputRoller)
    : carousel_(carousel),
      lift_(lift),
      roller_(outputRoller),
      ledger_(),
      state_(State::NotStarted),
      lastResult_(Result::NotReady),
      plan_(emptyCounts()),
      slot_(0),
      paidSoFar_(0),
      nowMs_(0),
      retry_(false) {}

Result CarouselBank::begin(const BillCounts& startStock) {
  const Result stock = ledger_.setCounts(startStock);
  if (stock != Result::Ok) {
    lastResult_ = stock;
    return stock;
  }

  plan_ = emptyCounts();
  paidSoFar_ = 0;

  const Result homing = carousel_.startHoming();
  if (homing != Result::Ok) {
    state_ = State::Idle;
    lastResult_ = homing;
    return homing;
  }

  state_ = State::Homing;
  lastResult_ = Result::NotReady;
  return Result::Ok;
}

void CarouselBank::update(uint32_t nowMs) {
  nowMs_ = nowMs;

  switch (state_) {
    case State::NotStarted:
    case State::Idle:
      return;

    case State::Homing:
      if (carousel_.isBusy()) return;
      state_ = State::Idle;
      if (carousel_.isHomed() && carousel_.lastResult() == Result::Ok) {
        lastResult_ = Result::Ok;
      } else {
        // Homing never recognised a tray. Payouts stay NotReady.
        lastResult_ = carousel_.lastResult() == Result::Ok
                          ? Result::HardwareFault
                          : carousel_.lastResult();
      }
      return;

    case State::Moving:
      if (carousel_.isBusy()) return;
      if (carousel_.lastResult() != Result::Ok) {
        finish(carousel_.lastResult());
        return;
      }
      startBill();
      return;

    case State::Feeding: {
      if (lift_.isBusy() || roller_.isBusy()) return;
      Result failed = lift_.lastResult();
      if (failed == Result::Ok) failed = roller_.lastResult();
      if (failed != Result::Ok) {
        finish(failed);
        return;
      }
      const Result lowering = lift_.startHomeLower();
      if (lowering != Result::Ok) {
        finish(lowering);
        return;
      }
      state_ = State::Lowering;
      return;
    }

    case State::Lowering: {
      if (lift_.isBusy()) return;
      if (lift_.lastResult() != Result::Ok) {
        finish(lift_.lastResult());
        return;
      }
      if (retry_) {
        retry_ = false;
        startBill();  // the bill didn't come out: same bill again
        return;
      }

      const Denom d = denomAt(slot_);
      const Result recorded = ledger_.recordDispensed(d);
      if (recorded != Result::Ok) {
        finish(recorded);
        return;
      }
      --plan_.count[slot_];
      paidSoFar_ += valueOf(d);

      if (plan_.count[slot_] > 0) {
        startBill();  // another bill from the same tray, no need to turn
      } else {
        startNextSlot();
      }
      return;
    }

    case State::Parking:
      if (lift_.isBusy()) return;
      state_ = State::Idle;  // lastResult_ already holds the error
      return;
  }
}

bool CarouselBank::canPayOut(int32_t amount) const {
  if (amount <= 0) return false;
  BillCounts plan;
  return makeChange(amount, ledger_.counts(), plan) == Result::Ok;
}

Result CarouselBank::startPayOut(int32_t amount) {
  if (isBusy()) return Result::Busy;
  if (state_ == State::NotStarted || !carousel_.isHomed()) {
    return Result::NotReady;
  }
  if (amount <= 0) return Result::InvalidArgument;

  BillCounts plan;
  const Result planned = makeChange(amount, ledger_.counts(), plan);
  if (planned != Result::Ok) {
    lastResult_ = planned;
    return planned;  // InsufficientStock or CannotMakeAmount, straight away
  }

  plan_ = plan;
  paidSoFar_ = 0;
  lastResult_ = Result::Ok;
  startNextSlot();

  // A command can fail straight away (e.g. the carousel lost its homing).
  // Report that to the caller instead of a job that already ended.
  if (state_ == State::Idle && lastResult_ != Result::Ok) return lastResult_;
  return Result::Ok;
}

Result CarouselBank::startCounting() {
  // Players put bills into the trays by hand, and the menus can't take that
  // input yet, so the bank can't count anything. The menus show an error.
  lastResult_ = Result::NotReady;
  return Result::NotReady;
}

bool CarouselBank::isBusy() const {
  return state_ != State::NotStarted && state_ != State::Idle;
}

Result CarouselBank::lastResult() const { return lastResult_; }

int32_t CarouselBank::countedTotal() const { return 0; }

bool CarouselBank::isReady() const {
  return state_ == State::Idle && carousel_.isHomed();
}

int32_t CarouselBank::paidSoFar() const { return paidSoFar_; }

const Ledger& CarouselBank::ledger() const { return ledger_; }

// ---------- private ----------

void CarouselBank::startNextSlot() {
  // The carousel only turns one way, so look forward from the tray it is on
  // and take the first one that still has bills to pay.
  const uint8_t from = carousel_.currentSlot();
  for (uint8_t ahead = 0; ahead < kSlotCount; ++ahead) {
    const uint8_t slot = static_cast<uint8_t>((from + ahead) % kSlotCount);
    if (plan_.count[slot] == 0) continue;

    slot_ = slot;
    const Result moved = carousel_.moveToSlot(slot_, Station::Output);
    if (moved != Result::Ok) {
      finish(moved);
      return;
    }
    state_ = State::Moving;
    return;
  }
  finish(Result::Ok);  // every bill is out
}

void CarouselBank::startBill() {
  retry_ = false;
  const Result raised = lift_.startRaise();
  if (raised != Result::Ok) {
    finish(raised);
    return;
  }
  state_ = State::Feeding;  // set first so finish() parks the lift
  const Result fed = roller_.startFeedOne();
  if (fed != Result::Ok) finish(fed);
}

void CarouselBank::retryCurrentBill() {
  if (state_ == State::Feeding || state_ == State::Lowering) retry_ = true;
}

void CarouselBank::finish(Result outcome) {
  lastResult_ = outcome;
  plan_ = emptyCounts();
  retry_ = false;
  // Never leave the wheel pressed on a tray: the carousel can't turn safely.
  // A failure mid-bill drives it fully down, even mid-raise, so the next
  // payout starts clean.
  if (state_ == State::Feeding) {
    roller_.stop();
    lift_.stop();
    if (lift_.startHomeLower() == Result::Ok) {
      state_ = State::Parking;
      return;
    }
  }
  state_ = State::Idle;
}

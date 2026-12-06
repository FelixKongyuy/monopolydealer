// IBank.cpp - the CarouselBank class (see CarouselBank.h).
// Owner: Aung.

#include "CarouselBank.h"
#include "IBank.h"
#include "ChangeMaker.h"

CarouselBank::CarouselBank(ICarousel& carousel, IRoller& outputRoller)
    : carousel_(carousel),
      roller_(outputRoller),
      ledger_(),
      state_(State::NotStarted),
      lastResult_(Result::NotReady),
      plan_(emptyCounts()),
      slot_(0),
      paidSoFar_(0) {}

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

void CarouselBank::update() {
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
        // Homing never found the switch. Payouts stay NotReady.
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
      startFeed();
      return;

    case State::Feeding: {
      if (roller_.isBusy()) return;
      const Result fed = roller_.lastResult();
      if (fed != Result::Ok) {
        // Jam, or Empty (the slot ran out even though the Ledger said
        // otherwise). Nothing is recorded for this bill.
        finish(fed);
        return;
      }

      // The bill really left the slot: now it's safe to record it.
      const Denom d = denomAt(slot_);
      const Result recorded = ledger_.recordDispensed(d);
      if (recorded != Result::Ok) {
        finish(recorded);
        return;
      }
      --plan_.count[slot_];
      paidSoFar_ += valueOf(d);

      if (plan_.count[slot_] > 0) {
        startFeed();  // another bill from the same slot, no need to move
      } else {
        startNextSlot();
      }
      return;
    }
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
  slot_ = 0;
  lastResult_ = Result::Ok;
  startNextSlot();

  // A carousel command can fail straight away (e.g. it stopped and lost its
  // homing). Report that to the caller instead of a job that already ended.
  if (state_ == State::Idle && lastResult_ != Result::Ok) return lastResult_;
  return Result::Ok;
}

Result CarouselBank::startCounting() {
  // The input roller and colour sensor were cut from the project, so the
  // bank cannot take bills in. The menus show this as an error.
  lastResult_ = Result::NotReady;
  return Result::NotReady;
}

bool CarouselBank::isBusy() const {
  return state_ == State::Homing || state_ == State::Moving ||
         state_ == State::Feeding;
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
  // Find the next slot (from slot_ upwards) that still has bills to pay.
  while (slot_ < kSlotCount && plan_.count[slot_] == 0) {
    ++slot_;
  }
  if (slot_ >= kSlotCount) {
    finish(Result::Ok);  // every bill is out
    return;
  }

  const Result moved = carousel_.moveToSlot(slot_, Station::Output);
  if (moved != Result::Ok) {
    finish(moved);
    return;
  }
  state_ = State::Moving;
}

void CarouselBank::startFeed() {
  const Result started = roller_.startFeedOne();
  if (started != Result::Ok) {
    finish(started);
    return;
  }
  state_ = State::Feeding;
}

void CarouselBank::finish(Result outcome) {
  lastResult_ = outcome;
  plan_ = emptyCounts();
  state_ = State::Idle;
}
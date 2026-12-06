// CarouselBank.h - the real backend: pays out bills from the carousel.
// Owner: Aung. Replaces SimulatedBank in main.cpp once the carousel and
// output roller drivers exist.
//
// Plain C++ only (no Arduino.h), so it runs in the laptop unit tests with
// FakeCarousel and FakeRoller.
//
// How a payout works:
//  1. makeChange() picks the fewest bills the Ledger's stock allows.
//  2. For each slot in that plan, lowest slot first: turn the carousel to the
//     slot (Station::Output), then feed one bill at a time with the output
//     roller.
//  3. A bill is taken off the Ledger only after the roller reports Ok, so the
//     Ledger always matches what is physically in the slots.
//  4. Any error (Jam, Empty, a carousel fault) stops the payout at once.
//     lastResult() holds the error and paidSoFar() says how much came out.
//
// The input side was cut, so startCounting() always returns NotReady and
// countedTotal() is always 0.
//
// Usage in main.cpp:
//   CarouselBank bank(carousel, outputRoller);
//   setup(): carousel.begin(); outputRoller.begin(); bank.begin(kStartStock);
//   loop():  carousel.update(); outputRoller.update(); bank.update();
// The bank does NOT call the parts' update() itself, the same as every other
// part in main.cpp.

#pragma once

#include <stdint.h>

#include "IBank.h"
#include "ICarousel.h"
#include "IRoller.h"
#include "Ledger.h"
#include "Money.h"
#include "Types.h"

class CarouselBank final : public IBank {
 public:
  CarouselBank(ICarousel& carousel, IRoller& outputRoller);

  // Loads the starting stock into the Ledger and starts homing the carousel.
  // Returns InvalidArgument if a count is over kSlotCapacity, or the error
  // from startHoming(). Payouts return NotReady until homing finishes.
  // Calling it again later re-homes and reloads the stock.
  Result begin(const BillCounts& startStock);

  // Call every loop(), after the carousel's and roller's update(). Never blocks.
  void update();

  // ---------- IBank ----------
  bool canPayOut(int32_t amount) const override;
  Result startPayOut(int32_t amount) override;
  Result startCounting() override;
  bool isBusy() const override;
  Result lastResult() const override;
  int32_t countedTotal() const override;

  // ---------- Extras for main.cpp, the UI and the tests ----------
  bool isReady() const;  // homed and idle, so a payout can start
  int32_t paidSoFar() const;  // dollars paid in the current or last payout
  const Ledger& ledger() const;

 private:
  enum class State : uint8_t {
    NotStarted,  // begin() not called yet
    Homing,      // waiting for the carousel to find slot 0
    Idle,        // ready (or homing failed: see lastResult_)
    Moving,      // turning to slot_
    Feeding,     // the roller is pushing out one bill from slot_
  };

  void startNextSlot();  // move on to the next slot in plan_, or finish
  void startFeed();
  void finish(Result outcome);

  ICarousel& carousel_;
  IRoller& roller_;
  Ledger ledger_;

  State state_;
  Result lastResult_;
  BillCounts plan_;   // bills still to pay out in this payout
  uint8_t slot_;      // the slot being paid out from
  int32_t paidSoFar_;
};
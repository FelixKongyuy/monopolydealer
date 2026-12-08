// CarouselBank.h - the real backend: pays out bills from the carousel.
// Owner: Aung. Replaces SimulatedBank in main.cpp.
//
// Plain C++ only (no Arduino.h), so it runs in the laptop unit tests with
// FakeCarousel, FakeLift and FakeRoller.
//
// How a payout works:
//  1. makeChange() picks the fewest bills the Ledger's stock allows.
//  2. Starting from the tray the carousel is on and going forward (the way
//     it turns), find the next tray with bills to pay, and turn to it. The
//     carousel checks the tray's colour marker when it gets there.
//  3. For each bill from that tray:
//       raise the lift (pushes the roller wheel onto the bill)
//       wait kSettleMs (half a second)
//       run the output roller for one bill
//       lower the lift
//  4. A bill is taken off the Ledger only after the roller reports Ok, so the
//     Ledger always matches what is physically in the trays.
//  5. Repeat from step 2 until every bill is out.
//  6. Any error (a jam, a carousel fault) stops the payout at once. If the
//     lift is up it is lowered first. lastResult() holds the error and
//     paidSoFar() says how much came out.
//
// Players put their own bills into the trays by hand, so startCounting()
// returns NotReady and countedTotal() is 0 until the menus let players
// enter what they put in.
//
// Usage in main.cpp:
//   CarouselBank bank(carousel, lift, outputRoller);
//   setup(): carousel.begin(); lift.begin(); outputRoller.begin();
//            bank.begin(kStartStock);
//   loop():  carousel.update(); lift.update(); outputRoller.update();
//            bank.update(millis());
// The bank does NOT call the parts' update() itself, the same as every other
// part in main.cpp.

#pragma once

#include <stdint.h>

#include "IBank.h"
#include "ICarousel.h"
#include "ILift.h"
#include "IRoller.h"
#include "Ledger.h"
#include "Money.h"
#include "Types.h"

class CarouselBank final : public IBank {
 public:
  // Wait after the lift is up before the roller starts.
  static constexpr uint32_t kSettleMs = 500;

  CarouselBank(ICarousel& carousel, ILift& lift, IRoller& outputRoller);

  // Loads the starting stock into the Ledger and starts homing the carousel.
  // Returns InvalidArgument if a count is over kSlotCapacity, or the error
  // from startHoming(). Payouts return NotReady until homing finishes.
  // Calling it again later re-homes and reloads the stock.
  Result begin(const BillCounts& startStock);

  // Call every loop() with millis(), after the parts' update(). Never blocks.
  void update(uint32_t nowMs);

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
    Homing,      // waiting for the carousel to find out where it is
    Idle,        // ready (or homing failed: see lastResult_)
    Moving,      // turning to slot_
    Raising,     // lift going up onto the bill
    Settling,    // waiting kSettleMs before the roller starts
    Feeding,     // the roller is pushing out one bill from slot_
    Lowering,    // lift going down after a bill
    Parking,     // lowering the lift after an error, then Idle
  };

  void startNextSlot();  // move on to the next tray in plan_, or finish
  void startRaise();
  void finish(Result outcome);

  ICarousel& carousel_;
  ILift& lift_;
  IRoller& roller_;
  Ledger ledger_;

  State state_;
  Result lastResult_;
  BillCounts plan_;   // bills still to pay out in this payout
  uint8_t slot_;      // the tray being paid out from
  int32_t paidSoFar_;
  uint32_t nowMs_;
  uint32_t settleStartMs_;
};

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
//       raise the lift and run the output roller at the same time, so the
//       wheel is already turning when it reaches the bill
//       wait for both to finish
//       lower the lift fully (startHomeLower), resetting its position
//  4. A bill is taken off the Ledger only after the lift is back down. If
//     the player pressed retry (retryCurrentBill) during that bill, it is
//     not counted and the same bill is fed again. There is no bill sensor,
//     so the player is the one who sees a failed bill.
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
  void retryCurrentBill() override;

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
    Feeding,     // lift rising and roller turning, one bill from slot_
    Lowering,    // lift going fully down after a bill
    Parking,     // lowering the lift after an error, then Idle
  };

  void startNextSlot();  // move on to the next tray in plan_, or finish
  void startBill();  // raise the lift and start the roller together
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
  bool retry_;  // feed the current bill again instead of counting it
};

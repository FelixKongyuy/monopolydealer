// Unit tests for CarouselBank's payout sequence and for makeChange().
// Run on a laptop with:  pio test -e native
//
// The log in each test reads:
//   "M3" = carousel turned to tray 3, "U" = lift up, "F" = roller started
//   (at the same time as the lift), "H" = lift driven fully down.

#include <unity.h>

#include <string>

#include "../mocks/FakeMotion.h"
#include "CarouselBank.h"
#include "ChangeMaker.h"

namespace {

BillCounts fullStock() { return BillCounts{{10, 10, 10, 10, 10, 10, 10}}; }

struct Rig {
  std::string log;
  FakeCarousel carousel{log};
  FakeLift lift{log};
  FakeRoller roller{log};
  CarouselBank bank{carousel, lift, roller};
  uint32_t now = 0;

  Rig() {
    bank.begin(fullStock());
    tick(10);  // homing finishes
  }

  void tick(uint32_t ms) {
    carousel.update();
    lift.update();
    roller.update();
    now += ms;
    bank.update(now);
  }

  void runUntilIdle() {
    for (int i = 0; i < 20000 && bank.isBusy(); ++i) tick(10);
  }
};

}  // namespace

void setUp() {}
void tearDown() {}

// ---------- makeChange ----------

void test_change_236_uses_fewest_bills() {
  BillCounts out;
  TEST_ASSERT_TRUE(makeChange(236, fullStock(), out) == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(2, out.count[indexOf(Denom::D100)]);
  TEST_ASSERT_EQUAL_UINT8(1, out.count[indexOf(Denom::D20)]);
  TEST_ASSERT_EQUAL_UINT8(1, out.count[indexOf(Denom::D10)]);
  TEST_ASSERT_EQUAL_UINT8(1, out.count[indexOf(Denom::D5)]);
  TEST_ASSERT_EQUAL_UINT8(1, out.count[indexOf(Denom::D1)]);
}

void test_change_60_with_low_stock_avoids_greedy_trap() {
  BillCounts stock = emptyCounts();
  stock.count[indexOf(Denom::D50)] = 1;
  stock.count[indexOf(Denom::D20)] = 3;
  BillCounts out;
  TEST_ASSERT_TRUE(makeChange(60, stock, out) == Result::Ok);
  TEST_ASSERT_EQUAL_UINT8(3, out.count[indexOf(Denom::D20)]);
  TEST_ASSERT_EQUAL_UINT8(0, out.count[indexOf(Denom::D50)]);
}

void test_change_impossible_amount() {
  BillCounts stock = emptyCounts();
  stock.count[indexOf(Denom::D5)] = 4;
  BillCounts out;
  TEST_ASSERT_TRUE(makeChange(3, stock, out) == Result::CannotMakeAmount);
}

// ---------- CarouselBank ----------

void test_payout_waits_for_homing() {
  std::string log;
  FakeCarousel carousel{log};
  FakeLift lift{log};
  FakeRoller roller{log};
  CarouselBank bank{carousel, lift, roller};
  carousel.homeResult = Result::HardwareFault;  // no tray recognised
  bank.begin(fullStock());
  TEST_ASSERT_TRUE(bank.startPayOut(10) == Result::Busy);  // still homing

  carousel.update();
  bank.update(10);
  TEST_ASSERT_TRUE(bank.lastResult() == Result::HardwareFault);
  TEST_ASSERT_TRUE(bank.startPayOut(10) == Result::NotReady);
  TEST_ASSERT_EQUAL_STRING("", log.c_str());
}

void test_payout_runs_each_bill_in_order() {
  Rig r;
  TEST_ASSERT_TRUE(r.bank.startPayOut(236) == Result::Ok);
  r.runUntilIdle();

  // Forward from tray 0: $1, $5, $10, $20, then two $100s from tray 5
  // without turning in between.
  TEST_ASSERT_EQUAL_STRING(
      "M0 U F H M1 U F H M2 U F H M3 U F H M5 U F H U F H ",
      r.log.c_str());
  TEST_ASSERT_TRUE(r.bank.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_INT32(236, r.bank.paidSoFar());
  TEST_ASSERT_EQUAL_UINT8(8, r.bank.ledger().count(Denom::D100));
  TEST_ASSERT_EQUAL_UINT8(9, r.bank.ledger().count(Denom::D1));
}

void test_payout_starts_from_the_current_tray() {
  Rig r;
  r.carousel.current = 4;
  r.bank.startPayOut(236);
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_STRING(
      "M5 U F H U F H M0 U F H M1 U F H M2 U F H M3 U F H ",
      r.log.c_str());
}

void test_roller_turns_while_the_lift_rises() {
  Rig r;
  r.bank.startPayOut(1);
  r.tick(10);  // carousel arrives: lift and roller start together
  TEST_ASSERT_EQUAL_STRING("M0 U F ", r.log.c_str());
  TEST_ASSERT_TRUE(r.lift.isBusy());
  TEST_ASSERT_TRUE(r.roller.isBusy());
}

void test_retry_feeds_the_same_bill_again_without_counting_it() {
  Rig r;
  r.bank.startPayOut(1);
  r.tick(10);  // lift up, roller turning
  r.bank.retryCurrentBill();  // player saw no bill come out
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_STRING("M0 U F H U F H ", r.log.c_str());
  TEST_ASSERT_TRUE(r.bank.lastResult() == Result::Ok);
  TEST_ASSERT_EQUAL_INT32(1, r.bank.paidSoFar());
  TEST_ASSERT_EQUAL_UINT8(9, r.bank.ledger().count(Denom::D1));
}

void test_retry_when_idle_does_nothing() {
  Rig r;
  r.bank.retryCurrentBill();
  r.bank.startPayOut(1);
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_STRING("M0 U F H ", r.log.c_str());
}

void test_jam_lowers_lift_and_records_nothing() {
  Rig r;
  r.roller.jamOnFeed = 1;
  r.bank.startPayOut(1);
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_STRING("M0 U F H ", r.log.c_str());
  TEST_ASSERT_TRUE(r.bank.lastResult() == Result::Jam);
  TEST_ASSERT_EQUAL_INT32(0, r.bank.paidSoFar());
  TEST_ASSERT_EQUAL_UINT8(10, r.bank.ledger().count(Denom::D1));
}

void test_carousel_fault_stops_before_lifting() {
  Rig r;
  r.carousel.moveResult = Result::HardwareFault;
  r.bank.startPayOut(5);
  r.runUntilIdle();
  TEST_ASSERT_EQUAL_STRING("M1 ", r.log.c_str());
  TEST_ASSERT_TRUE(r.bank.lastResult() == Result::HardwareFault);
}

void test_not_enough_stock_is_refused_at_once() {
  Rig r;
  TEST_ASSERT_TRUE(r.bank.startPayOut(100000) == Result::InsufficientStock);
  TEST_ASSERT_FALSE(r.bank.isBusy());
  TEST_ASSERT_EQUAL_STRING("", r.log.c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_change_236_uses_fewest_bills);
  RUN_TEST(test_change_60_with_low_stock_avoids_greedy_trap);
  RUN_TEST(test_change_impossible_amount);
  RUN_TEST(test_payout_waits_for_homing);
  RUN_TEST(test_payout_runs_each_bill_in_order);
  RUN_TEST(test_payout_starts_from_the_current_tray);
  RUN_TEST(test_roller_turns_while_the_lift_rises);
  RUN_TEST(test_retry_feeds_the_same_bill_again_without_counting_it);
  RUN_TEST(test_retry_when_idle_does_nothing);
  RUN_TEST(test_jam_lowers_lift_and_records_nothing);
  RUN_TEST(test_carousel_fault_stops_before_lifting);
  RUN_TEST(test_not_enough_stock_is_refused_at_once);
  return UNITY_END();
}

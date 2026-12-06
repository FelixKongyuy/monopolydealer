/* ChangeMaker.cpp - see ChangeMaker.h for the contract.
// Owner: Aung.
//
// How it works
// ------------
// The bills split into two "chains" where every bill divides the next one:
//   small chain: $1 | $5 | $10 | $20
//   large chain: $50 | $100 | $500
// Inside one chain, "take as many of the biggest bill as you can, then the
// next" (greedy) is always exact and uses the fewest bills, even with limited
// stock. Greedy only goes wrong across the $20 / $50 gap (e.g. $60 from one
// $50 and three $20s).
//
// So we try every way to split the amount between the chains: the large chain
// pays some multiple of $50, the small chain pays the rest. The small chain
// holds at most 45 x $36 = $1620, so there are at most 33 splits to try, each
// a few divisions. Fast and exact, with no recursion and no heap. */

#include "ChangeMaker.h"

namespace {

constexpr uint8_t kSmallChain[] = {indexOf(Denom::D20), indexOf(Denom::D10),
                                   indexOf(Denom::D5), indexOf(Denom::D1)};
constexpr uint8_t kLargeChain[] = {indexOf(Denom::D500), indexOf(Denom::D100),
                                   indexOf(Denom::D50)};
constexpr int32_t kLargeStep = 50;  // the large chain pays multiples of $50

// Greedy over one chain, biggest bill first. Adds the bills to `out` and
// returns how many it used, or -1 if `amount` can't be paid exactly.
int16_t payGreedy(int32_t amount, const uint8_t* chain, uint8_t chainLength,
                  const BillCounts& stock, BillCounts& out) {
  int16_t bills = 0;
  for (uint8_t i = 0; i < chainLength; ++i) {
    const uint8_t d = chain[i];
    int32_t take = amount / kDenomValue[d];
    if (take > stock.count[d]) take = stock.count[d];
    out.count[d] = static_cast<uint8_t>(take);
    amount -= take * kDenomValue[d];
    bills = static_cast<int16_t>(bills + take);
  }
  return amount == 0 ? bills : -1;
}

int32_t chainValue(const uint8_t* chain, uint8_t chainLength,
                   const BillCounts& stock) {
  int32_t sum = 0;
  for (uint8_t i = 0; i < chainLength; ++i) {
    sum += static_cast<int32_t>(stock.count[chain[i]]) * kDenomValue[chain[i]];
  }
  return sum;
}

}  // namespace

Result makeChange(int32_t amount, const BillCounts& stock, BillCounts& out) {
  out = emptyCounts();

  if (amount < 0) {
    return Result::InvalidArgument;
  }
  if (amount == 0) {
    return Result::Ok;
  }
  if (totalValue(stock) < amount) {
    return Result::InsufficientStock;
  }

  const uint8_t smallLength = sizeof(kSmallChain);
  const uint8_t largeLength = sizeof(kLargeChain);
  const int32_t smallValue = chainValue(kSmallChain, smallLength, stock);
  const int32_t largeValue = chainValue(kLargeChain, largeLength, stock);

  // The large chain's share: a multiple of $50, no more than the amount or
  // than it holds, and big enough that the small chain can cover the rest.
  int32_t largeMax = amount < largeValue ? amount : largeValue;
  largeMax -= largeMax % kLargeStep;
  int32_t largeMin = amount - smallValue;
  if (largeMin < 0) largeMin = 0;

  BillCounts best = emptyCounts();
  int16_t bestBills = -1;

  for (int32_t large = largeMax; large >= largeMin; large -= kLargeStep) {
    BillCounts plan = emptyCounts();
    const int16_t largeBills =
        payGreedy(large, kLargeChain, largeLength, stock, plan);
    if (largeBills < 0) continue;
    const int16_t smallBills =
        payGreedy(amount - large, kSmallChain, smallLength, stock, plan);
    if (smallBills < 0) continue;

    const int16_t bills = static_cast<int16_t>(largeBills + smallBills);
    if (bestBills < 0 || bills < bestBills) {
      bestBills = bills;
      best = plan;
    }
  }

  if (bestBills < 0) {
    return Result::CannotMakeAmount;
  }

  out = best;
  return Result::Ok;
}

#include "IBank.h"
#include "IRoller.h"

// ---------------------------------------------------------------------------
// Interfaces for collaborating modules (replace/map to your actual headers)
// ---------------------------------------------------------------------------

class ICarousel {
 public:
  virtual Result begin() = 0;
  virtual void update() = 0;
  virtual Result moveToSlot(uint8_t slotIndex) = 0;
  virtual bool isBusy() const = 0;
  virtual Result lastResult() const = 0;
  virtual ~ICarousel() = default;
};

class IColorSensor {
 public:
  virtual Result begin() = 0;
  virtual Result read(ColorReading& outReading) = 0;
  virtual ~IColorSensor() = default;
};

struct PayoutStep {
  uint8_t slotIndex;
  int32_t denomination;
  uint8_t count;
};

class IBackendStorage {
 public:
  virtual Result planPayout(int32_t amount, PayoutStep* plan,
                            uint8_t maxSteps, uint8_t& outStepCount) const = 0;
  virtual Result classifyBill(const ColorReading& reading,
                              int32_t& outDenomination) const = 0;
  virtual Result findSlotForDeposit(int32_t denomination,
                                    uint8_t& outSlotIndex) const = 0;
  virtual void recordDeposit(uint8_t slotIndex, int32_t denomination) = 0;
  virtual void recordWithdrawal(uint8_t slotIndex, int32_t denomination) = 0;
  virtual ~IBackendStorage() = default;
};

// ---------------------------------------------------------------------------
// Concrete Bank Implementation (matches unchanged IBank.h)
// ---------------------------------------------------------------------------

namespace {

constexpr uint8_t kMaxPayoutSteps = 16;

class Bank final : public IBank {
 public:
  Bank(IRoller& inputRoller, IRoller& outputRoller, ICarousel& carousel,
       IColorSensor& colorSensor, IBackendStorage& storage)
      : inputRoller_(inputRoller),
        outputRoller_(outputRoller),
        carousel_(carousel),
        colorSensor_(colorSensor),
        storage_(storage) {}

  // Called once during setup (not part of IBank interface)
  Result begin() {
    Result r = inputRoller_.begin();
    if (r != Result::Ok) return r;

    r = outputRoller_.begin();
    if (r != Result::Ok) return r;

    r = carousel_.begin();
    if (r != Result::Ok) return r;

    r = colorSensor_.begin();
    if (r != Result::Ok) return r;

    state_ = State::Idle;
    lastResult_ = Result::Ok;
    countedTotal_ = 0;
    return Result::Ok;
  }

  // Called every loop() iteration (not part of IBank interface)
  void update() {
    inputRoller_.update();
    outputRoller_.update();
    carousel_.update();

    switch (state_) {
      case State::Uninitialized:
      case State::Idle:
        break;

      // -------------------- PAYOUT STATE MACHINE --------------------
      case State::PayoutMovingCarousel:
        if (!carousel_.isBusy()) {
          if (carousel_.lastResult() != Result::Ok) {
            finish(carousel_.lastResult());
            return;
          }
          Result feedRes = outputRoller_.startFeedOne();
          if (feedRes != Result::Ok) {
            finish(feedRes);
            return;
          }
          state_ = State::PayoutDispensingBill;
        }
        break;

      case State::PayoutDispensingBill:
        if (!outputRoller_.isBusy()) {
          Result res = outputRoller_.lastResult();
          if (res != Result::Ok) {
            finish(res);
            return;
          }

          PayoutStep& step = payoutPlan_[currentStepIdx_];
          storage_.recordWithdrawal(step.slotIndex, step.denomination);
          billsRemainingInStep_--;

          if (billsRemainingInStep_ > 0) {
            Result nextFeed = outputRoller_.startFeedOne();
            if (nextFeed != Result::Ok) {
              finish(nextFeed);
            }
          } else {
            currentStepIdx_++;
            if (currentStepIdx_ >= payoutStepCount_) {
              finish(Result::Ok);
            } else {
              billsRemainingInStep_ = payoutPlan_[currentStepIdx_].count;
              Result moveRes =
                  carousel_.moveToSlot(payoutPlan_[currentStepIdx_].slotIndex);
              if (moveRes != Result::Ok) {
                finish(moveRes);
              } else {
                state_ = State::PayoutMovingCarousel;
              }
            }
          }
        }
        break;

      // ------------------- COUNTING STATE MACHINE -------------------
      case State::CountingFeedingBill:
        if (!inputRoller_.isBusy()) {
          Result res = inputRoller_.lastResult();
          if (res == Result::Empty) {
            finish(Result::Ok);
            return;
          }
          if (res != Result::Ok) {
            finish(res);
            return;
          }

          ColorReading reading{};
          Result sensorRes = colorSensor_.read(reading);
          if (sensorRes != Result::Ok) {
            finish(sensorRes);
            return;
          }

          int32_t denom = 0;
          Result classRes = storage_.classifyBill(reading, denom);
          if (classRes != Result::Ok) {
            finish(classRes);
            return;
          }

          uint8_t targetSlot = 0;
          Result slotRes = storage_.findSlotForDeposit(denom, targetSlot);
          if (slotRes != Result::Ok) {
            finish(slotRes);
            return;
          }

          pendingDenomination_ = denom;
          pendingSlot_ = targetSlot;

          Result moveRes = carousel_.moveToSlot(targetSlot);
          if (moveRes != Result::Ok) {
            finish(moveRes);
            return;
          }
          state_ = State::CountingMovingCarousel;
        }
        break;

      case State::CountingMovingCarousel:
        if (!carousel_.isBusy()) {
          if (carousel_.lastResult() != Result::Ok) {
            finish(carousel_.lastResult());
            return;
          }

          storage_.recordDeposit(pendingSlot_, pendingDenomination_);
          countedTotal_ += pendingDenomination_;

          Result nextFeed = inputRoller_.startFeedOne();
          if (nextFeed != Result::Ok) {
            finish(nextFeed);
            return;
          }
          state_ = State::CountingFeedingBill;
        }
        break;
    }
  }

  // -------------------- IBank Overrides --------------------
  bool canPayOut(int32_t amount) const override {
    if (amount <= 0) {
      return false;
    }
    PayoutStep dummyPlan[kMaxPayoutSteps];
    uint8_t stepCount = 0;
    return storage_.planPayout(amount, dummyPlan, kMaxPayoutSteps, stepCount) ==
           Result::Ok;
  }

  Result startPayOut(int32_t amount) override {
    if (state_ == State::Uninitialized) {
      return Result::NotReady;
    }
    if (isBusy()) {
      return Result::Busy;
    }
    if (amount <= 0) {
      return Result::InvalidArgument;
    }

    payoutStepCount_ = 0;
    Result planRes = storage_.planPayout(amount, payoutPlan_, kMaxPayoutSteps,
                                         payoutStepCount_);
    if (planRes != Result::Ok) {
      lastResult_ = planRes;
      return planRes;
    }

    currentStepIdx_ = 0;
    billsRemainingInStep_ = payoutPlan_[0].count;

    Result moveRes = carousel_.moveToSlot(payoutPlan_[0].slotIndex);
    if (moveRes != Result::Ok) {
      lastResult_ = moveRes;
      return moveRes;
    }

    state_ = State::PayoutMovingCarousel;
    return Result::Ok;
  }

  Result startCounting() override {
    if (state_ == State::Uninitialized) {
      return Result::NotReady;
    }
    if (isBusy()) {
      return Result::Busy;
    }

    countedTotal_ = 0;
    pendingDenomination_ = 0;
    pendingSlot_ = 0;

    Result feedRes = inputRoller_.startFeedOne();
    if (feedRes != Result::Ok) {
      lastResult_ = feedRes;
      return feedRes;
    }

    state_ = State::CountingFeedingBill;
    return Result::Ok;
  }

  bool isBusy() const override {
    return state_ != State::Uninitialized && state_ != State::Idle;
  }

  Result lastResult() const override {
    return lastResult_;
  }

  int32_t countedTotal() const override {
    return countedTotal_;
  }

 private:
  enum class State : uint8_t {
    Uninitialized,
    Idle,
    PayoutMovingCarousel,
    PayoutDispensingBill,
    CountingFeedingBill,
    CountingMovingCarousel
  };

  void finish(Result outcome) {
    lastResult_ = outcome;
    state_ = State::Idle;
  }

  IRoller& inputRoller_;
  IRoller& outputRoller_;
  ICarousel& carousel_;
  IColorSensor& colorSensor_;
  IBackendStorage& storage_;

  State state_ = State::Uninitialized;
  Result lastResult_ = Result::NotReady;
  int32_t countedTotal_ = 0;

  PayoutStep payoutPlan_[kMaxPayoutSteps]{};
  uint8_t payoutStepCount_ = 0;
  uint8_t currentStepIdx_ = 0;
  uint8_t billsRemainingInStep_ = 0;

  int32_t pendingDenomination_ = 0;
  uint8_t pendingSlot_ = 0;
};

Bank* activeBank = nullptr;

}  // namespace

// Call in setup() to initialize and get the IBank pointer for Minh's UI
IBank* initBank(IRoller& inputRoller, IRoller& outputRoller,
                ICarousel& carousel, IColorSensor& colorSensor,
                IBackendStorage& storage, Result* outInitResult = nullptr) {
  static Bank instance(inputRoller, outputRoller, carousel, colorSensor,
                       storage);
  Result res = instance.begin();
  if (outInitResult != nullptr) {
    *outInitResult = res;
  }
  activeBank = &instance;
  return &instance;
}

// Call in loop() to advance the non-blocking bank state machine
void updateBank() {
  if (activeBank != nullptr) {
    activeBank->update();
  }
}
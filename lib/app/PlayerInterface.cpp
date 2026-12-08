#include "PlayerInterface.h"

#include <stdio.h>

namespace {

// One LCD line plus the terminating '\0'.
constexpr uint8_t kLineSize = kDisplayCols + 1;

}  // namespace

PlayerInterface::PlayerInterface(IKeypad& keypad, IDisplay& display,
                                 IBank& bank)
    : keypad_(keypad), display_(display), bank_(bank) {}

void PlayerInterface::begin(uint32_t nowMs) {
  nowMs_ = nowMs;
  showMessage(" MONOPOLY BANK", "  Starting...", kSplashMs, Screen::Menu);
}

void PlayerInterface::update(uint32_t nowMs) {
  nowMs_ = nowMs;

  // Read the keypad every time so presses made on busy screens are dropped
  // instead of firing later.
  const char key = keypad_.getKey();

  switch (screen_) {
    case Screen::Menu:
      if (key != kNoKey) handleMenuKey(key);
      break;
    case Screen::Typing:
      if (key != kNoKey) handleTypingKey(key);
      break;
    case Screen::Confirm:
      if (key != kNoKey) handleConfirmKey(key);
      break;
    case Screen::Busy:
      // No bill sensor: the player presses # if a bill didn't come out,
      // and the bank feeds that bill again.
      if (key == '#' && (job_ == Job::Withdraw || job_ == Job::PassGo ||
                         job_ == Job::PayChange)) {
        bank_.retryCurrentBill();
        display_.showLine(1, "Retrying bill...");
      }
      if (!bank_.isBusy()) finishJob();
      break;
    case Screen::Message:
      if (nowMs_ - messageStartMs_ >= messageDurationMs_) {
        if (afterMessage_ == Screen::Typing) {
          showTyping();
        } else {
          showMenu();
        }
      }
      break;
  }
}

// ---------- Key handling ----------

void PlayerInterface::handleMenuKey(char key) {
  if (key == 'A') {
    mode_ = Mode::Withdraw;
    showTyping();
  } else if (key == 'B') {
    startCounting(Job::Deposit);
  } else if (key == 'C') {
    mode_ = Mode::Pay;
    showTyping();
  } else if (key == '*') {
    // Pass GO: only from the main menu, and only after the player confirms.
    mode_ = Mode::PassGo;
    amount_ = kPassGoAmount;
    showConfirm();
  }
}

void PlayerInterface::handleTypingKey(char key) {
  if (key >= '0' && key <= '9') {
    if (digitCount_ == 0 && key == '0') return;  // no leading zeros okayno
    if (digitCount_ < kMaxDigits) {
      amount_ = amount_ * 10 + (key - '0');
      ++digitCount_;
    }
    showTyping();
  } else if (key == '*') {  // delete last digit
    if (digitCount_ > 0) {
      amount_ /= 10;
      --digitCount_;
    }
    showTyping();
  } else if (key == '#') {
    if (amount_ > 0) {
      showConfirm();
    } else {
      showMessage("Enter an amount", "", kHintMs, Screen::Typing);
    }
  } else if (key == 'D') {
    showMenu();
  }
}

void PlayerInterface::handleConfirmKey(char key) {
  if (key == '#') {
    if (mode_ == Mode::Pay) {
      startCounting(Job::PayCounting);
      return;
    }
    if (!bank_.canPayOut(amount_)) {
      showFailure(Result::InsufficientStock);
      return;
    }
    if (mode_ == Mode::PassGo) {
      startPayOut(amount_, "PASS GO!", "Collect $200", Job::PassGo);
    } else {
      startPayOut(amount_, "Dispensing...", "#=Retry a bill", Job::Withdraw);
    }
  } else if (key == 'D') {
    if (mode_ == Mode::PassGo) {
      showMenu();  // nothing was typed, so back to the menu
    } else {
      showTyping();  // go back and edit
    }
  }
}

// ---------- Screens ----------

void PlayerInterface::showMenu() {
  screen_ = Screen::Menu;
  amount_ = 0;
  digitCount_ = 0;
  showLines("A:Withdraw B:Dep", "C:Pay  *=GO $200");
}

void PlayerInterface::showTyping() {
  screen_ = Screen::Typing;
  char line[kLineSize];
  if (digitCount_ == 0) {
    snprintf(line, sizeof(line), "%s $_", modeLabel());
  } else {
    snprintf(line, sizeof(line), "%s $%ld", modeLabel(),
             static_cast<long>(amount_));
  }
  showLines(line, "#=OK *=Del D=Bk");
}

void PlayerInterface::showConfirm() {
  screen_ = Screen::Confirm;
  char line[kLineSize];
  snprintf(line, sizeof(line), "%s $%ld?", modeLabel(),
           static_cast<long>(amount_));
  showLines(line, "#=Yes  D=No");
}

void PlayerInterface::showLines(const char* line1, const char* line2) {
  display_.showLine(0, line1);
  display_.showLine(1, line2);
}

void PlayerInterface::showMessage(const char* line1, const char* line2,
                                  uint32_t durationMs, Screen next) {
  screen_ = Screen::Message;
  messageStartMs_ = nowMs_;
  messageDurationMs_ = durationMs;
  afterMessage_ = next;
  showLines(line1, line2);
}

void PlayerInterface::showBusy(const char* line1, const char* line2, Job job) {
  screen_ = Screen::Busy;
  job_ = job;
  showLines(line1, line2);
}

void PlayerInterface::showFailure(Result result) {
  job_ = Job::None;
  if (result == Result::InsufficientStock ||
      result == Result::CannotMakeAmount) {
    showMessage("Not enough bills", "in the bank", kNoticeMs, Screen::Menu);
  } else if (result == Result::Jam) {
    showMessage("ERROR: bill jam", "Call for help", kErrorMs, Screen::Menu);
  } else if (result == Result::UnknownBill) {
    showMessage("Unknown bill", "Call for help", kErrorMs, Screen::Menu);
  } else {
    showMessage("ERROR", "Call for help", kErrorMs, Screen::Menu);
  }
}

// ---------- Bank jobs ----------

void PlayerInterface::startPayOut(int32_t amount, const char* line1,
                                  const char* line2, Job job) {
  paidOut_ = amount;
  showBusy(line1, line2, job);
  const Result result = bank_.startPayOut(amount);
  if (result != Result::Ok) showFailure(result);
}

void PlayerInterface::startCounting(Job job) {
  showBusy("Insert bills", "Counting...", job);
  const Result result = bank_.startCounting();
  if (result != Result::Ok) showFailure(result);
}

void PlayerInterface::finishJob() {
  const Result result = bank_.lastResult();
  if (result != Result::Ok) {
    showFailure(result);
    return;
  }

  char line[kLineSize];
  const Job finished = job_;
  job_ = Job::None;

  switch (finished) {
    case Job::Withdraw:
      snprintf(line, sizeof(line), "Paid out $%ld", static_cast<long>(paidOut_));
      showMessage(line, "Take your cash!", kDoneMs, Screen::Menu);
      break;

    case Job::Deposit:
      showMenu();  // no "Deposited $..." screen, straight back to the menu
      break;

    case Job::PayCounting: {
      // Player owes amount_ (e.g. $264 rent) and handed over `paid`.
      const int32_t paid = bank_.countedTotal();
      if (paid <= 0) {
        showMessage("No bills counted", "", kNoticeMs, Screen::Menu);
      } else if (paid < amount_) {
        snprintf(line, sizeof(line), "Short by $%ld",
                 static_cast<long>(amount_ - paid));
        startPayOut(paid, line, "Returning bills", Job::PayReturning);
      } else if (paid == amount_) {
        showMessage("Paid exactly!", "No change", kNoticeMs, Screen::Menu);
      } else {
        startPayOut(paid - amount_, "Dispensing...", "#=Retry a bill",
                    Job::PayChange);
      }
      break;
    }

    case Job::PayReturning:
      showMenu();
      break;

    case Job::PayChange:
      showMessage("Take your cash!", "", kDoneMs, Screen::Menu);
      break;

    case Job::PassGo:
      showMessage("PASS GO!", "Take your $200", kNoticeMs, Screen::Menu);
      break;

    case Job::None:
      showMenu();
      break;
  }
}

const char* PlayerInterface::modeLabel() const {
  switch (mode_) {
    case Mode::Withdraw:
      return "Withdraw";
    case Mode::Pay:
      return "Pay";
    case Mode::PassGo:
      return "Pass GO";
  }
  return "";
}
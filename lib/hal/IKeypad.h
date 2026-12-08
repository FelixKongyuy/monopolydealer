// IKeypad.h - the 4x4 keypad.
// Owner: Minh. Current driver: MatrixKeypad (8 pins on the Mega). The Mega
// has enough pins, so the planned PCF8574 expander driver is not needed.
//
// FROZEN v1 (2026-11-15). Change only through a pull request reviewed by
// Felix and by the owner of every module that uses it.
//
// Contract:
//  - begin() once in setup(). update() every loop(); never blocks.
//  - getKey() returns each key press exactly once, already debounced, or
//    kNoKey when there is no new press.
//  - Keys: '0'-'9', 'A'-'D', '*', '#'.
//    UI convention (PlayerInterface): '#' = enter / yes, '*' = delete digit
//    (Pass GO on the main menu), 'D' = back / cancel, 'A' / 'B' / 'C' =
//    withdraw / deposit / pay.

#pragma once

#include "Types.h"

constexpr char kNoKey = '\0';

class IKeypad {
 public:
  virtual Result begin() = 0;
  virtual void update() = 0;

  virtual char getKey() = 0;

 protected:
  ~IKeypad() = default;
};

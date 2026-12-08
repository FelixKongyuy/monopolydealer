// pins.h - every pin number in the project. Nothing else may hard-code a pin.
// Owner: Zen.
//
// Board: Elegoo Mega2560 R3. The Mega has enough pins for the parallel LCD
// and the direct keypad, so no I2C backpack or PCF8574 expander is needed.
// Any pin, including A0-A15, works as a plain digital pin. Nothing here
// needs PWM, because all three motors are steppers.
//
// The input roller and input IR sensor were cut from the project. The colour
// sensor now sits under the carousel and reads each tray's colour marker.
//
// Layout plan:
//  - D0/D1     USB serial (upload and Serial Monitor). Never use.
//  - D3        output IR bill sensor.
//  - D10       Pass GO button (same pin as on the Uno).
//  - D11/D12   LCD E and RS (same pins as on the Uno).
//  - D13       on-board LED, left free for debugging.
//  - D20/D21   I2C (SDA/SCL) for the colour sensor. NOT A4/A5 like the Uno.
//  - D22-D25   LCD data D4-D7 (on the Uno these were A0-A3).
//  - D30-D33   output roller stepper driver (provisional).
//  - D35       magnet sensor (spare: the carousel uses colour now).
//  - D36       white LED that lights the tray marker for the colour sensor.
//  - A0-A3     lift stepper driver (rack and pinion). Wired.
//  - A4-A11    keypad.
//  - A12-A15   carousel stepper driver (provisional).
//
// Power: the three stepper drivers take + and - from their own 5V supply
// (not the Mega's 5V pin), and that supply's - joins the Mega's GND.
//
// Use sensor-tests/pin-finder to check the wiring matches this file.

#pragma once

#include <Arduino.h>
#include <stdint.h>

// ---------- LCD1602, parallel 4-bit mode ----------
// LCD pins 1 VSS->GND, 2 VDD->5V, 3 V0->10k pot wiper, 5 RW->GND,
// 15 A->5V through 220 ohm, 16 K->GND. Data pins D0-D3 unused.
constexpr uint8_t kPinLcdRs = 12;
constexpr uint8_t kPinLcdEnable = 11;
constexpr uint8_t kPinLcdD4 = 22;
constexpr uint8_t kPinLcdD5 = 23;
constexpr uint8_t kPinLcdD6 = 24;
constexpr uint8_t kPinLcdD7 = 25;

// ---------- 4x4 membrane keypad ----------
// Keypad ribbon, left to right: A4 A5 A6 A7 (rows) A8 A9 A10 A11 (columns).
// If keys come out wrong, run the pin finder's "k" test and paste its lines.
constexpr uint8_t kKeypadRows = 4;
constexpr uint8_t kKeypadCols = 4;
constexpr uint8_t kPinKeypadRows[kKeypadRows] = {A4, A5, A6, A7};
constexpr uint8_t kPinKeypadCols[kKeypadCols] = {A8, A9, A10, A11};

// ---------- Pass GO button ----------
// One leg to this pin, the other to GND. Uses the internal pull-up.
constexpr uint8_t kPinPassGo = 10;

// ---------- Stepper drivers: 28BYJ-48 + ULN2003 ----------
// Each driver's IN1-IN4 in order. The driver's LEDs A-D match IN1-IN4.

// Lift: rack and pinion that raises and drops. Wired.
constexpr uint8_t kPinLiftIn1 = A0;
constexpr uint8_t kPinLiftIn2 = A1;
constexpr uint8_t kPinLiftIn3 = A2;
constexpr uint8_t kPinLiftIn4 = A3;

// Carousel (provisional pins). The magnet sensor module (DO -> pin,
// + -> 5V, G -> GND) is not used: the colour sensor finds the trays.
constexpr uint8_t kPinCarouselIn1 = A12;
constexpr uint8_t kPinCarouselIn2 = A13;
constexpr uint8_t kPinCarouselIn3 = A14;
constexpr uint8_t kPinCarouselIn4 = A15;
constexpr uint8_t kPinCarouselHome = 35;

// Output roller (provisional pins; pushes a bill out to the player).
constexpr uint8_t kPinOutputRollerIn1 = 30;
constexpr uint8_t kPinOutputRollerIn2 = 31;
constexpr uint8_t kPinOutputRollerIn3 = 32;
constexpr uint8_t kPinOutputRollerIn4 = 33;

// ---------- Colour sensor (APDS9960, I2C, under the carousel) ----------
// SDA -> D20, SCL -> D21 (the Wire library uses these automatically).
// VCC -> 3.3V, not 5V. The white LED: pin -> 220 ohm -> LED + ; LED - -> GND.
constexpr uint8_t kPinTrayLed = 36;

// ---------- Output IR bill sensor ----------
// S -> pin, + -> 5V, - -> GND.
constexpr uint8_t kPinOutputBillSensor = 3;

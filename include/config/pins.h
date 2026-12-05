// pins.h - every pin number in the project. Nothing else may hard-code a pin.
// Owner: Zen.
//
// Board: Elegoo Mega2560 R3. The Mega has enough pins for the parallel LCD
// and the direct keypad, so no I2C backpack or PCF8574 expander is needed.
//
// Layout plan:
//  - D0/D1     USB serial (upload and Serial Monitor). Never use.
//  - D2-D7     rollers: PWM speed, direction and bill sensors.
//  - D20/D21   I2C (SDA/SCL) for the colour sensor. NOT A4/A5 like the Uno.
//  - D22-D36   keypad on the even pins, LCD on the odd pins (end header).
//  - D38-D48   Pass GO button, carousel stepper and home switch.
//  - D13       on-board LED, left free for debugging.
//  - D50-D53   SPI, A0-A15 analog: free for later parts.
//
// PROVISIONAL: the carousel and roller pins are reserved for the drivers that
// are still being written. Confirm them here before wiring those parts.

#pragma once

#include <Arduino.h>
#include <stdint.h>

// ---------- LCD1602, parallel 4-bit mode ----------
// LCD pins 1 VSS->GND, 2 VDD->5V, 3 V0->10k pot wiper, 5 RW->GND,
// 15 A->5V through 220 ohm, 16 K->GND. Data pins D0-D3 unused.
constexpr uint8_t kPinLcdRs = 23;
constexpr uint8_t kPinLcdEnable = 25;
constexpr uint8_t kPinLcdD4 = 27;
constexpr uint8_t kPinLcdD5 = 29;
constexpr uint8_t kPinLcdD6 = 31;
constexpr uint8_t kPinLcdD7 = 33;

// ---------- 4x4 membrane keypad ----------
// Keypad ribbon, left to right: D22 D24 D26 D28 (rows) D30 D32 D34 D36
// (columns). These are 8 neighbouring pins on one row of the end header.
constexpr uint8_t kKeypadRows = 4;
constexpr uint8_t kKeypadCols = 4;
constexpr uint8_t kPinKeypadRows[kKeypadRows] = {22, 24, 26, 28};
constexpr uint8_t kPinKeypadCols[kKeypadCols] = {30, 32, 34, 36};

// ---------- Pass GO button ----------
// One leg to this pin, the other to GND. Uses the internal pull-up.
constexpr uint8_t kPinPassGo = 38;

// ---------- Colour sensor (APDS9960, I2C) ----------
// SDA -> D20, SCL -> D21 (the Wire library uses these automatically).
// VCC -> 3.3V, not 5V. INT is optional and reserved here.
constexpr uint8_t kPinColorInt = 19;

// ---------- Carousel: 28BYJ-48 stepper + ULN2003 + home switch ----------
// ULN2003 IN1-IN4 in order. The ULN2003 board takes 5V and GND for the motor.
constexpr uint8_t kPinCarouselIn1 = 40;
constexpr uint8_t kPinCarouselIn2 = 42;
constexpr uint8_t kPinCarouselIn3 = 44;
constexpr uint8_t kPinCarouselIn4 = 46;
// Reed (magnetic) home switch: one leg to this pin, the other to GND.
constexpr uint8_t kPinCarouselHome = 48;

// ---------- Rollers: DC motors through a motor driver ----------
// Speed pins must be PWM (D2-D13 or D44-D46 on the Mega). The motors are
// powered from the driver's own supply, never from a Mega pin.
// Bill sensors are the IR modules: S -> pin, + -> 5V, - -> GND.
constexpr uint8_t kPinInputRollerSpeed = 5;
constexpr uint8_t kPinInputRollerDir = 4;
constexpr uint8_t kPinInputBillSensor = 2;

constexpr uint8_t kPinOutputRollerSpeed = 6;
constexpr uint8_t kPinOutputRollerDir = 7;
constexpr uint8_t kPinOutputBillSensor = 3;

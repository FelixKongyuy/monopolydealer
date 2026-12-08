// calibration.h - every motor and colour setting, measured on the real build.
// Owner: Felix. Plain C++ (no Arduino.h).
//
// A stepper has no speed setting: distance = number of steps, speed = time
// between steps. 4096 steps is about one full turn of a 28BYJ-48.

#pragma once

#include <stdint.h>

#include "Money.h"
#include "TrayColors.h"

// ---------- Lift (rack and pinion) ----------
// Measured: 1650 steps raises the wheel onto the bill. 3.5 ms per step
// (slower than the 2 ms first tried) gives more torque so it slips less.
constexpr int32_t kLiftRaiseSteps = 1650;
constexpr uint16_t kLiftStepIntervalUs = 3500;
constexpr int8_t kLiftRaiseDirection = -1;  // measured: +1 lowered it

// ---------- Carousel ----------
// Measured: 4096 steps per turn at 1 ms per step. Each tray is a seventh of
// a turn (about 585 steps); the colour check corrects any drift.
constexpr int32_t kCarouselStepsPerRev = 4096;
constexpr uint16_t kCarouselStepIntervalUs = 1000;
constexpr int8_t kCarouselDirection = 1;  // the one way it turns
constexpr int32_t kCarouselSearchSteps = 32;  // creep size between markers
constexpr int32_t kCarouselEdgeToCentreSteps = 0;  // tune once mounted
constexpr uint8_t kCarouselMaxCorrections = 3;
// false until the tray colours below are measured: the carousel then trusts
// its step counts, and tray 0 ($1) must face the roller at power-up.
constexpr bool kCarouselCheckColor = false;

// ---------- Output roller ----------
// Measured: 7500 steps at 2 ms pushes out one full bill.
constexpr int32_t kRollerFeedSteps = 7500;
constexpr uint16_t kRollerStepIntervalUs = 2000;
constexpr int8_t kRollerFeedDirection = 1;  // flip to -1 if it pulls in

// ---------- Tray colour markers ----------
// PLACEHOLDERS. Run sensor-tests/tray-colors with each tray over the sensor
// and paste the numbers it prints. Tray n holds Denom n:
// $1, $5, $10, $20, $50, $100, $500.
constexpr TrayColor kTrayColors[kSlotCount] = {
    {400, 300, 300},  // tray 0: $1
    {250, 400, 350},  // tray 1: $5
    {250, 300, 450},  // tray 2: $10
    {300, 450, 250},  // tray 3: $20
    {350, 350, 300},  // tray 4: $50
    {450, 350, 200},  // tray 5: $100
    {300, 300, 400},  // tray 6: $500
};
// How far a reading may be from a tray's colour and still count as it.
constexpr uint16_t kTrayColorMaxDistance = 60;
// Darker than this (raw clear) means no marker is under the sensor.
constexpr uint16_t kTrayColorMinClear = 20;

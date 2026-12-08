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
// Measured: 1650 steps raises the wheel onto the bill. 5 ms per step
// (slower than the 2 ms first tried) gives more torque so it slips less.
constexpr int32_t kLiftRaiseSteps = 1650;
constexpr uint16_t kLiftStepIntervalUs = 5000;
constexpr int8_t kLiftRaiseDirection = -1;  // measured: +1 lowered it

// ---------- Carousel ----------
// Every value below comes from sensor-tests/carousel-search, the colour
// search test that works on the real carousel. Don't change one here
// without re-running that test.
constexpr uint16_t kCarouselStepIntervalUs = 1000;  // STEP_US
constexpr int8_t kCarouselForward = 1;  // FORWARD; -1 if it turns backward
constexpr uint8_t kCarouselBurstSteps = 24;          // user-tested burst size
constexpr uint8_t kCarouselFineSteps = 4;
constexpr int16_t kCarouselFineRange = 24;  // steps either side of first sighting
constexpr uint8_t kCarouselFineSweeps = 2;
constexpr uint8_t kCarouselFineCooldownSteps = 48;
constexpr uint8_t kCarouselRequiredMatches = 3;
constexpr float kCarouselNearDistance = 25.0f;  // slow down sooner
constexpr uint32_t kCarouselSearchTimeoutMs = 180000;
constexpr uint32_t kCarouselMaxSearchSteps = 8192;  // travel limit

// Centring on the patch once found (StepperCarousel step 6). Not from the
// test sketch: tune these on the machine. Set kCarouselEdgeSteps to 0 to
// turn centring off and stop where the search first matches.
constexpr uint8_t kCarouselEdgeSteps = 0;  // OFF: looped on the machine (4 = on)
constexpr uint8_t kCarouselBacklashSteps = 16;  // final approach, forward
constexpr uint16_t kCarouselMaxPatchSteps = 400;  // widest patch allowed

// ---------- Output roller ----------
// Measured: 7500 steps at 2 ms pushes out one full bill. Now 8100 (+1.2 s)
// because the roller starts while the lift is still rising.
constexpr int32_t kRollerFeedSteps = 8100;
constexpr uint16_t kRollerStepIntervalUs = 2000;
constexpr int8_t kRollerFeedDirection = 1;  // measured: -1 turned it backward

// ---------- Tray colours (TCS34725, 50 ms, gain 1x) ----------
// More than two 50 ms integrations after the carousel stops, so no reading
// includes light from while it was moving.
constexpr uint16_t kColorFreshMs = 110;

// Mean of three readings per bill, as 1000 x RGB / clear. $5 and $20 were
// updated from later READ measurements at 50 ms. Tray n holds Denom n:
// $1, $5, $10, $20, $50, $100, $500.
constexpr TrayColor kTrayColors[kSlotCount] = {
    {356.510f, 354.841f, 246.148f},  // tray 0: $1
    {424.460f, 312.518f, 223.309f},  // tray 1: $5
    {306.763f, 375.433f, 277.343f},  // tray 2: $10
    {366.068f, 368.575f, 221.479f},  // tray 3: $20
    {347.133f, 333.696f, 284.171f},  // tray 4: $50
    {427.695f, 336.165f, 197.813f},  // tray 5: $100
    {494.483f, 312.229f, 150.461f},  // tray 6: $500
};

constexpr ColorMatchSettings kTrayColorMatch = {
    250,     // MIN_CLEAR: measured gap ~163, black ~58 at this exposure
    21000,   // SATURATION: conservative limit for 21 integration cycles
    15.0f,   // MAX_DISTANCE (provisional)
    6.0f,    // MIN_MARGIN
};

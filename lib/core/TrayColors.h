// TrayColors.h - works out which carousel tray is over the colour sensor.
// Owner: Osy.
//
// Every tray has a coloured patch underneath it. Tray n holds Denom n
// (Money.h), so knowing the tray tells us the bill type.
//
// This is the matching from sensor-tests/carousel-search, unchanged:
//  - A reading that is too dark (clear below minClear) or saturated on any
//    channel is unusable.
//  - Each channel becomes 1000 x channel / clear, so brightness drops out.
//  - The tray whose reference is closest (straight-line distance) wins, but
//    only if it is within maxDistance AND at least minMargin closer than the
//    second-closest tray. Otherwise the answer is "unknown" (-1).
//
// Plain C++ only, so it runs in the laptop tests.

#pragma once

#include <stdint.h>

#include "Money.h"
#include "Types.h"

// A colour as 1000 x channel / clear.
struct TrayColor {
  float red;
  float green;
  float blue;
};

struct ColorMatchSettings {
  uint16_t minClear;    // darker than this = no patch under the sensor
  uint16_t saturation;  // any channel at or above this = too bright to trust
  float maxDistance;    // furthest a reading may be from its tray's colour
  float minMargin;      // how much closer the best tray must be than the next
};

constexpr int8_t kUnknownTray = -1;

struct TrayMatch {
  int8_t tray;   // 0 to kSlotCount - 1, or kUnknownTray
  float best;    // distance to the closest tray (9999 if unusable)
  float margin;  // second-closest distance minus best (0 if unusable)
};

// True if the reading is bright enough and not saturated.
bool usableReading(const ColorReading& reading,
                   const ColorMatchSettings& settings);

// Straight-line distance from the reading to one tray's colour. Only
// meaningful for a usable reading.
float distanceToTray(const ColorReading& reading, const TrayColor& tray);

// `references` holds kSlotCount colours, tray 0 first.
TrayMatch classifyTray(const ColorReading& reading,
                       const TrayColor* references,
                       const ColorMatchSettings& settings);

// TrayColors.h - works out which carousel tray is over the colour sensor.
// Owner: Osy.
//
// Every tray has a colour marker underneath it. Tray n holds Denom n
// (Money.h), so knowing the tray tells us the bill type.
//
// A raw reading gets brighter or darker with the light, so each colour is
// first turned into a share of the total light (parts per 1000 of "clear").
// The tray whose reference colour is closest wins, as long as it is close
// enough. Otherwise the answer is kNoTray (e.g. the sensor is between two
// trays).
//
// Plain C++ only, so it runs in the laptop tests.

#pragma once

#include <stdint.h>

#include "Money.h"
#include "Types.h"

// A colour as parts per 1000 of the clear channel.
struct TrayColor {
  uint16_t red;
  uint16_t green;
  uint16_t blue;
};

constexpr uint8_t kNoTray = 0xFF;

TrayColor normaliseColor(const ColorReading& reading);

// Sum of the three channel differences.
uint16_t colorDistance(const TrayColor& a, const TrayColor& b);

// `references` holds kSlotCount colours, tray 0 first. Returns the tray
// (0 to kSlotCount - 1) whose reference colour is closest, or kNoTray if the
// reading is darker than minClear or no tray is within maxDistance.
uint8_t classifyTray(const ColorReading& reading, const TrayColor* references,
                     uint16_t maxDistance, uint16_t minClear);

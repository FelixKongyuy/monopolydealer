#include "TrayColors.h"

#include <math.h>

bool usableReading(const ColorReading& reading,
                   const ColorMatchSettings& settings) {
  return reading.clear >= settings.minClear &&
         reading.clear < settings.saturation &&
         reading.red < settings.saturation &&
         reading.green < settings.saturation &&
         reading.blue < settings.saturation;
}

float distanceToTray(const ColorReading& reading, const TrayColor& tray) {
  const float c = reading.clear;
  const float sample[3] = {1000.0f * reading.red / c,
                           1000.0f * reading.green / c,
                           1000.0f * reading.blue / c};
  const float reference[3] = {tray.red, tray.green, tray.blue};
  float sum = 0;
  for (uint8_t j = 0; j < 3; ++j) {
    const float delta = sample[j] - reference[j];
    sum += delta * delta;
  }
  return sqrtf(sum);
}

TrayMatch classifyTray(const ColorReading& reading,
                       const TrayColor* references,
                       const ColorMatchSettings& settings) {
  TrayMatch match{kUnknownTray, 9999.0f, 0};
  if (references == nullptr || !usableReading(reading, settings)) {
    return match;
  }

  float second = 9999.0f;
  int8_t winner = kUnknownTray;
  for (uint8_t i = 0; i < kSlotCount; ++i) {
    const float distance = distanceToTray(reading, references[i]);
    if (distance < match.best) {
      second = match.best;
      match.best = distance;
      winner = static_cast<int8_t>(i);
    } else if (distance < second) {
      second = distance;
    }
  }
  match.margin = second - match.best;
  if (match.best <= settings.maxDistance && match.margin >= settings.minMargin) {
    match.tray = winner;
  }
  return match;
}

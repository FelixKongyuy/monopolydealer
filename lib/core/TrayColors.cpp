#include "TrayColors.h"

namespace {

uint16_t share(uint16_t channel, uint16_t clear) {
  const uint32_t perMille = static_cast<uint32_t>(channel) * 1000u / clear;
  return perMille > 0xFFFFu ? 0xFFFFu : static_cast<uint16_t>(perMille);
}

uint16_t difference(uint16_t a, uint16_t b) {
  return a > b ? static_cast<uint16_t>(a - b) : static_cast<uint16_t>(b - a);
}

}  // namespace

TrayColor normaliseColor(const ColorReading& reading) {
  if (reading.clear == 0) return TrayColor{0, 0, 0};
  return TrayColor{share(reading.red, reading.clear),
                   share(reading.green, reading.clear),
                   share(reading.blue, reading.clear)};
}

uint16_t colorDistance(const TrayColor& a, const TrayColor& b) {
  const uint32_t sum = static_cast<uint32_t>(difference(a.red, b.red)) +
                       difference(a.green, b.green) +
                       difference(a.blue, b.blue);
  return sum > 0xFFFFu ? 0xFFFFu : static_cast<uint16_t>(sum);
}

uint8_t classifyTray(const ColorReading& reading, const TrayColor* references,
                     uint16_t maxDistance, uint16_t minClear) {
  if (references == nullptr || reading.clear < minClear) return kNoTray;

  const TrayColor color = normaliseColor(reading);
  uint8_t best = kNoTray;
  uint16_t bestDistance = 0xFFFF;
  for (uint8_t tray = 0; tray < kSlotCount; ++tray) {
    const uint16_t distance = colorDistance(color, references[tray]);
    if (distance < bestDistance) {
      bestDistance = distance;
      best = tray;
    }
  }
  return bestDistance <= maxDistance ? best : kNoTray;
}

/*
 * ENSC 100 - Monopoly Banker
 * Tray Colour Calibration (Elegoo Mega2560)
 *
 * Purpose: measure the colour marker under each carousel tray and print
 * the line to paste into kTrayColors in include/config/calibration.h.
 *
 * Wiring:
 *   APDS9960 SDA -> D20, SCL -> D21, VCC -> 3.3V, GND -> GND
 *   White LED: D36 -> 220 ohm -> LED +, LED - -> GND
 *
 * Needs the "Adafruit APDS9960 Library" (Arduino IDE: Tools > Manage
 * Libraries). PlatformIO installs it automatically.
 *
 * How to use:
 *   1. Upload and open Serial Monitor at 9600 baud.
 *   2. Turn the carousel by hand so tray 0 ($1) sits over the sensor.
 *   3. Type 0 and press Enter. It takes 10 readings and prints the average.
 *   4. Do the same for trays 1 to 6.
 *   5. Type p to print all seven lines for calibration.h.
 *
 * The numbers are parts per 1000 of the total light, the same way the main
 * program compares colours, so a brighter or dimmer LED barely changes them.
 * Also try each tray a little off centre: if two trays print numbers within
 * about 60 of each other, pick more different marker colours.
 */

#include <Adafruit_APDS9960.h>

const uint8_t ledPin = 36;
const uint8_t slotCount = 7;
const char* const trayNames[slotCount] = {"$1",  "$5",   "$10", "$20",
                                          "$50", "$100", "$500"};

Adafruit_APDS9960 apds;
uint16_t saved[slotCount][3];
bool haveTray[slotCount];

void readAverage(uint16_t& red, uint16_t& green, uint16_t& blue,
                 uint16_t& clear) {
  uint32_t sumR = 0, sumG = 0, sumB = 0, sumC = 0;
  digitalWrite(ledPin, HIGH);
  delay(150);  // let the light settle before the first sample
  for (uint8_t i = 0; i < 10; ++i) {
    while (!apds.colorDataReady()) delay(5);
    uint16_t r, g, b, c;
    apds.getColorData(&r, &g, &b, &c);
    sumR += r;
    sumG += g;
    sumB += b;
    sumC += c;
    delay(60);
  }
  digitalWrite(ledPin, LOW);
  red = sumR / 10;
  green = sumG / 10;
  blue = sumB / 10;
  clear = sumC / 10;
}

uint16_t share(uint16_t channel, uint16_t clear) {
  return clear == 0 ? 0 : (uint32_t)channel * 1000UL / clear;
}

void printLine(uint8_t tray) {
  Serial.print(F("    {"));
  Serial.print(saved[tray][0]);
  Serial.print(F(", "));
  Serial.print(saved[tray][1]);
  Serial.print(F(", "));
  Serial.print(saved[tray][2]);
  Serial.print(F("},  // tray "));
  Serial.print(tray);
  Serial.print(F(": "));
  Serial.println(trayNames[tray]);
}

void setup() {
  Serial.begin(9600);
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);
  if (!apds.begin(50)) {
    Serial.println(F("APDS9960 not found. Check SDA D20, SCL D21, 3.3V, GND."));
    while (true) {}
  }
  apds.enableColor(true);
  Serial.println(F("Tray colour calibration. Type a tray number 0-6, or p."));
}

void loop() {
  if (Serial.available() == 0) return;
  const char c = Serial.read();

  if (c >= '0' && c < '0' + slotCount) {
    const uint8_t tray = c - '0';
    uint16_t r, g, b, clear;
    readAverage(r, g, b, clear);
    Serial.print(F("Tray "));
    Serial.print(tray);
    Serial.print(F(" raw R G B C: "));
    Serial.print(r);
    Serial.print(' ');
    Serial.print(g);
    Serial.print(' ');
    Serial.print(b);
    Serial.print(' ');
    Serial.println(clear);
    if (clear < 20) {
      Serial.println(F("  Too dark. Is the LED on and the marker over the sensor?"));
      return;
    }
    saved[tray][0] = share(r, clear);
    saved[tray][1] = share(g, clear);
    saved[tray][2] = share(b, clear);
    haveTray[tray] = true;
    printLine(tray);
  } else if (c == 'p' || c == 'P') {
    Serial.println(F("constexpr TrayColor kTrayColors[kSlotCount] = {"));
    for (uint8_t t = 0; t < slotCount; ++t) {
      if (haveTray[t]) {
        printLine(t);
      } else {
        Serial.print(F("    // tray "));
        Serial.print(t);
        Serial.println(F(" not measured yet"));
      }
    }
    Serial.println(F("};"));
  }
}

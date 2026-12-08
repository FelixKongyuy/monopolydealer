// Arduino Mega 2560; TCS34725 SDA=20, SCL=21; ULN2003 IN1..4=A12..A15.
// Install "Adafruit TCS34725" and its dependencies in Library Manager.
// Serial Monitor: 9600 baud, Newline. READ, GO 20, R/T/E, F/B/C, U/D/S, X.
// X stops ALL motors without needing Enter. Lower the lift before carousel use.
// This first test stops at the colour patch, NOT a calibrated dispensing position.
#include <Wire.h>
#include <Adafruit_TCS34725.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// Faster exposure than the stock example used for the supplied measurements.
// RGB/C ratios are retained; intensity threshold scales with exposure.
Adafruit_TCS34725 sensor(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_1X);
const uint8_t motorPins[4] = {A12, A13, A14, A15};
const uint8_t rollerPins[4] = {A0, A1, A2, A3};
const uint8_t liftPins[4] = {30, 31, 32, 33};
const uint8_t phases[8][4] = {
  {1,0,0,0}, {1,1,0,0}, {0,1,0,0}, {0,1,1,0},
  {0,0,1,0}, {0,0,1,1}, {0,0,0,1}, {1,0,0,1}
};
const int8_t FORWARD = 1; // Change to -1 if required by the actual mechanism.
const unsigned long STEP_US = 1000;
const uint8_t BURST_STEPS = 24; // User-tested burst size.
// More than two 50.4 ms integrations: discards any exposure spanning movement.
const unsigned long FRESH_MS = 110;
const unsigned long SEARCH_TIMEOUT_MS = 180000;
const unsigned long MAX_SEARCH_STEPS = 8192; // Travel limit, not calibrated angle.
const uint16_t MIN_CLEAR = 250; // Measured gap ~163, black ~58 at this exposure.
const uint16_t SATURATION = 21000; // Conservative limit for 21 integration cycles.
const float MAX_DISTANCE = 15.0f; // RGB/C distance, scaled by 1000; provisional.
const float MIN_MARGIN = 6.0f;
const uint8_t REQUIRED_MATCHES = 3;
const float NEAR_DISTANCE = 25.0f; // Slow down sooner; not a final acceptance limit.
const uint8_t FINE_STEPS = 4;
const int16_t FINE_RANGE = 24; // Commanded steps either side of first sighting.
const uint8_t FINE_SWEEPS = 2;

const uint16_t values[7] = {1,5,10,20,50,100,500};
// Mean of the user's three readings per bill, normalized as 1000 * RGB/C.
// $5 and $20 updated using the subsequent READ measurements at 50 ms.
const float reference[7][3] = {
  {356.510f,354.841f,246.148f}, {424.460f,312.518f,223.309f},
  {306.763f,375.433f,277.343f}, {366.068f,368.575f,221.479f},
  {347.133f,333.696f,284.171f}, {427.695f,336.165f,197.813f},
  {494.483f,312.229f,150.461f}
};

enum Mode { IDLE, MANUAL, SEARCH_MOVE, SEARCH_WAIT };
Mode mode = IDLE;
bool sensorOK = false, live = false;
uint8_t phase = 0, remaining = 0, matches = 0;
int8_t target = -1;
unsigned long lastStepUs = 0, stillSince = 0, searchStart = 0;
unsigned long moved = 0, lastPrint = 0;
char command[32];
uint8_t commandLength = 0;
bool overflow = false;
int8_t carouselDirection = FORWARD, rollerDirection = 0, liftDirection = 0;
uint8_t rollerPhase = 0, liftPhase = 0;
unsigned long lastRollerStep = 0, lastLiftStep = 0;
bool fine = false, fineForward = false;
int16_t fineOffset = 0;
uint8_t fineSweeps = 0, fineCooldown = 0;

void updateOtherMotors() {
  unsigned long now = millis();
  if (rollerDirection && now-lastRollerStep >= 2) {
    lastRollerStep = now;
    rollerPhase = (rollerPhase + rollerDirection + 8) % 8;
    for (uint8_t i=0; i<4; ++i) digitalWrite(rollerPins[i], phases[rollerPhase][i]);
  }
  if (liftDirection && now-lastLiftStep >= 5) {
    lastLiftStep = now;
    liftPhase = (liftPhase + liftDirection + 8) % 8;
    for (uint8_t i=0; i<4; ++i) digitalWrite(liftPins[i], phases[liftPhase][i]);
  }
}

void stopAll() {
  stopMotion(true);
  rollerDirection = liftDirection = 0;
  live = false;
  for (uint8_t i=0; i<4; ++i) {
    digitalWrite(rollerPins[i], LOW);
    digitalWrite(liftPins[i], LOW);
  }
}

void releaseMotor() {
  for (uint8_t i=0; i<4; ++i) digitalWrite(motorPins[i], LOW);
}

void stopMotion(bool release) {
  mode = IDLE;
  matches = 0;
  fine = false;
  fineCooldown = 0;
  if (release) releaseMotor();
  stillSince = millis();
}

void fault(const __FlashStringHelper *message) {
  stopMotion(true);
  live = false;
  Serial.println(message);
}

void stepMotor() {
  phase = (phase + carouselDirection + 8) % 8;
  for (uint8_t i=0; i<4; ++i) digitalWrite(motorPins[i], phases[phase][i]);
}

// Direct burst read avoids getRawData()'s blocking integration delay.
// TCS34725: command bit 0x80; auto-increment 0x20; CDATAL register 0x14.
bool readRegisters(uint8_t reg, uint8_t count, uint8_t *out) {
  Wire.beginTransmission(0x29);
  Wire.write(uint8_t(0xA0 | reg));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(uint8_t(0x29), count) != count) return false;
  for (uint8_t i=0; i<count; ++i) out[i] = Wire.read();
  return true;
}

bool readColour(uint16_t &r, uint16_t &g, uint16_t &b, uint16_t &c) {
  uint8_t status, data[8];
  if (!readRegisters(0x13, 1, &status) || !(status & 1)) return false;
  if (!readRegisters(0x14, 8, data)) return false;
  c = uint16_t(data[0]) | (uint16_t(data[1]) << 8);
  r = uint16_t(data[2]) | (uint16_t(data[3]) << 8);
  g = uint16_t(data[4]) | (uint16_t(data[5]) << 8);
  b = uint16_t(data[6]) | (uint16_t(data[7]) << 8);
  return true;
}

int8_t classify(uint16_t r, uint16_t g, uint16_t b, uint16_t c,
                float &best, float &margin) {
  best = 9999.0f;
  margin = 0;
  if (c < MIN_CLEAR || c >= SATURATION || r >= SATURATION ||
      g >= SATURATION || b >= SATURATION) return -1;
  float sample[3] = {1000.0f*r/c, 1000.0f*g/c, 1000.0f*b/c};
  float second = 9999.0f;
  int8_t winner = -1;
  for (uint8_t i=0; i<7; ++i) {
    float sum = 0;
    for (uint8_t j=0; j<3; ++j) {
      float delta = sample[j] - reference[i][j];
      sum += delta*delta;
    }
    float distance = sqrtf(sum);
    if (distance < best) { second=best; best=distance; winner=i; }
    else if (distance < second) second=distance;
  }
  margin = second-best;
  return best <= MAX_DISTANCE && margin >= MIN_MARGIN ? winner : -1;
}

void printReading(uint16_t r, uint16_t g, uint16_t b, uint16_t c,
                  int8_t found, float distance, float margin) {
  Serial.print(F("R:")); Serial.print(r);
  Serial.print(F(" G:")); Serial.print(g);
  Serial.print(F(" B:")); Serial.print(b);
  Serial.print(F(" C:")); Serial.print(c);
  Serial.print(F(" -> "));
  if (found < 0) Serial.print(F("UNKNOWN"));
  else { Serial.print('$'); Serial.print(values[found]); }
  if (c >= MIN_CLEAR && c < SATURATION) {
    Serial.print(F(" distance:")); Serial.print(distance, 1);
    Serial.print(F(" margin:")); Serial.print(margin, 1);
  }
  Serial.println();
}

void processCommand() {
  command[commandLength] = '\0';
  if (commandLength == 1) {
    switch (command[0]) {
      case 'R': rollerDirection = -1; Serial.println(F("Roller forward")); return;
      case 'T': rollerDirection = 1; Serial.println(F("Roller backward")); return;
      case 'E': rollerDirection = 0; Serial.println(F("Roller stopped")); return;
      case 'U': liftDirection = -1; Serial.println(F("Raising lift")); return;
      case 'D': liftDirection = 1; Serial.println(F("Lowering lift")); return;
      case 'S': liftDirection = 0; Serial.println(F("Lift stopped")); return;
    }
  }
  if (strcmp(command, "READ") == 0) {
    stopMotion(false); live = true;
    Serial.println(F("Reading colours. Lower raw counts are expected at 50 ms."));
    return;
  }
  if (strcmp(command, "C") == 0) {
    stopMotion(false); live = false;
    Serial.println(F("Stopped; coils holding.")); return;
  }
  if (strcmp(command, "F") == 0 || strcmp(command, "B") == 0) {
    stopMotion(false);
    carouselDirection = command[0] == 'F' ? FORWARD : -FORWARD;
    live = false; mode = MANUAL; lastStepUs = micros();
    Serial.println(F("Carousel moving. C stops carousel; X stops all.")); return;
  }
  char *number = command;
  if (strncmp(number, "GO ", 3) == 0) number += 3;
  char *end;
  long value = strtol(number, &end, 10);
  while (*end == ' ') ++end;
  if (end != number && *end == '\0') {
    for (uint8_t i=0; i<7; ++i) if (value == values[i]) {
      if (!sensorOK) { Serial.println(F("Sensor unavailable; reset after wiring check.")); return; }
      target = i; matches = 0; moved = 0; live = false;
      fine = false; fineOffset = 0; fineSweeps = 0; fineCooldown = 0;
      carouselDirection = FORWARD;
      searchStart = stillSince = millis(); mode = SEARCH_WAIT;
      Serial.print(F("Searching for $")); Serial.println(values[target]); return;
    }
  }
  Serial.println(F("Use READ, GO 20, R/T/E, F/B/C, U/D/S, X."));
}

void handleSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'x' || ch == 'X') {
      stopAll(); commandLength = 0; overflow = false;
      Serial.println(F("ALL MOTORS STOPPED; coils released.")); continue;
    }
    if (ch == '\r' || ch == '\n') {
      if (overflow) Serial.println(F("Command too long; ignored."));
      else if (commandLength) processCommand();
      commandLength = 0; overflow = false;
    } else if (!overflow) {
      if (commandLength < sizeof(command)-1) command[commandLength++] = toupper(ch);
      else overflow = true;
    }
  }
}

void setup() {
  Serial.begin(9600);
  for (uint8_t i=0; i<4; ++i) {
    pinMode(motorPins[i], OUTPUT);
    pinMode(rollerPins[i], OUTPUT);
    pinMode(liftPins[i], OUTPUT);
  }
  stopAll();
  Wire.begin();
#if defined(WIRE_HAS_TIMEOUT)
  Wire.setWireTimeout(25000, true);
#endif
  sensorOK = sensor.begin();
  Serial.println(sensorOK ? F("TCS34725 ready.") : F("SENSOR ERROR: check wiring."));
  Serial.println(F("9600 baud + Newline. READ first; then GO 20. X = stop."));
  Serial.println(F("Roller R/T/E | Carousel F/B/C | Lift U/D/S | X stops all"));
  stillSince = millis();
}

void loop() {
  handleSerial();
  updateOtherMotors();
  unsigned long now = millis();
  if ((mode == SEARCH_MOVE || mode == SEARCH_WAIT) &&
      (now-searchStart >= SEARCH_TIMEOUT_MS || moved >= MAX_SEARCH_STEPS)) {
    fault(F("SEARCH LIMIT: target not found. Motor stopped.")); return;
  }
  if (mode == MANUAL || mode == SEARCH_MOVE) {
    unsigned long us = micros();
    if (us-lastStepUs >= STEP_US) {
      lastStepUs = us; stepMotor();
      if (mode == SEARCH_MOVE) {
        ++moved;
        if (fine) fineOffset += carouselDirection == FORWARD ? 1 : -1;
        else if (fineCooldown && carouselDirection == FORWARD) --fineCooldown;
        if (--remaining == 0) { mode = SEARCH_WAIT; stillSince = millis(); }
      }
    }
    return;
  }
  bool searching = mode == SEARCH_WAIT;
  if (!searching && !live) return;
  if (now-stillSince < FRESH_MS) return;
  if (!searching && now-lastPrint < 500) return;
  if (!sensorOK) { fault(F("SENSOR ERROR: reset after checking wiring.")); return; }
  uint16_t r,g,b,c;
  if (!readColour(r,g,b,c)) {
    sensorOK = false;
    fault(F("SENSOR READ ERROR: motor stopped. Check wiring and reset.")); return;
  }
  float distance, margin;
  int8_t found = classify(r,g,b,c,distance,margin);
  printReading(r,g,b,c,found,distance,margin);
  lastPrint = stillSince = millis();
  if (!searching) return;

  // One likely target reading activates fine search, even if still UNKNOWN.
  float targetDistance = 9999.0f;
  if (c >= MIN_CLEAR && c < SATURATION && r < SATURATION &&
      g < SATURATION && b < SATURATION) {
    float sample[3] = {1000.0f*r/c, 1000.0f*g/c, 1000.0f*b/c};
    float sum = 0;
    for (uint8_t j=0; j<3; ++j) {
      float delta = sample[j] - reference[target][j];
      sum += delta*delta;
    }
    targetDistance = sqrtf(sum);
  }
  bool likelyTarget = found == target ||
    (targetDistance <= NEAR_DISTANCE && targetDistance <= distance+0.1f &&
     margin >= MIN_MARGIN);
  if (!fine && !fineCooldown && likelyTarget) {
    fine = true; fineOffset = 0; fineForward = false; fineSweeps = 0;
    Serial.println(F("TARGET NEAR: checking in 4-step movements."));
  }

  if (found == target) {
    if (++matches >= REQUIRED_MATCHES) {
      stopMotion(false);
      Serial.print(F("FOUND $")); Serial.print(values[target]);
      Serial.print(F(" after ")); Serial.print(moved);
      Serial.println(F(" steps. Stopped; coils holding."));
    }
  } else {
    matches = 0;
    if (fine) {
      if (!fineForward && fineOffset <= -FINE_RANGE) fineForward = true;
      if (fineForward && fineOffset >= FINE_RANGE) {
        if (++fineSweeps < FINE_SWEEPS) fineForward = false;
        else {
          fine = false; fineCooldown = 48;
          Serial.println(F("Fine search inconclusive; resuming forward search."));
        }
      }
    }
    carouselDirection = fine && !fineForward ? -FORWARD : FORWARD;
    remaining = fine ? FINE_STEPS : BURST_STEPS;
    mode = SEARCH_MOVE; lastStepUs = micros();
  }
}

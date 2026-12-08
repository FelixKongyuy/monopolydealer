/*
 * ENSC 100 - Monopoly Banker
 * Motor Test (Elegoo Mega2560)
 *
 * Purpose: run each motor, and one full dispense cycle, with the measured
 * settings from include/config/calibration.h. No colour sensor needed.
 *
 * Wiring (ULN2003 IN1-IN4):
 *   Lift (rack and pinion)  D30, D31, D32, D33
 *   Carousel                A12, A13, A14, A15
 *   Output roller           A0, A1, A2, A3
 *   (same as sensor-tests/carousel-search)
 *   Driver + and - go to the power bank rails, and the power bank's -
 *   must also connect to a Mega GND.
 *
 * Start with the lift DOWN.
 *
 * Open Serial Monitor at 9600 baud and type a letter, then Enter:
 *   u  lift up       (1650 steps at 5 ms)
 *   d  lift down
 *   c  carousel one tray forward (585 steps at 1 ms)
 *   t  carousel one full turn (4096 steps at 1 ms)
 *   r  roller: push out one bill (7500 steps at 2 ms, about 15 s)
 *   g  one full dispense: lift up, wait 0.5 s, roller, lift down,
 *      carousel one tray
 *   x  stop (while a motor is running)
 *
 * If a motor goes the wrong way, change its direction below and note it in
 * calibration.h (kLiftRaiseDirection, kCarouselForward,
 * kRollerFeedDirection).
 *
 * This is a standalone test sketch, so it uses delay(). The real program
 * in src/ never does.
 */

struct Motor {
  const char* name;
  uint8_t pins[4];
  int8_t direction;  // +1 or -1
  uint8_t phase;
};

Motor lift = {"Lift", {30, 31, 32, 33}, -1, 0};  // -1: measured on the build
Motor carousel = {"Carousel", {A12, A13, A14, A15}, 1, 0};
Motor roller = {"Roller", {A0, A1, A2, A3}, -1, 0};  // -1: carousel-search

const long liftSteps = 1650;
const unsigned int liftIntervalUs = 5000;  // slower = stronger
const long carouselTurnSteps = 4096;
const long carouselTraySteps = 585;  // 4096 / 7
const unsigned int carouselIntervalUs = 1000;
const long rollerSteps = 7500;
const unsigned int rollerIntervalUs = 2000;
const unsigned long settleMs = 500;

const uint8_t halfStep[8][4] = {
    {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
    {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1},
};

bool liftUp = false;

void writePhase(Motor& m) {
  for (uint8_t i = 0; i < 4; ++i) {
    digitalWrite(m.pins[i], halfStep[m.phase][i] ? HIGH : LOW);
  }
}

void release(Motor& m) {
  for (uint8_t i = 0; i < 4; ++i) digitalWrite(m.pins[i], LOW);
}

bool stopRequested() {
  while (Serial.available() > 0) {
    const char c = Serial.read();
    if (c == 'x' || c == 'X') return true;
  }
  return false;
}

// Moves `steps` (negative = backwards). Returns false if stopped with x.
bool move(Motor& m, long steps, unsigned int intervalUs, bool hold) {
  Serial.print(F("  "));
  Serial.print(m.name);
  Serial.print(F(": "));
  Serial.print(steps);
  Serial.print(F(" steps at "));
  Serial.print(intervalUs / 1000.0, 1);
  Serial.println(F(" ms"));

  const int8_t dir = (steps >= 0 ? 1 : -1) * m.direction;
  long count = steps >= 0 ? steps : -steps;
  const unsigned long start = millis();
  bool finished = true;

  writePhase(m);
  for (long n = 0; n < count; ++n) {
    m.phase = (m.phase + (dir > 0 ? 1 : 7)) & 7;
    writePhase(m);
    delayMicroseconds(intervalUs);
    if (n % 256 == 0 && stopRequested()) {
      finished = false;
      break;
    }
  }
  if (!hold || !finished) release(m);

  Serial.print(finished ? F("  Done in ") : F("  Stopped after "));
  Serial.print((millis() - start) / 1000.0, 1);
  Serial.println(F(" s"));
  return finished;
}

bool raiseLift() {
  if (liftUp) {
    Serial.println(F("  Lift is already up."));
    return true;
  }
  const bool ok = move(lift, liftSteps, liftIntervalUs, true);
  liftUp = ok;
  return ok;
}

bool lowerLift() {
  if (!liftUp) {
    Serial.println(F("  Lift is already down."));
    return true;
  }
  const bool ok = move(lift, -liftSteps, liftIntervalUs, false);
  if (ok) liftUp = false;
  return ok;
}

void dispenseCycle() {
  Serial.println(F("Dispense cycle:"));
  if (!raiseLift()) return;
  Serial.println(F("  Waiting 0.5 s"));
  delay(settleMs);
  if (!move(roller, rollerSteps, rollerIntervalUs, false)) return;
  if (!lowerLift()) return;
  move(carousel, carouselTraySteps, carouselIntervalUs, false);
}

void printMenu() {
  Serial.println();
  Serial.println(F("u/d = lift up/down, c = carousel 1 tray, t = 1 turn,"));
  Serial.println(F("r = roller 1 bill, g = full dispense, x = stop"));
}

void setup() {
  Serial.begin(9600);
  Motor* motors[3] = {&lift, &carousel, &roller};
  for (uint8_t m = 0; m < 3; ++m) {
    for (uint8_t i = 0; i < 4; ++i) pinMode(motors[m]->pins[i], OUTPUT);
    release(*motors[m]);
  }
  Serial.println(F("ENSC 100 motor test (Mega2560). The lift must start DOWN."));
  printMenu();
}

void loop() {
  if (Serial.available() == 0) return;
  const char c = Serial.read();
  switch (c) {
    case 'u': case 'U': raiseLift(); break;
    case 'd': case 'D': lowerLift(); break;
    case 'c': case 'C':
      move(carousel, carouselTraySteps, carouselIntervalUs, false);
      break;
    case 't': case 'T':
      move(carousel, carouselTurnSteps, carouselIntervalUs, false);
      break;
    case 'r': case 'R':
      move(roller, rollerSteps, rollerIntervalUs, false);
      break;
    case 'g': case 'G': dispenseCycle(); break;
    default: return;  // ignore Enter and anything else
  }
  printMenu();
}

/*
 * ENSC 100 - Monopoly Banker
 * Pin Finder (Elegoo Mega2560)
 *
 * Purpose: find out which Mega pin goes to which wire on the stepper
 * driver (ULN2003 + 28BYJ-48) and the 4x4 keypad, so pins.h can match.
 *
 * How to use:
 *   1. Upload with the board set to "Arduino Mega or Mega 2560".
 *   2. Open Serial Monitor at 9600 baud.
 *   3. Type a letter and press Enter:
 *        s  stepper LED check: turns on each stepper pin for 1.5 s
 *        r  run the stepper one turn forward, then one turn back
 *        k  keypad finder: press the keys it asks for, it prints
 *           the pins.h lines for your wiring
 *        x  stop whatever is running
 *
 * Wiring checked (edit the two lists below if yours is different):
 *   Stepper driver IN1-IN4 -> A0-A3. Driver + -> 5V, - -> GND.
 *   Keypad ribbon (8 wires)  -> A4-A11.
 *
 * Note: this is a standalone test sketch, so it uses delay(). The real
 * project code in lib/ never does.
 */

const uint8_t stepperPins[4] = {A0, A1, A2, A3};  // IN1, IN2, IN3, IN4
const uint8_t keypadPins[8] = {A4, A5, A6, A7, A8, A9, A10, A11};

const int stepsPerTurn = 4096;   // 28BYJ-48 in half-step mode
const int stepDelayMs = 2;       // about 8 seconds per turn

// Half-step pattern for IN1-IN4.
const uint8_t halfStep[8][4] = {
    {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
    {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1},
};

const uint8_t noPin = 255;

// ---------- Helpers ----------

// Prints a pin the way it is labelled on the board, e.g. "A4" or "D22".
void printPin(uint8_t pin) {
  if (pin >= A0) {
    Serial.print('A');
    Serial.print(pin - A0);
  } else {
    Serial.print('D');
    Serial.print(pin);
  }
}

// True if the user typed x (stop).
bool stopRequested() {
  while (Serial.available() > 0) {
    const char c = Serial.read();
    if (c == 'x' || c == 'X') return true;
  }
  return false;
}

void printMenu() {
  Serial.println();
  Serial.println(F("s = stepper LED check, r = run stepper, k = keypad finder"));
}

// ---------- Stepper ----------

void releaseCoils() {
  for (uint8_t i = 0; i < 4; ++i) digitalWrite(stepperPins[i], LOW);
}

void stepperLedCheck() {
  Serial.println(F("Watch the 4 LEDs (A, B, C, D) on the driver board."));
  Serial.println(F("They should light A, then B, then C, then D."));
  for (uint8_t i = 0; i < 4; ++i) {
    Serial.print(F("  "));
    printPin(stepperPins[i]);
    Serial.print(F(" on (should be LED "));
    Serial.print(static_cast<char>('A' + i));
    Serial.println(F(")"));
    digitalWrite(stepperPins[i], HIGH);
    delay(1500);
    digitalWrite(stepperPins[i], LOW);
    if (stopRequested()) break;
  }
  Serial.println(F("If an LED never lit, that wire is loose or on another pin."));
  Serial.println(F("If they lit out of order, swap wires until it is A, B, C, D."));
}

// Returns false if stopped early.
bool turnOnce(int direction) {
  int phase = 0;
  for (int n = 0; n < stepsPerTurn; ++n) {
    phase = (phase + direction + 8) % 8;
    for (uint8_t i = 0; i < 4; ++i) {
      digitalWrite(stepperPins[i], halfStep[phase][i] ? HIGH : LOW);
    }
    delay(stepDelayMs);
    if (n % 256 == 0 && stopRequested()) return false;
  }
  return true;
}

void runStepper() {
  Serial.println(F("One turn forward..."));
  if (turnOnce(1)) {
    Serial.println(F("One turn back..."));
    turnOnce(-1);
  }
  releaseCoils();
  Serial.println(F("Done. It should have turned smoothly both ways."));
  Serial.println(F("Buzzing or shaking in place = IN pins out of order (run s)."));
  Serial.println(F("LEDs flash but no movement = check the motor plug and 5V."));
}

// ---------- Keypad ----------

void keypadPinsIdle() {
  for (uint8_t i = 0; i < 8; ++i) pinMode(keypadPins[i], INPUT_PULLUP);
}

// A pressed key connects one row wire to one column wire. Pulls each pin
// LOW in turn and looks for another pin that follows it.
bool findPair(uint8_t& a, uint8_t& b) {
  for (uint8_t i = 0; i < 8; ++i) {
    pinMode(keypadPins[i], OUTPUT);
    digitalWrite(keypadPins[i], LOW);
    delayMicroseconds(50);
    for (uint8_t j = i + 1; j < 8; ++j) {
      if (digitalRead(keypadPins[j]) == LOW) {
        pinMode(keypadPins[i], INPUT_PULLUP);
        a = keypadPins[i];
        b = keypadPins[j];
        return true;
      }
    }
    pinMode(keypadPins[i], INPUT_PULLUP);
  }
  return false;
}

// Asks for one key and records its two pins. Returns false if stopped.
bool waitForKey(char key, uint8_t& a, uint8_t& b) {
  Serial.print(F("  Press "));
  Serial.print(key);
  Serial.print(F(" ... "));
  while (!findPair(a, b)) {
    if (stopRequested()) return false;
    delay(5);
  }
  printPin(a);
  Serial.print(F(" + "));
  printPin(b);
  Serial.println();
  // Wait for release so one press is not counted twice.
  uint8_t x, y;
  uint8_t clearCount = 0;
  while (clearCount < 10) {
    clearCount = findPair(x, y) ? 0 : clearCount + 1;
    delay(5);
  }
  return true;
}

uint8_t sharedPin(uint8_t a1, uint8_t b1, uint8_t a2, uint8_t b2) {
  if (a1 == a2 || a1 == b2) return a1;
  if (b1 == a2 || b1 == b2) return b1;
  return noPin;
}

// The pin of the pair that is not `known`, or noPin if `known` isn't in it.
uint8_t otherPin(uint8_t a, uint8_t b, uint8_t known) {
  if (a == known) return b;
  if (b == known) return a;
  return noPin;
}

void printPinList(const uint8_t pins[4]) {
  for (uint8_t i = 0; i < 4; ++i) {
    printPin(pins[i]);
    if (i < 3) Serial.print(F(", "));
  }
}

void keypadFinder() {
  // Layout: 1 2 3 A / 4 5 6 B / 7 8 9 C / * 0 # D
  // These 7 keys are enough to tell every row and column apart.
  const char order[7] = {'1', '2', '4', '7', '*', '3', 'A'};
  uint8_t pa[7], pb[7];

  Serial.println(F("Keypad finder. Press each key once when asked."));
  keypadPinsIdle();
  for (uint8_t k = 0; k < 7; ++k) {
    if (!waitForKey(order[k], pa[k], pb[k])) {
      Serial.println(F("Stopped."));
      return;
    }
  }

  uint8_t rows[4], cols[4];
  rows[0] = sharedPin(pa[0], pb[0], pa[1], pb[1]);           // 1 and 2
  cols[0] = otherPin(pa[0], pb[0], rows[0]);                 // 1
  cols[1] = otherPin(pa[1], pb[1], rows[0]);                 // 2
  rows[1] = otherPin(pa[2], pb[2], cols[0]);                 // 4
  rows[2] = otherPin(pa[3], pb[3], cols[0]);                 // 7
  rows[3] = otherPin(pa[4], pb[4], cols[0]);                 // *
  cols[2] = otherPin(pa[5], pb[5], rows[0]);                 // 3
  cols[3] = otherPin(pa[6], pb[6], rows[0]);                 // A

  for (uint8_t i = 0; i < 4; ++i) {
    if (rows[i] == noPin || cols[i] == noPin) {
      Serial.println(F("Those presses don't fit a 4x4 keypad. Check for a"));
      Serial.println(F("loose wire or a wrong key, then run k again."));
      return;
    }
  }

  Serial.println();
  Serial.print(F("Rows (top to bottom):    "));
  printPinList(rows);
  Serial.println();
  Serial.print(F("Columns (left to right): "));
  printPinList(cols);
  Serial.println();
  Serial.println(F("Lines for include/config/pins.h:"));
  Serial.print(F("constexpr uint8_t kPinKeypadRows[kKeypadRows] = {"));
  printPinList(rows);
  Serial.println(F("};"));
  Serial.print(F("constexpr uint8_t kPinKeypadCols[kKeypadCols] = {"));
  printPinList(cols);
  Serial.println(F("};"));
}

// ---------- Main ----------

void setup() {
  Serial.begin(9600);
  for (uint8_t i = 0; i < 4; ++i) pinMode(stepperPins[i], OUTPUT);
  releaseCoils();
  keypadPinsIdle();
  Serial.println(F("ENSC 100 pin finder (Mega2560)"));
  printMenu();
}

void loop() {
  if (Serial.available() == 0) return;
  const char c = Serial.read();
  if (c == 's' || c == 'S') {
    stepperLedCheck();
  } else if (c == 'r' || c == 'R') {
    runStepper();
  } else if (c == 'k' || c == 'K') {
    keypadFinder();
  } else {
    return;  // ignore Enter and anything else
  }
  printMenu();
}


/*
 * ENSC 100 - Monopoly Banker
 * Infrared Avoidance Sensor Test
 *
 * Purpose: Detect bills leaving the output mechanism.
 *
 * Wiring:
 * +   -> 5V
 * -   -> GND
 * S   -> D3
 * EN  -> Jumper enabled
 */

const int sensorPin = 3;
const unsigned long debounceTime = 20;

int previousReading = -1;
int stableState = -1;

unsigned long lastChangeTime = 0;

void setup() {
    pinMode(sensorPin, INPUT);
    Serial.begin(9600);
    Serial.println("Avoidance sensor test");
}

void loop() {
    int reading = digitalRead(sensorPin);

    // Restart timer whenever the raw reading changes.
    if (reading != previousReading) {
        lastChangeTime = millis();
        previousReading = reading;
    }

    // Only accept readings that remain stable.
    if (millis() - lastChangeTime >= debounceTime) {
        if (reading != stableState) {
            stableState = reading;

            if (stableState == LOW) {
                Serial.println("Bill detected");
            } else {
                Serial.println("No bill detected");
            }
        }
    }
}

/*
 * CALIBRATION AND TESTING:
 *
 * Both potentiometers may require adjustment.
 * One (left one when wires are at bottom) controls detection distance and the other (right)
 * controls the infrared operating frequency. Turn left max clockwise for closest distance, and then right max counter clockwise for most stable frequency (based on zens tests)
 *
 * Incorrect frequency calibration can cause
 * significant bouncing, even without an object
 * in front of the sensor.
 *
 * Adjust both to minimize hardware bouncing before
 * relying on software debouncing.
 *
 * Test with every Monopoly bill denomination at
 * the intended mounting distance and feeding speed.
 *
 * DEBOUNCING:
 *
 * A reading must remain stable for 20 milliseconds
 * before being accepted.
 *
 * Uses millis() rather than delay() to avoid
 * interfering with simultaneous motor operation
 * when integrated into the main program.
 *
 * REVISION HISTORY:
 * v1.0 - 2026-12-01 - Initial sensor test.
 * v1.1 - 2026-12-01 - Added non-blocking debounce
 *                     and calibration observations.
 */

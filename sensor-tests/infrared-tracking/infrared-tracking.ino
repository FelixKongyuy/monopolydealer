//NOTE: IF THE BILL IS TOO CLOSE TO THE CENSOR IT WILL NOT DETECT REFLECTED INFARED, AND WILL NOT SENSE THE BILL.
/*
 * ENSC 100 - Monopoly Banker
 * Infrared Tracking Sensor Test
 *
 * Wiring:
 * + -> 5V
 * - -> GND
 * S -> D3
 */

const int sensorPin = 3;
const unsigned long debounceTime = 50;

int previousReading = -1;
int stableState = -1;

unsigned long lastChangeTime = 0;

void setup() {
    pinMode(sensorPin, INPUT);
    Serial.begin(9600);
    Serial.println("Infrared tracking sensor test");
}

void loop() {
    int reading = digitalRead(sensorPin);

    // Restart timer whenever the raw reading changes.
    if (reading != previousReading) {
        lastChangeTime = millis();
        previousReading = reading;
    }

    // Accept the reading once it has remained stable.
    if (millis() - lastChangeTime >= debounceTime) {
        if (reading != stableState) {
            stableState = reading;

            Serial.print("Sensor state: ");
            Serial.println(stableState);
        }
    }
}

/*
 * CALIBRATION:
 * Adjust the potentiometer until detection is reliable.
 * Test with every bill denomination and at the intended
 * mounting distance.
 *
 * DEBOUNCING:
 * A reading must remain unchanged for 10 milliseconds
 * before being accepted as a valid state change.
 *
 * millis() is used instead of delay() so that the Arduino
 * can continue operating motors and monitoring sensors
 * simultaneously when integrated into the main program.
 *
 * REVISION HISTORY:
 * v1.0 - 2026-12-01 - Initial sensor test.
 * v1.1 - 2026-12-01 - Added non-blocking debounce.
 */

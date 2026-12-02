/*
    MAGNETIC REED SWITCH - CAROUSEL CALIBRATION

    Purpose:
    The magnetic reed switch is used to establish the home
    position of the carousel. Once calibrated, the stepper
    motor can track the positions of all bill compartments
    by counting steps.

    How it works:
    The sensor is binary (ON/OFF), meaning it cannot measure
    the strength or distance of the magnet. It will remain
    triggered across a small range of carousel rotation.

    To accurately determine the centre of this range:

    1. Slowly rotate the carousel until the sensor triggers.
    2. Record the motor step at which it triggers.
    3. Continue rotating until the sensor stops triggering.
    4. Record the motor step at which it stops triggering.
    5. Calculate the centre using:

       centreStep = (startStep + endStep) / 2;

    6. Return to the centre and establish it as the home
       position of the carousel.

    Example:
    Sensor triggers at step 100.
    Sensor releases at step 120.
    Home position = (100 + 120) / 2 = step 110.

    We need to calculate the home position on each pass of the carousel and use it to verify the carousel is not out of step. 

    Testing and mounting requirements:
    - Magnet orientation matters significantly. Rotate the
      magnet to find its most reliable orientation.
    - Test the maximum and reliable triggering distances.
    - Ensure the magnet can trigger the sensor without
      physically contacting it.
    - Ensure the sensor remains triggered when the magnet
      is stationary within the detection range.
    - Ensure each pass produces one continuous detection
      window, rather than multiple separate triggers.
    - Test at the intended carousel rotation speed.
    - Repeat calibration at least 20 times to verify
      positioning accuracy and repeatability.
    - Account for mechanical backlash when returning to
      the centre position.

    Initial testing:
    The weaker magnet did not reliably trigger the sensor.
    A stronger magnet worked significantly better after
    adjusting its orientation.

    The final mounting distance and orientation still need
    to be determined during physical prototype testing.

    This test program only reads the sensor. The carousel
    calibration algorithm will be implemented separately.
*/

const int magnetPin = 2;
int lastState = -1;

void setup() {
    pinMode(magnetPin, INPUT_PULLUP);
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(9600);
}

void loop() {
    int state = digitalRead(magnetPin);

    if (state != lastState) {
        Serial.print("Sensor state: ");
        Serial.println(state);
        lastState = state;
    }

    digitalWrite(LED_BUILTIN, state);
}
// main.cpp - builds every part and runs them. No logic lives here.
// Owner: Zen.

#include <Arduino.h>

#include "Apds9960ColorSensor.h"
#include "CarouselBank.h"
#include "DebouncedButton.h"
#include "LcdDisplay.h"
#include "MatrixKeypad.h"
#include "PlayerInterface.h"
#include "SimulatedBank.h"
#include "StepperCarousel.h"
#include "StepperLift.h"
#include "StepperRoller.h"
#include "Uln2003Stepper.h"
#include "config/calibration.h"
#include "config/pins.h"

// true = fake backend, so the menus can be tested with no motors attached.
constexpr bool kUseSimulatedBank = false;

// Bills loaded in each tray at power-up: $1, $5, $10, $20, $50, $100, $500.
// Change these to what is really in the trays.
constexpr BillCounts kStartStock = {{10, 10, 10, 10, 10, 10, 10}};

// ---------- Hardware ----------
LcdDisplay display(kPinLcdRs, kPinLcdEnable, kPinLcdD4, kPinLcdD5, kPinLcdD6,
                   kPinLcdD7);
MatrixKeypad keypad(kPinKeypadRows, kPinKeypadCols);
DebouncedButton passGoButton(kPinPassGo);

Uln2003Stepper liftMotor(kPinLiftIn1, kPinLiftIn2, kPinLiftIn3, kPinLiftIn4,
                         /*holdWhenIdle=*/true);
Uln2003Stepper carouselMotor(kPinCarouselIn1, kPinCarouselIn2,
                             kPinCarouselIn3, kPinCarouselIn4,
                             /*holdWhenIdle=*/false);
Uln2003Stepper rollerMotor(kPinOutputRollerIn1, kPinOutputRollerIn2,
                           kPinOutputRollerIn3, kPinOutputRollerIn4,
                           /*holdWhenIdle=*/false);
Apds9960ColorSensor traySensor(kPinTrayLed);

// ---------- Mechanisms ----------
StepperLift lift(liftMotor, LiftConfig{kLiftRaiseSteps, kLiftStepIntervalUs,
                                       kLiftRaiseDirection});
StepperCarousel carousel(
    carouselMotor, traySensor,
    CarouselConfig{kCarouselStepsPerRev, kCarouselStepIntervalUs,
                   kCarouselDirection, kCarouselSearchSteps,
                   kCarouselEdgeToCentreSteps, kCarouselMaxCorrections,
                   kTrayColors, kTrayColorMaxDistance, kTrayColorMinClear});
StepperRoller outputRoller(
    rollerMotor, RollerConfig{kRollerFeedSteps, kRollerStepIntervalUs,
                              kRollerFeedDirection});

// ---------- Backend ----------
SimulatedBank simulatedBank;
CarouselBank carouselBank(carousel, lift, outputRoller);
IBank& bank = kUseSimulatedBank ? static_cast<IBank&>(simulatedBank)
                                : static_cast<IBank&>(carouselBank);

// ---------- App ----------
PlayerInterface ui(keypad, display, passGoButton, bank);

void setup() {
  display.begin();
  keypad.begin();
  passGoButton.begin();

  if (!kUseSimulatedBank) {
    traySensor.begin();
    lift.begin();
    carousel.begin();
    outputRoller.begin();
    carouselBank.begin(kStartStock);  // starts by finding the tray in place
  }

  ui.begin(millis());
}

void loop() {
  const uint32_t now = millis();

  keypad.update();
  passGoButton.update();

  if (kUseSimulatedBank) {
    simulatedBank.update(now);
  } else {
    lift.update();
    carousel.update();
    outputRoller.update();
    carouselBank.update(now);
  }

  ui.update(now);
}

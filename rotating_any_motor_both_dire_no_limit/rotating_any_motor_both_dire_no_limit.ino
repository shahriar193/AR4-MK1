// Teensy 4.1 - AR4 MK1 J1 Motor Simple Test
// CW button → clockwise
// CCW button → counter-clockwise
// Limit switch ignored


#include <Arduino.h>

struct Stepper {
  int pul_pin;   // PUL- pin
  int dir_pin;   // DIR- pin
};

// Stepper J1 = {0, 1};  // PUL- on pin 0, DIR- on pin 1
// Stepper J1 = {2, 3};  // PUL- on pin 0, DIR- on pin 2
// Stepper J1 = {4, 5};  // PUL- on pin 0, DIR- on pin 3
// Stepper J1 = {6, 7};  // PUL- on pin 0, DIR- on pin 4
// Stepper J1 = {8, 9};  // PUL- on pin 0, DIR- on pin 5
Stepper J1 = {24, 25};  // PUL- on pin 0, DIR- on pin 6

const int CW_BUTTON_PIN  = 14;
const int CCW_BUTTON_PIN = 16;

const int STEP_DELAY_US = 1000;  // adjust speed

void setup() {
  pinMode(J1.pul_pin, OUTPUT);
  pinMode(J1.dir_pin, OUTPUT);

  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);
}

void setDirection(Stepper motor, bool clockwise) {
  digitalWrite(motor.dir_pin, clockwise ? LOW : HIGH); // changing this but this is right. below is changed
  // digitalWrite(motor.dir_pin, clockwise ? HIGH : LOW);
}

void stepMotor(Stepper motor) {
  digitalWrite(motor.pul_pin, LOW);
  delayMicroseconds(STEP_DELAY_US);
  digitalWrite(motor.pul_pin, HIGH);
  delayMicroseconds(STEP_DELAY_US);
}

void loop() {
  bool cw_pressed  = (digitalRead(CW_BUTTON_PIN)  == LOW);
  bool ccw_pressed = (digitalRead(CCW_BUTTON_PIN) == LOW);

  if (cw_pressed) {
    setDirection(J1, true);   // CW
    stepMotor(J1);
  }
  else if (ccw_pressed) {
    setDirection(J1, false);  // CCW
    stepMotor(J1);
  }
}

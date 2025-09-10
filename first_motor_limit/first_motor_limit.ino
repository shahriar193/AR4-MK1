// This program controls the J1 stepper motor of the AR4-MK1 robotic arm
// using a Teensy 4.1.
//
// It is designed to test a single motor's functionality with two
// directional buttons and a single limit switch for homing.
//
// !!! WARNING !!!
// This program uses only one limit switch and does not have a comprehensive
// safety routine for all joints. Please use extreme caution.
// !!! WARNING !!!

#include <Arduino.h>

// A simple struct to hold motor pin data for a single joint
struct Stepper {
  int pul_pin;     // Corresponds to PUL+ on the driver
  int dir_pin;     // Corresponds to DIR+ on the driver
};

// Define pin connections for the J1 motor and others for reference
Stepper J1 = {0, 1};
Stepper J2 = {2, 3};
Stepper J3 = {4, 5};
Stepper J4 = {6, 7};
Stepper J5 = {8, 9};
Stepper J6 = {10, 11};

// Pushbutton pins for clockwise and counter-clockwise control
const int CW_BUTTON_PIN = 14;
const int CCW_BUTTON_PIN = 16;

// Limit switch pin for the J1 motor's reverse limit
const int J1_REVERSE_LIMIT_PIN = 23;

// Motor state variables
volatile long current_steps = 0;

// Movement parameters
const int STEP_DELAY_US = 2000; // Very slow speed for testing

void setup() {
  Serial.begin(9600);
  while (!Serial);

  Serial.println("Teensy AR4-MK1 Single Motor Test Program with Directional Buttons");
  Serial.println("------------------------------------------------------------------");
  Serial.println("Press the CW button (pin 14) to move clockwise.");
  Serial.println("Press the CCW button (pin 16) to move counter-clockwise.");
  Serial.println("If the motor hits the reverse limit switch, it will stop, back off one step, and reset its counter.");

  // Configure motor pins as outputs
  pinMode(J1.pul_pin, OUTPUT);
  pinMode(J1.dir_pin, OUTPUT);

  // Configure button pins as inputs with pull-up resistors
  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);
  
  // Configure limit switch pin as input with a pull-up resistor
  pinMode(J1_REVERSE_LIMIT_PIN, INPUT_PULLUP);
}

void loop() {
  // Read the current state of the buttons
  bool cw_button_state = digitalRead(CW_BUTTON_PIN);
  bool ccw_button_state = digitalRead(CCW_BUTTON_PIN);
  
  // --- Start of corrected logic ---
  
  // First, check if both buttons are pressed at the same time. If so, do nothing.
  if (cw_button_state == LOW && ccw_button_state == LOW) {
    // If both buttons are pressed, stop the motor and wait
    digitalWrite(J1.pul_pin, LOW);
    Serial.println("Both buttons pressed. No movement.");
    return; // Exit the loop and start over
  }
  
  // Check the limit switch status
  bool limit_switch_state = digitalRead(J1_REVERSE_LIMIT_PIN);
  
  // If the limit switch is triggered, stop and home the motor.
  if (limit_switch_state == LOW) { // Switch is not pressed
    // Check if the CW button is being pressed and if the limit switch is not triggered
    if (cw_button_state == LOW) {
      // Move motor clockwise
      digitalWrite(J1.dir_pin, HIGH);
      digitalWrite(J1.pul_pin, HIGH);
      delayMicroseconds(STEP_DELAY_US);
      digitalWrite(J1.pul_pin, LOW);
      delayMicroseconds(STEP_DELAY_US);
      current_steps++;
    } else if (ccw_button_state == LOW) {
      // Move motor counter-clockwise
      digitalWrite(J1.dir_pin, LOW);
      digitalWrite(J1.pul_pin, HIGH);
      delayMicroseconds(STEP_DELAY_US);
      digitalWrite(J1.pul_pin, LOW);
      delayMicroseconds(STEP_DELAY_US);
      current_steps++;
    }
  } else { // limit_switch_state is HIGH, meaning the switch is pressed
    Serial.print("Reverse limit switch triggered. Steps before homing: ");
    Serial.println(current_steps);
    
    // Stop the motor and back off one step in the opposite direction
    digitalWrite(J1.dir_pin, HIGH); // Assuming HIGH is the reverse direction from the limit
    digitalWrite(J1.pul_pin, HIGH);
    delayMicroseconds(STEP_DELAY_US);
    digitalWrite(J1.pul_pin, LOW);
    delayMicroseconds(STEP_DELAY_US);
    
    Serial.println("Backed off one step. Step counter reset.");
    current_steps = 0;
  }
}

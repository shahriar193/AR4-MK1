// Teensy 4.1 - J1 Stepper with Limit Switch Reference

struct Stepper {
  int pul_pin;   // PUL- pin
  int dir_pin;   // DIR- pin
};

Stepper J1 = {0, 1};  // PUL- on pin 0, DIR- on pin 1

const int CW_BUTTON_PIN  = 14;  // Clockwise button
const int CCW_BUTTON_PIN = 16;  // Counter-clockwise button
const int J1_LIMIT_PIN   = 23;  // Limit switch pin

volatile long step_count = 0;
const int STEP_DELAY_US = 300;

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("Stepper + Limit Switch Test");

  // Motor pins
  pinMode(J1.pul_pin, OUTPUT);
  pinMode(J1.dir_pin, OUTPUT);

  // Button pins
  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);

  // Limit switch pin (using NC wiring: LOW = not pressed, HIGH = pressed)
  pinMode(J1_LIMIT_PIN, INPUT_PULLUP);
}

void setDirection(Stepper motor, bool clockwise) {
  digitalWrite(motor.dir_pin, clockwise ? LOW : HIGH);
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
  bool limit_hit   = (digitalRead(J1_LIMIT_PIN)   == HIGH); // HIGH = pressed (because NC wiring)

  // --- CLOCKWISE (away from limit) ---
  if (cw_pressed) {
    setDirection(J1, true);
    stepMotor(J1);
    step_count++;
    Serial.print("CW Steps: "); Serial.println(step_count);
    return;
  }

  // --- COUNTER-CLOCKWISE (towards limit) ---
  if (ccw_pressed) {
    if (limit_hit) {
      step_count = 0; // Reset when limit is hit
      Serial.println("Limit reached → Step count reset to 0");
    } else {
      setDirection(J1, false);
      stepMotor(J1);
      step_count--;
      Serial.print("CCW Steps: "); Serial.println(step_count);
    }
    return;
  }
}

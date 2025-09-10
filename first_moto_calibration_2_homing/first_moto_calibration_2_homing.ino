// Teensy 4.1 — J1 stepper (CW-end limit), consistent step signs:
// CCW step => step_count++, CW step => step_count--
// NC limit wiring: NC->GND, COM->pin 23, INPUT_PULLUP => not pressed=LOW, pressed=HIGH

struct Stepper { int pul_pin; int dir_pin; };
Stepper J1 = {0, 1};  // PUL- on 0, DIR- on 1

const int CW_BUTTON_PIN  = 14;   // active LOW
const int CCW_BUTTON_PIN = 16;   // active LOW
const int J1_LIMIT_PIN   = 23;   // active HIGH when pressed (NC wiring)

// ---- timing ----
const int STEP_PULSE_US = 3;
const int STEP_GAP_US   = 300;
const int DIR_SETUP_US  = 10;

// ---- homing / safety ----
const long HOME_MAX_STEPS      = 200000L;
const unsigned long HOME_MAX_MS = 200000UL;
const int  BACKOFF_STEPS       = 300;

// ---- polarity (adjust these TWO to match your driver/wiring) ----
// If your physical CW is opposite of what you expect, FLIP DIR_CW_LEVEL.
const bool DIR_CW_LEVEL       = LOW;   // CW = LOW, CCW = HIGH (flip to HIGH if reversed)
const bool PULSE_ACTIVE_HIGH  = false; // false: idle HIGH, pulse LOW (typical with PUL+ at +5V)

// ---- state ----
enum Dir { CW = 0, CCW = 1 };
volatile long step_count = 0;
bool homed = false;
bool last_limit = false;

// ----- low-level IO -----
inline void setDir(Dir d) {
  const bool level = (d == CW) ? DIR_CW_LEVEL : !DIR_CW_LEVEL;
  digitalWrite(J1.dir_pin, level);
  delayMicroseconds(DIR_SETUP_US);
}

inline void oneStep() {
  if (PULSE_ACTIVE_HIGH) {
    digitalWrite(J1.pul_pin, HIGH);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J1.pul_pin, LOW);
  } else {
    digitalWrite(J1.pul_pin, LOW);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J1.pul_pin, HIGH);
  }
  delayMicroseconds(STEP_GAP_US);
}

inline bool limitRaw() { return digitalRead(J1_LIMIT_PIN) == HIGH; }
bool limitPressed() {
  bool a = limitRaw(); delayMicroseconds(300);
  return a && limitRaw();
}

// ----- homing (CW toward limit) -----
bool driveCWToLimit(long maxSteps, unsigned long maxMs) {
  setDir(CW);
  long steps = 0; unsigned long t0 = millis();
  while (!limitPressed()) {
    oneStep();
    if (++steps >= maxSteps) return false;
    if (millis() - t0 >= maxMs) return false;
  }
  return true;
}

void backOffCCW(int steps) {
  setDir(CCW);
  for (int i = 0; i < steps && limitPressed(); ++i) oneStep();
}

bool creepCWToLimit() {
  setDir(CW);
  unsigned long t0 = millis();
  long guard = 0;
  while (!limitPressed()) {
    oneStep();
    delayMicroseconds(900); // creep
    if (++guard > HOME_MAX_STEPS/2) return false;
    if (millis() - t0 > HOME_MAX_MS/2) return false;
  }
  return true;
}

void home() {
  Serial.println("Homing (CW toward CW-end limit)...");
  if (limitPressed()) {
    Serial.println("On limit at boot -> backing off CCW...");
    backOffCCW(BACKOFF_STEPS);
    if (limitPressed()) { Serial.println("ERROR: cannot clear limit"); return; }
  }
  if (!driveCWToLimit(HOME_MAX_STEPS, HOME_MAX_MS)) {
    Serial.println("ERROR: homing budget/time reached before switch");
    return;
  }
  Serial.println("Limit hit (coarse).");
  backOffCCW(BACKOFF_STEPS);
  if (!creepCWToLimit()) { Serial.println("ERROR: creep failed"); return; }

  step_count = 0;         // zero at the CW limit
  homed = true;
  last_limit = true;
  Serial.println("Homed: step_count = 0 at CW limit");
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("J1 (CW-end limit) — CCW:+1, CW:-1");

  pinMode(J1.pul_pin, OUTPUT);
  pinMode(J1.dir_pin, OUTPUT);
  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(J1_LIMIT_PIN, INPUT_PULLUP);

  // set PUL idle level
  digitalWrite(J1.pul_pin, PULSE_ACTIVE_HIGH ? LOW : HIGH);

  home();
}

void loop() {
  const bool cw_btn  = (digitalRead(CW_BUTTON_PIN)  == LOW);
  const bool ccw_btn = (digitalRead(CCW_BUTTON_PIN) == LOW);
  const bool limit_now = limitPressed();

  // Zero once on rising edge during operation as a safety
  if (limit_now && !last_limit) {
    step_count = 0;
    Serial.println("Limit hit -> step_count = 0");
  }
  last_limit = limit_now;

  if (!homed) return;

  if (cw_btn ^ ccw_btn) {
    const Dir want = cw_btn ? CW : CCW;

    // If on limit, only allow CCW (away from CW end)
    if (limit_now && want != CCW) {
      Serial.println("AT LIMIT: blocked. Move CCW to clear.");
      return;
    }

    // Perform the step
    setDir(want);
    oneStep();

    // ***** CONSISTENT SIGN LOGIC *****
    if (want == CCW) {
      step_count += 1;   // CCW is +1 (away from the CW limit)
      Serial.print("CCW step -> count: ");
    } else { // CW
      step_count -= 1;   // CW is -1 (toward the CW limit)
      Serial.print("CW step  -> count: ");
    }
    Serial.println(step_count);
  }
}

// Teensy 4.1 — J2 stepper (CW-end limit), slowed for direct drive
// Limit wiring: NC -> GND, COM -> pin 22; pinMode(INPUT_PULLUP) => not pressed=LOW, pressed=HIGH

struct Stepper { int pul_pin; int dir_pin; };

// TODO: set these to YOUR actual J2 driver pins:
Stepper J2 = {2, 3};   // example: PUL- on 2, DIR- on 3

const int CW_BUTTON_PIN  = 14;   // active LOW
const int CCW_BUTTON_PIN = 16;   // active LOW
const int J2_LIMIT_PIN   = 22;   // NC wiring, active HIGH when pressed

// ---------- POLARITY / TIMING (tuned slower for direct-drive) ----------
const bool DIR_CW_LEVEL      = LOW;   // CW = LOW, CCW = HIGH. Flip to HIGH if your CW/CCW is reversed.
const bool PULSE_ACTIVE_HIGH = false; // false: idle HIGH, pulse LOW (typical with PUL+ at +5V)
const int  DIR_SETUP_US      = 10;    // >= 5–10us after DIR change before first step
const int  STEP_PULSE_US     = 3;     // >= 2–5us
const int  STEP_GAP_US_FAST  = 1200;  // BIGGER = SLOWER. (direct-drive → use larger gap)
const int  STEP_GAP_US_SLOW  = 3000;  // creep speed for precise edge

// ---------- HOMING / SAFETY ----------
const int  BACKOFF_STEPS        = 200;      // steps to clear switch after coarse hit
const long HOME_MAX_STEPS       = 120000L;  // generous but safe cap
const unsigned long HOME_MAX_MS = 20000UL;  // 20s time cap

// ---------- STATE ----------
enum Dir { CW = 0, CCW = 1 };
volatile long step_count = 0;   // CCW increments (+1), CW decrements (–1)
bool homed = false;
bool last_limit = false;

// ----- low-level IO -----
inline void setDir(Dir d) {
  const bool level = (d == CW) ? DIR_CW_LEVEL : !DIR_CW_LEVEL;
  digitalWrite(J2.dir_pin, level);
  delayMicroseconds(DIR_SETUP_US);
}

inline void oneStep(int gap_us) {
  if (PULSE_ACTIVE_HIGH) {
    digitalWrite(J2.pul_pin, HIGH);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J2.pul_pin, LOW);
  } else {
    digitalWrite(J2.pul_pin, LOW);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J2.pul_pin, HIGH);
  }
  delayMicroseconds(gap_us);
}

inline bool limitRaw() { return digitalRead(J2_LIMIT_PIN) == HIGH; }
bool limitPressed() {
  bool a = limitRaw(); delayMicroseconds(300);
  return a && limitRaw();
}

// ----- homing (CW toward CW-end limit) -----
bool driveCWToLimit(long maxSteps, unsigned long maxMs) {
  setDir(CW);
  long steps = 0; unsigned long t0 = millis();
  while (!limitPressed()) {
    oneStep(STEP_GAP_US_FAST);
    if (++steps >= maxSteps) return false;
    if (millis() - t0 >= maxMs) return false;
  }
  return true;
}

void backOffCCW(int steps) {
  setDir(CCW);
  for (int i = 0; i < steps && limitPressed(); ++i) oneStep(STEP_GAP_US_FAST);
}

bool creepCWToLimit() {
  setDir(CW);
  unsigned long t0 = millis();
  long guard = 0;
  while (!limitPressed()) {
    oneStep(STEP_GAP_US_SLOW);
    if (++guard > HOME_MAX_STEPS/2) return false;
    if (millis() - t0 > HOME_MAX_MS/2) return false;
  }
  return true;
}

void home_J2() {
  Serial.println("Homing J2 (CW toward CW-end limit)...");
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

  step_count = 0;   // zero at CW limit
  homed = true;
  last_limit = true;
  Serial.println("J2 homed: step_count = 0 at CW limit");
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("J2 (CW-end limit) — CCW:+1, CW:-1 (slowed)");

  pinMode(J2.pul_pin, OUTPUT);
  pinMode(J2.dir_pin, OUTPUT);
  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(J2_LIMIT_PIN, INPUT_PULLUP);

  // Set PUL idle level
  digitalWrite(J2.pul_pin, PULSE_ACTIVE_HIGH ? LOW : HIGH);

  home_J2();
}

void loop() {
  const bool cw_btn  = (digitalRead(CW_BUTTON_PIN)  == LOW);
  const bool ccw_btn = (digitalRead(CCW_BUTTON_PIN) == LOW);
  const bool limit_now = limitPressed();

  // Zero once on rising edge during operation (safety)
  if (limit_now && !last_limit) {
    step_count = 0;
    Serial.println("Limit hit -> step_count = 0");
  }
  last_limit = limit_now;

  if (!homed) return;

  if (cw_btn ^ ccw_btn) {
    const Dir want = cw_btn ? CW : CCW;

    // If at the limit, only allow moving AWAY (CCW)
    if (limit_now && want != CCW) {
      Serial.println("AT LIMIT: blocked. Move CCW to clear.");
      return;
    }

    // Step with appropriate speed (use FAST for jog; SLOW is only for creep in homing)
    setDir(want);
    oneStep(STEP_GAP_US_FAST);

    // Consistent sign convention
    if (want == CCW) {
      step_count += 1;   // CCW = +1 (away from CW end)
      Serial.print("CCW step -> count: ");
    } else {
      step_count -= 1;   // CW = -1 (toward CW end)
      Serial.print("CW step  -> count: ");
    }
    Serial.println(step_count);
  }
}

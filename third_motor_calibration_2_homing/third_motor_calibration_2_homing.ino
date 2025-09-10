// Teensy 4.1 — J3 stepper (CCW-end limit), homing + hard stop w/ post-step check
// Limit wiring: NC -> GND, COM -> pin 21; INPUT_PULLUP => not pressed=LOW, pressed=HIGH

struct Stepper { int pul_pin; int dir_pin; };
// TODO: set to YOUR actual J3 driver pins:
Stepper J3 = {2 , 3};   // example: PUL- on 4, DIR- on 5

const int CW_BUTTON_PIN  = 14;   // active LOW
const int CCW_BUTTON_PIN = 16;   // active LOW
const int J3_LIMIT_PIN   = 21;   // NC wiring, active HIGH when pressed

// ---------- POLARITY / TIMING ----------
const bool DIR_CW_LEVEL      = HIGH;   // CW = LOW, CCW = HIGH. Flip to HIGH if your CW/CCW are reversed.
const bool PULSE_ACTIVE_HIGH = false; // false: idle HIGH, pulse LOW (typical when PUL+ is tied to +5V)
const int  DIR_SETUP_US      = 10;    // >=5–10us after DIR change before first step
const int  STEP_PULSE_US     = 3;     // >=2–5us pulse width
const int  STEP_GAP_US_FAST  = 600;   // jogging speed (bigger = slower)
const int  STEP_GAP_US_SLOW  = 2000;  // creep speed for precise edge

// ---------- HOMING / SAFETY ----------
const int  BACKOFF_STEPS        = 200;       // steps to clear switch after coarse hit
const long HOME_MAX_STEPS       = 200000L;   // generous travel cap
const unsigned long HOME_MAX_MS = 20000UL;   // 20s time cap

// ---------- STATE ----------
enum Dir { CW = 0, CCW = 1 };
// Counting rule: AWAY = positive. Since limit is at CCW end, AWAY is CW -> CW:+1, CCW:-1
volatile long step_count = 0;
bool homed = false;
bool last_limit = false;

// ----- helpers -----
inline void setDir(Dir d) {
  const bool level = (d == CW) ? DIR_CW_LEVEL : !DIR_CW_LEVEL;
  digitalWrite(J3.dir_pin, level);
  delayMicroseconds(DIR_SETUP_US);
}

inline void pulseStep() {
  if (PULSE_ACTIVE_HIGH) {
    digitalWrite(J3.pul_pin, HIGH);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J3.pul_pin, LOW);
  } else {
    digitalWrite(J3.pul_pin, LOW);
    delayMicroseconds(STEP_PULSE_US);
    digitalWrite(J3.pul_pin, HIGH);
  }
}

inline void oneStep(int gap_us) {
  pulseStep();
  delayMicroseconds(gap_us);
}

inline bool limitRaw() { return digitalRead(J3_LIMIT_PIN) == HIGH; }
bool limitPressed() {
  // small debounce/confirm
  bool a = limitRaw(); delayMicroseconds(300);
  return a && limitRaw();
}

// ----- homing (CCW toward CCW-end limit) -----
bool driveCCWToLimit(long maxSteps, unsigned long maxMs) {
  setDir(CCW);
  long steps = 0; unsigned long t0 = millis();
  while (!limitPressed()) {
    oneStep(STEP_GAP_US_FAST);
    if (++steps >= maxSteps) return false;
    if (millis() - t0 >= maxMs) return false;
  }
  return true;
}

void backOffCW(int steps) {
  setDir(CW);
  for (int i = 0; i < steps && limitPressed(); ++i) oneStep(STEP_GAP_US_FAST);
}

bool creepCCWToLimit() {
  setDir(CCW);
  unsigned long t0 = millis();
  long guard = 0;
  while (!limitPressed()) {
    oneStep(STEP_GAP_US_SLOW);
    if (++guard > HOME_MAX_STEPS/2) return false;
    if (millis() - t0 > HOME_MAX_MS/2) return false;
  }
  return true;
}

void home_J3() {
  Serial.println("Homing J3 (CCW toward CCW-end limit)...");
  if (limitPressed()) {
    Serial.println("On limit at boot -> backing off CW...");
    backOffCW(BACKOFF_STEPS);
    if (limitPressed()) { Serial.println("ERROR: cannot clear limit"); return; }
  }
  if (!driveCCWToLimit(HOME_MAX_STEPS, HOME_MAX_MS)) {
    Serial.println("ERROR: homing budget/time reached before switch");
    return;
  }
  Serial.println("Limit hit (coarse).");
  backOffCW(BACKOFF_STEPS);
  if (!creepCCWToLimit()) { Serial.println("ERROR: creep failed"); return; }

  step_count = 0;   // zero at CCW limit
  homed = true;
  last_limit = true;
  Serial.println("J3 homed: step_count = 0 at CCW limit");
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("J3 (CCW-end limit) — CW:+1, CCW:-1. Stops immediately at limit.");

  pinMode(J3.pul_pin, OUTPUT);
  pinMode(J3.dir_pin, OUTPUT);
  pinMode(CW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(CCW_BUTTON_PIN, INPUT_PULLUP);
  pinMode(J3_LIMIT_PIN, INPUT_PULLUP);

  // PUL idle level
  digitalWrite(J3.pul_pin, PULSE_ACTIVE_HIGH ? LOW : HIGH);

  home_J3();
}

void loop() {
  const bool cw_btn  = (digitalRead(CW_BUTTON_PIN)  == LOW);
  const bool ccw_btn = (digitalRead(CCW_BUTTON_PIN) == LOW);

  // Debounced limit
  bool limit_now = limitPressed();

  // Latch zero on rising edge (extra safety)
  if (limit_now && !last_limit) {
    step_count = 0;
    Serial.println("Limit hit -> step_count = 0");
  }
  last_limit = limit_now;

  if (!homed) return;

  if (cw_btn ^ ccw_btn) {
    const Dir want = cw_btn ? CW : CCW;

    // If currently pressed, ONLY allow moving AWAY (CW)
    if (limit_now && want != CW) {
      Serial.println("AT LIMIT: blocked. Move CW to clear.");
      return;
    }

    // ---- perform exactly ONE step ----
    setDir(want);
    oneStep(STEP_GAP_US_FAST);

    // ---- immediately check the switch again ----
    bool after = limitPressed();

    if (want == CW) {
      // CW = away from CCW-end limit
      step_count += 1;
      Serial.print("CW step  -> count: "); Serial.println(step_count);
      // If we somehow hit the switch while going away (shouldn't), just latch zero.
      if (after && !limit_now) {
        step_count = 0;
        Serial.println("Limit triggered unexpectedly while moving CW -> count=0");
      }
    } else { // want == CCW (toward the limit)
      if (after) {
        // We JUST hit the limit with this step -> latch zero, do not keep pushing
        step_count = 0;
        Serial.println("CCW step hit limit -> count=0, stopping CCW");
        return;
      } else {
        // No limit yet; decrement as normal
        step_count -= 1;
        Serial.print("CCW step -> count: "); Serial.println(step_count);
      }
    }
  }
}

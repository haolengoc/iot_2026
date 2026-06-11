// ESP32 button diagnostic scanner
//
// Open Serial Monitor at 115200 baud.
// This sketch scans several safe GPIO input pins and prints which pin changes.
// Use it to find whether the button is actually connected to GPIO13 or another pin.

constexpr unsigned long LOG_INTERVAL_MS = 500;
constexpr unsigned long DEBOUNCE_MS = 50;
constexpr unsigned long HOLD_MS = 5000;

// GPIO34/35 are input-only and have no internal pull-up/down.
// GPIO13/25/26/27/32/33 are good button candidates.
const int PINS[] = {13, 25, 26, 27, 32, 33, 34, 35};
const int PIN_COUNT = sizeof(PINS) / sizeof(PINS[0]);

struct PinState {
  int stable;
  int lastRaw;
  unsigned long lastChangeMs;
  unsigned long pressStartMs;
  bool holdLogged;
};

PinState states[PIN_COUNT];
unsigned long lastLogMs = 0;

const char* levelName(int value) {
  return value == HIGH ? "HIGH" : "LOW";
}

void setupPin(int pin) {
  // First try pull-up mode: a normal button from GPIO to GND will read HIGH idle, LOW pressed.
  // If your external wiring pulls the pin strongly, the external circuit will dominate this.
  if (pin == 34 || pin == 35) {
    pinMode(pin, INPUT);
  } else {
    pinMode(pin, INPUT_PULLUP);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("=== ESP32 BUTTON PIN SCANNER ===");
  Serial.println("Recommended wiring for this test: GPIO pin ---- button ---- GND");
  Serial.println("For GPIO13, do NOT connect 3V3 during this test.");
  Serial.println("Press the button. The real pin should print RAW/STABLE changes.");
  Serial.println();

  for (int i = 0; i < PIN_COUNT; i++) {
    setupPin(PINS[i]);
    int raw = digitalRead(PINS[i]);
    states[i] = {raw, raw, millis(), 0, false};
    Serial.print("GPIO");
    Serial.print(PINS[i]);
    Serial.print(" initial=");
    Serial.println(levelName(raw));
  }
}

void loop() {
  unsigned long now = millis();

  for (int i = 0; i < PIN_COUNT; i++) {
    int pin = PINS[i];
    int raw = digitalRead(pin);

    if (raw != states[i].lastRaw) {
      states[i].lastRaw = raw;
      states[i].lastChangeMs = now;
      Serial.print("GPIO");
      Serial.print(pin);
      Serial.print(" RAW CHANGE -> ");
      Serial.print(levelName(raw));
      Serial.print(" at ");
      Serial.print(now);
      Serial.println(" ms");
    }

    if (raw != states[i].stable && now - states[i].lastChangeMs >= DEBOUNCE_MS) {
      int previous = states[i].stable;
      states[i].stable = raw;

      Serial.print("GPIO");
      Serial.print(pin);
      Serial.print(" STABLE ");
      Serial.print(levelName(previous));
      Serial.print(" -> ");
      Serial.println(levelName(raw));

      // With INPUT_PULLUP, LOW means pressed for normal GPIO-to-GND wiring.
      if (previous == HIGH && raw == LOW) {
        states[i].pressStartMs = now;
        states[i].holdLogged = false;
        Serial.print("GPIO");
        Serial.print(pin);
        Serial.println(" EVENT: PRESSED");
      }

      if (previous == LOW && raw == HIGH) {
        unsigned long duration = states[i].pressStartMs == 0 ? 0 : now - states[i].pressStartMs;
        states[i].pressStartMs = 0;
        Serial.print("GPIO");
        Serial.print(pin);
        Serial.print(" EVENT: RELEASED after ");
        Serial.print(duration);
        Serial.println(" ms");
      }
    }

    if (states[i].stable == LOW &&
        states[i].pressStartMs != 0 &&
        !states[i].holdLogged &&
        now - states[i].pressStartMs >= HOLD_MS) {
      states[i].holdLogged = true;
      Serial.print("GPIO");
      Serial.print(pin);
      Serial.println(" EVENT: HELD 5 SECONDS");
    }
  }

  if (now - lastLogMs >= LOG_INTERVAL_MS) {
    lastLogMs = now;
    Serial.print("RAW SNAPSHOT:");
    for (int i = 0; i < PIN_COUNT; i++) {
      Serial.print(" GPIO");
      Serial.print(PINS[i]);
      Serial.print("=");
      Serial.print(levelName(digitalRead(PINS[i])));
    }
    Serial.println();
  }
}

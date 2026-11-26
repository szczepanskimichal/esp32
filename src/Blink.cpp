#include <Arduino.h>

// ===== PINOUT =====
const int SERVO_PIN  = 10;   // servo signal (PWM)
const int TRIG_PIN   = 11;   // ultrasonic: send pulse
const int ECHO_PIN   = 12;   // ultrasonic: receive echo
const int LED_PIN    = 4;    // red alert LED
const int BUZZER_PIN = 13;   // alert buzzer

// ===== SETTINGS =====
// CHANGED: two zones instead of one (same values as in radar.py)
const float WARNING_DISTANCE_CM = 150.0;  // NEW: early warning zone (yellow)
const float ALERT_DISTANCE_CM   = 100.0;   // CHANGED: 100 -> 50, danger zone (red)
const bool  SIMULATION_MODE     = false;   // true = fake obstacle, false = real sensor

// ===== SERVO =====
// Moves the servo to a given angle (0..180)
void setAngle(int angle) {
  int pulseUs = map(angle, 0, 180, 500, 2400);
  uint32_t duty = (uint32_t)pulseUs * 16383 / 20000;
  ledcWrite(SERVO_PIN, duty);
}

// ===== ULTRASONIC SENSOR =====
// Returns distance in cm, or -1 if no echo
float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // CHANGED: 30000 -> 25000 us. 400 cm there and back = ~23300 us,
  // so we stop waiting sooner when there is nothing (faster sweep)
  long duration = pulseIn(ECHO_PIN, HIGH, 25000);

  if (duration == 0) {
    return -1;
  }

  return duration * 0.0343 / 2;
}

// ===== RADAR LOGIC =====
// Move to angle, measure, decide, signal, report
void scanAt(int angle) {
  setAngle(angle);
  delay(20);

  float distance;
  if (SIMULATION_MODE) {
    // CHANGED: object 1 was "angle >= 90 && angle <= 90" = only exactly 90 deg.
    // Now 86..94 deg, so it is a bit wider and easier to see.
    if (angle >= 86 && angle <= 94) {
      distance = 120.0;          // object 1: straight ahead, 120 cm -> WARNING (yellow)
    } else if (angle >= 125 && angle <= 130) {
      distance = 175.0;          // object 2: left side, 175 cm -> CLEAR (green, seen early)
    } else if (angle >= 30 && angle <= 36) {
      distance = 35.0;           // NEW object 3: right side, 35 cm -> ALERT (red)
    } else {
      // CHANGED: 150 -> 2000. 150 cm was a "wall" at every angle!
      // 2000 is outside sensor range (400), so it means "nothing"
      distance = 2000.0;
    }
  } else {
    distance = readDistanceCm();
  }

  // CHANGED: bool alert (yes/no) -> int level with 3 states
  int level = 0;                 // 0 = clear, 1 = warning, 2 = alert
  if (distance > 0 && distance < ALERT_DISTANCE_CM) {
    level = 2;
  } else if (distance > 0 && distance < WARNING_DISTANCE_CM) {
    level = 1;
  }

  // LED only for real danger
  digitalWrite(LED_PIN, level == 2 ? HIGH : LOW);

  // CHANGED: two different tones
  if (level == 2) {
    tone(BUZZER_PIN, 1000);      // high tone = danger
  } else if (level == 1) {
    tone(BUZZER_PIN, 400);       // NEW: low tone = early warning
  } else {
    noTone(BUZZER_PIN);
  }

  // CHANGED: last number is now level (0/1/2), radar.py colors dots by it
  Serial.printf("DATA,%d,%.1f,%d\n", angle, distance, level);

  // CHANGED: prints WARNING or ALERT (%s inserts text)
  if (level > 0) {
    Serial.printf("%s: object at %d deg, %.1f cm\n",
   level == 2 ? "ALERT" : "WARNING", angle, distance);
  }
}

// ===== SETUP: runs once at power-on =====
void setup() {
  Serial.begin(115200);
  Serial.println("Radar starting...");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  ledcAttach(SERVO_PIN, 50, 14);
}

// ===== MAIN LOOP: runs forever =====
void loop() {
  for (int angle = 0; angle <= 180; angle += 2) {
    scanAt(angle);
  }

  for (int angle = 180; angle >= 0; angle -= 2) {
    scanAt(angle);
  }
}

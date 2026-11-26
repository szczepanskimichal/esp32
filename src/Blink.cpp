#include <Arduino.h>

// ===== PINOUT =====
const int SERVO_PIN  = 10;   // servo signal (PWM)
const int TRIG_PIN   = 11;   // ultrasonic: send pulse
const int ECHO_PIN   = 12;   // ultrasonic: receive echo
const int LED_PIN    = 4;    // red alert LED
const int BUZZER_PIN = 13;   // alert buzzer

// ===== SETTINGS =====
const float ALERT_DISTANCE_CM = 50.0;   // closer than this = alert
const bool  SIMULATION_MODE   = false;  // true = fake obstacle, false = real sensor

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

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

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
    // fake drone between 80 and 100 degrees, 35 cm away
    distance = (angle >= 80 && angle <= 100) ? 35.0 : 300.0;
  } else {
    distance = readDistanceCm();
  }

  bool alert = (distance > 0 && distance < ALERT_DISTANCE_CM);

  digitalWrite(LED_PIN, alert ? HIGH : LOW);

  if (alert) {
    tone(BUZZER_PIN, 1000);   // play 1000 Hz
  } else {
    noTone(BUZZER_PIN);
  }

  Serial.printf("DATA,%d,%.1f,%d\n", angle, distance, alert ? 1 : 0);

  if (alert) {
    Serial.printf("ALERT: object at %d deg, %.1f cm\n", angle, distance);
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
/*
 * A4 Handwriting Plotter — High-Speed Anti-Jitter Serial Streamer
 * Hardware: Arduino Uno + CNC Shield V3 + 2x A4988 + 2x NEMA 17 + SG90 Servo (Z+ / Pin 11)
 * Baud Rate: 115200 (Pairs with a4_handwriting_plotter.html via Web Serial)
 */

#include <Servo.h>

// --- CNC Shield V3 Pinout ---
const int EN_PIN    = 8;   // Active LOW: LOW = motors ON, HIGH = motors OFF
const int X_STEP    = 2;
const int X_DIR     = 5;
const int Y_STEP    = 3;
const int Y_DIR     = 6;
const int SERVO_PIN = 11;  // Z+ endstop pin on CNC Shield V3
const int ABORT_PIN = A0;  // Optional physical stop button to GND
const int LED_PIN   = 13;

// --- Default Calibration (Editable live from Web App) ---
float stepsPerMmX   = 80.0; // 1/16 microstepping, 20-tooth GT2
float stepsPerMmY   = 80.0;
int   penUpAngle    = 10;   // Your calibrated UP angle
int   penDownAngle  = 180;  // Your calibrated DOWN angle
int   servoDelayMs  = 260;  // Lower to ~110 ms once pen swing is shortened to ~40 deg
bool  detachWhenUp  = true; // Always detaches when DOWN to kill servo jitter
long  drawDelayUs   = 380;  // Smooth drawing speed
long  travelDelayUs = 260;  // Fast pen-up travel speed

const float SAFETY_MAX_MM = 380.0;

Servo penServo;
long curX = 0;
long curY = 0;
bool motorsEnabled = false;
bool isPenDown     = false;
bool stopped       = false;

char cmdBuf[96];
uint8_t cmdIdx = 0;

void enableMotors() {
  if (!motorsEnabled) {
    digitalWrite(EN_PIN, LOW);
    motorsEnabled = true;
    delay(35);
  }
}

void disableMotors() {
  if (motorsEnabled) {
    digitalWrite(EN_PIN, HIGH);
    motorsEnabled = false;
  }
}

void moveServoTo(int angle, bool detachAfter) {
  angle = constrain(angle, 0, 180);
  if (!penServo.attached()) penServo.attach(SERVO_PIN);
  penServo.write(angle);
  delay(servoDelayMs);
  if (detachAfter) {
    penServo.detach();
  }
}

void penUp(bool force = false) {
  if (!isPenDown && !force) return;
  moveServoTo(penUpAngle, detachWhenUp);
  isPenDown = false;
}

void penDown() {
  if (isPenDown) return;
  delay(25);                       // Let carriage finish settling
  moveServoTo(penDownAngle, true); // Always detach while down -> zero Timer1 jitter
  delay(20);                       // Short settle to avoid ink blobs
  isPenDown = true;
}

void triggerStop() {
  stopped = true;
  moveServoTo(penUpAngle, detachWhenUp);
  isPenDown = false;
  disableMotors();
  while (Serial.available() > 0) Serial.read();
  cmdIdx = 0;
  Serial.println(F("STOPPED"));
}

inline bool checkEmergencyStop() {
  if (stopped) return true;
  if (digitalRead(ABORT_PIN) == LOW) {
    triggerStop();
    return true;
  }
  if (Serial.available() > 0 && Serial.peek() == '!') {
    Serial.read();
    triggerStop();
    return true;
  }
  return false;
}

bool moveToMM(float xMm, float yMm, int mode) {
  xMm = constrain(xMm, -SAFETY_MAX_MM, SAFETY_MAX_MM);
  yMm = constrain(yMm, -SAFETY_MAX_MM, SAFETY_MAX_MM);

  long targetX = lround(xMm * stepsPerMmX);
  long targetY = lround(yMm * stepsPerMmY);

  long dx = labs(targetX - curX);
  long dy = labs(targetY - curY);
  long totalSteps = (dx > dy) ? dx : dy;
  if (totalSteps == 0) return true;

  enableMotors();

  int sx = (targetX >= curX) ? 1 : -1;
  int sy = (targetY >= curY) ? 1 : -1;

  digitalWrite(X_DIR, (sx > 0) ? HIGH : LOW);
  digitalWrite(Y_DIR, (sy > 0) ? HIGH : LOW);
  delayMicroseconds(10);

  long err = dx - dy;

  // mode 0 = fast travel (ramped), mode 1 = straight draw (gentle ramp), mode 2 = continuous curve
  long baseDelay  = (mode == 0) ? travelDelayUs : drawDelayUs;
  long startDelay = baseDelay + ((mode == 0) ? 550L : 320L);
  long rampSteps  = 0;
  if (mode == 0)      rampSteps = min(220L, totalSteps / 3);
  else if (mode == 1) rampSteps = min(90L, totalSteps / 3);

  for (long i = 0; i < totalSteps; i++) {
    if ((i & 15) == 0 && checkEmergencyStop()) return false;

    long e2 = 2L * err;
    bool stepX = false;
    bool stepY = false;

    if (e2 > -dy) { err -= dy; curX += sx; stepX = true; }
    if (e2 < dx)  { err += dx; curY += sy; stepY = true; }

    if (stepX) digitalWrite(X_STEP, HIGH);
    if (stepY) digitalWrite(Y_STEP, HIGH);
    delayMicroseconds(8);
    if (stepX) digitalWrite(X_STEP, LOW);
    if (stepY) digitalWrite(Y_STEP, LOW);

    long d = baseDelay;
    if (rampSteps > 0) {
      long distEdge = (i < (totalSteps - 1 - i)) ? i : (totalSteps - 1 - i);
      if (distEdge < rampSteps) {
        d = baseDelay + ((startDelay - baseDelay) * (rampSteps - distEdge)) / rampSteps;
      }
    }
    if (d > 10) delayMicroseconds(d);
  }
  return true;
}

void handleLine(char* line) {
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0') return;

  char cmd = line[0];
  if (cmd >= 'a' && cmd <= 'z') cmd -= 32;

  if (cmd == '!') {
    triggerStop();
    return;
  }

  stopped = false;

  switch (cmd) {
    case '?':
      Serial.println(F("READY"));
      break;

    case 'U':
      penUp(true);
      Serial.println(F("OK"));
      break;

    case 'D':
      penDown();
      Serial.println(F("OK"));
      break;

    case 'Z':
      curX = 0;
      curY = 0;
      Serial.println(F("OK"));
      break;

    case 'E': {
      int en = atoi(line + 1);
      if (en == 0) disableMotors();
      else enableMotors();
      Serial.println(F("OK"));
      break;
    }

    case 'M': {
      char* p = line + 1;
      float x = strtod(p, &p);
      float y = strtod(p, &p);
      int mode = (int)strtol(p, &p, 10);
      if (moveToMM(x, y, mode)) {
        Serial.println(F("OK"));
      }
      break;
    }

    case 'P': {
      char* p = line + 1;
      int u  = (int)strtol(p, &p, 10);
      int d  = (int)strtol(p, &p, 10);
      int ms = (int)strtol(p, &p, 10);
      int du = (int)strtol(p, &p, 10);
      penUpAngle   = constrain(u, 0, 180);
      penDownAngle = constrain(d, 0, 180);
      servoDelayMs = constrain(ms, 40, 800);
      detachWhenUp = (du != 0);
      Serial.println(F("OK"));
      break;
    }

    case 'V': {
      char* p = line + 1;
      long dd = strtol(p, &p, 10);
      long td = strtol(p, &p, 10);
      drawDelayUs   = constrain(dd, 120L, 4000L);
      travelDelayUs = constrain(td, 100L, 4000L);
      Serial.println(F("OK"));
      break;
    }

    case 'K': {
      char* p = line + 1;
      float sx = strtod(p, &p);
      float sy = strtod(p, &p);
      if (sx > 1.0 && sx < 500.0) stepsPerMmX = sx;
      if (sy > 1.0 && sy < 500.0) stepsPerMmY = sy;
      Serial.println(F("OK"));
      break;
    }

    case 'T': {
      int ang = atoi(line + 1);
      moveServoTo(ang, true);
      Serial.println(F("OK"));
      break;
    }

    default:
      Serial.println(F("ERR"));
      break;
  }
}

void setup() {
  pinMode(EN_PIN, OUTPUT);
  pinMode(X_STEP, OUTPUT);
  pinMode(X_DIR, OUTPUT);
  pinMode(Y_STEP, OUTPUT);
  pinMode(Y_DIR, OUTPUT);
  pinMode(ABORT_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(EN_PIN, HIGH);
  motorsEnabled = false;

  Serial.begin(115200);
  penUp(true);

  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_PIN, HIGH); delay(100);
    digitalWrite(LED_PIN, LOW);  delay(100);
  }
  Serial.println(F("READY"));
}

void loop() {
  if (digitalRead(ABORT_PIN) == LOW && !stopped) {
    triggerStop();
    delay(250);
  }

  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '!') {
      triggerStop();
      return;
    }
    if (c == '\r') continue;
    if (c == '\n') {
      cmdBuf[cmdIdx] = '\0';
      cmdIdx = 0;
      handleLine(cmdBuf);
      return;
    }
    if (cmdIdx < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdIdx++] = c;
    }
  }
}
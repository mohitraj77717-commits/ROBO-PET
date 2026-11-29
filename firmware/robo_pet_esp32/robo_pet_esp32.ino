#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>

// ---------- pins ----------
#define BUZZER_PIN     33
#define SERVO_YAW_PIN  18
#define SERVO_TILT_PIN 19
const int LED_PINS[4] = {13, 14, 25, 26};

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Servo yawServo, tiltServo;

// =====================================================
// EMOTIONS
// =====================================================
enum Emotion {
  E_NEUTRAL, E_HAPPY, E_SAD, E_ANGRY,
  E_SLEEPY, E_SURPRISED, E_CONFUSED
};

const char* EMOTION_NAMES[7] = {
  "neutral", "happy", "sad", "angry",
  "sleepy", "surprised", "confused"
};

Emotion currentEmotion = E_NEUTRAL;

uint8_t stepNo = 0;
unsigned long lastStepMs = 0;

const unsigned long STEP_MS = 130;

const int LEFT_X = 36;
const int RIGHT_X = 92;
const int EYE_Y = 32;

// LED combinations: R1, R2, B1, B2
const bool LED_COMBO[7][4] = {
  {0, 0, 1, 0},  // neutral
  {0, 0, 1, 1},  // happy
  {0, 0, 0, 1},  // sad
  {1, 1, 0, 0},  // angry
  {1, 0, 0, 0},  // sleepy
  {1, 1, 1, 1},  // surprised
  {0, 1, 1, 0}   // confused
};

// =====================================================
// BUZZER
// Buzzer is used for movement actions and timer alerts.
// =====================================================
bool buzzing = false;
unsigned long buzzOffAt = 0;

void startTone(uint16_t freq, uint16_t ms) {
  if (freq == 0 || ms == 0) return;

  tone(BUZZER_PIN, freq);
  buzzing = true;
  buzzOffAt = millis() + ms;
}

void updateBuzzer() {
  if (buzzing && millis() >= buzzOffAt) {
    noTone(BUZZER_PIN);
    buzzing = false;
  }
}

// =====================================================
// SCREEN MODES
// OLED shows only face, time, date, temperature, timer.
// =====================================================
enum ScreenMode {
  SCREEN_FACE,
  SCREEN_TIME,
  SCREEN_DATE,
  SCREEN_TEMP,
  SCREEN_TIMER
};

ScreenMode screenMode = SCREEN_FACE;

unsigned long screenUntil = 0;
unsigned long lastScreenDraw = 0;

const unsigned long DISPLAY_MS = 5000;
const unsigned long TIMER_STALE_MS = 2500;

char screenValue[40] = "";
char screenDesc[40] = "";
char timerLabel[32] = "";

int timerRemaining = 0;
int timerTotal = 0;

// =====================================================
// SERVO SETTINGS
// =====================================================
#define PAN_MIN     15
#define PAN_MAX     165
#define PAN_CENTER  90

#define TILT_MIN    45
#define TILT_MAX    135
#define TILT_CENTER 90

const unsigned long SERVO_STEP_MS = 2;

int currentPan = PAN_CENTER;
int currentTilt = TILT_CENTER;

int targetPan = PAN_CENTER;
int targetTilt = TILT_CENTER;

unsigned long lastServoStepMs = 0;

enum Action {
  A_NONE,
  A_DANCE,
  A_NOD,
  A_SHAKE,
  A_LOOK
};

Action currentAction = A_NONE;

unsigned long actionStartMs = 0;

const int NOD_PAN_SWAY = 8;
const int SHAKE_TILT_SWAY = 8;

// Forward declaration
void handleAlert();

// =====================================================
// FACE DRAWING FUNCTIONS
// =====================================================
void drawNeutral(uint8_t s) {
  display.clearDisplay();

  if (s % 20 < 2) {
    display.fillRoundRect(
      LEFT_X - 10, EYE_Y - 2, 20, 4, 2, SSD1306_WHITE
    );

    display.fillRoundRect(
      RIGHT_X - 10, EYE_Y - 2, 20, 4, 2, SSD1306_WHITE
    );
  } else {
    display.fillRoundRect(
      LEFT_X - 10, EYE_Y - 12, 20, 24, 8, SSD1306_WHITE
    );

    display.fillRoundRect(
      RIGHT_X - 10, EYE_Y - 12, 20, 24, 8, SSD1306_WHITE
    );
  }

  display.display();
}

void drawHappy(uint8_t s) {
  const int8_t bob[6] = {0, -2, -4, -2, 0, 2};

  int y = EYE_Y + 4 + bob[s % 6];

  display.clearDisplay();

  display.drawCircle(LEFT_X, y, 16, SSD1306_WHITE);
  display.drawCircle(LEFT_X, y, 15, SSD1306_WHITE);
  display.fillRect(LEFT_X - 18, y, 36, 20, SSD1306_BLACK);

  display.drawCircle(RIGHT_X, y, 16, SSD1306_WHITE);
  display.drawCircle(RIGHT_X, y, 15, SSD1306_WHITE);
  display.fillRect(RIGHT_X - 18, y, 36, 20, SSD1306_BLACK);

  display.fillCircle(LEFT_X - 18, y + 10, 3, SSD1306_WHITE);
  display.fillCircle(RIGHT_X + 18, y + 10, 3, SSD1306_WHITE);

  display.display();
}

void drawSad(uint8_t s) {
  display.clearDisplay();

  display.fillCircle(LEFT_X, EYE_Y, 12, SSD1306_WHITE);
  display.fillCircle(RIGHT_X, EYE_Y, 12, SSD1306_WHITE);

  display.fillTriangle(
    LEFT_X - 14, EYE_Y - 4,
    LEFT_X + 14, EYE_Y - 16,
    LEFT_X - 14, EYE_Y - 16,
    SSD1306_BLACK
  );

  display.fillTriangle(
    RIGHT_X + 14, EYE_Y - 4,
    RIGHT_X - 14, EYE_Y - 16,
    RIGHT_X + 14, EYE_Y - 16,
    SSD1306_BLACK
  );

  display.fillCircle(
    LEFT_X - 6,
    EYE_Y + 16 + (s % 6) * 2,
    2,
    SSD1306_WHITE
  );

  display.display();
}

void drawAngry(uint8_t s) {
  int dx = (s % 2) ? 1 : -1;

  int lx = LEFT_X + dx;
  int rx = RIGHT_X + dx;

  display.clearDisplay();

  display.fillCircle(lx, EYE_Y, 13, SSD1306_WHITE);
  display.fillCircle(rx, EYE_Y, 13, SSD1306_WHITE);

  display.fillTriangle(
    lx - 15, EYE_Y - 16,
    lx + 15, EYE_Y - 4,
    lx + 15, EYE_Y - 16,
    SSD1306_BLACK
  );

  display.fillTriangle(
    rx + 15, EYE_Y - 16,
    rx - 15, EYE_Y - 4,
    rx - 15, EYE_Y - 16,
    SSD1306_BLACK
  );

  display.display();
}

void drawSleepy(uint8_t s) {
  display.clearDisplay();

  display.fillRect(
    LEFT_X - 12, EYE_Y, 24, 3, SSD1306_WHITE
  );

  display.fillRect(
    RIGHT_X - 12, EYE_Y, 24, 3, SSD1306_WHITE
  );

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(100, 24 - (s % 8) * 2);
  display.print("z");

  display.display();
}

void drawSurprised(uint8_t s) {
  display.clearDisplay();

  display.drawCircle(LEFT_X, 26, 15, SSD1306_WHITE);
  display.drawCircle(LEFT_X, 26, 14, SSD1306_WHITE);
  display.fillCircle(LEFT_X, 26, 4, SSD1306_WHITE);

  display.drawCircle(RIGHT_X, 26, 15, SSD1306_WHITE);
  display.drawCircle(RIGHT_X, 26, 14, SSD1306_WHITE);
  display.fillCircle(RIGHT_X, 26, 4, SSD1306_WHITE);

  display.drawCircle(
    64, 52, 4 + ((s / 3) % 2) * 2, SSD1306_WHITE
  );

  display.display();
}

void drawConfused(uint8_t s) {
  const int8_t look[8] = {-4, -2, 0, 2, 4, 2, 0, -2};

  int lk = look[s % 8];

  display.clearDisplay();

  display.drawCircle(LEFT_X, EYE_Y, 16, SSD1306_WHITE);
  display.fillCircle(LEFT_X + lk, EYE_Y, 6, SSD1306_WHITE);

  display.drawCircle(RIGHT_X, EYE_Y + 4, 10, SSD1306_WHITE);

  display.fillCircle(
    RIGHT_X + lk / 2, EYE_Y + 4, 4, SSD1306_WHITE
  );

  display.drawLine(
    RIGHT_X - 12, EYE_Y - 14,
    RIGHT_X + 10, EYE_Y - 8,
    SSD1306_WHITE
  );

  if ((s / 2) % 2 == 0) {
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(59, 2);
    display.print("?");
  }

  display.display();
}

// =====================================================
// FACE UPDATE
// =====================================================
void updateFace() {
  if (millis() - lastStepMs < STEP_MS) return;

  lastStepMs = millis();

  if (currentEmotion == E_NEUTRAL)
    drawNeutral(stepNo);

  else if (currentEmotion == E_HAPPY)
    drawHappy(stepNo);

  else if (currentEmotion == E_SAD)
    drawSad(stepNo);

  else if (currentEmotion == E_ANGRY)
    drawAngry(stepNo);

  else if (currentEmotion == E_SLEEPY)
    drawSleepy(stepNo);

  else if (currentEmotion == E_SURPRISED)
    drawSurprised(stepNo);

  else if (currentEmotion == E_CONFUSED)
    drawConfused(stepNo);

  stepNo++;
}

void setLeds(Emotion e) {
  for (int i = 0; i < 4; i++) {
    digitalWrite(
      LED_PINS[i],
      LED_COMBO[e][i] ? HIGH : LOW
    );
  }
}

void showFace() {
  screenMode = SCREEN_FACE;
  stepNo = 0;
  lastStepMs = 0;
}

// Emotion changes affect only the face and LEDs.
// They do not activate the buzzer.
void setEmotion(Emotion e) {
  currentEmotion = e;

  showFace();
  setLeds(e);

  Serial.print("emotion: ");
  Serial.println(EMOTION_NAMES[e]);
}

// =====================================================
// SERVO MOVEMENT
// =====================================================
void setServoAngles(int pan, int tilt) {
  targetPan = constrain(pan, PAN_MIN, PAN_MAX);
  targetTilt = constrain(tilt, TILT_MIN, TILT_MAX);
}

void updateServoEasing() {
  unsigned long dt = millis() - lastServoStepMs;

  int steps = dt / SERVO_STEP_MS;

  if (steps <= 0) return;

  lastServoStepMs += (unsigned long)steps * SERVO_STEP_MS;

  if (currentPan != targetPan) {
    int diff = targetPan - currentPan;
    int move = min(steps, abs(diff));

    currentPan += (diff > 0) ? move : -move;
    yawServo.write(currentPan);
  }

  if (currentTilt != targetTilt) {
    int diff = targetTilt - currentTilt;
    int move = min(steps, abs(diff));

    currentTilt += (diff > 0) ? move : -move;
    tiltServo.write(currentTilt);
  }
}

void finishAction() {
  currentAction = A_NONE;
  setServoAngles(PAN_CENTER, TILT_CENTER);
}

void stopServos() {
  currentAction = A_NONE;
  setServoAngles(PAN_CENTER, TILT_CENTER);
}

// Movement actions activate the buzzer.
void startAction(uint8_t a) {
  currentAction =(Action)a;
  actionStartMs = millis();

  if (a == A_DANCE)
    startTone(1800, 250);

  else if (a == A_NOD)
    startTone(1200, 150);

  else if (a == A_SHAKE)
    startTone(900, 180);

  else if (a == A_LOOK)
    startTone(1500, 150);
}

void updateAction() {
  if (currentAction == A_NONE) return;

  unsigned long t = millis() - actionStartMs;

  if (currentAction == A_DANCE) {
    if (t > 3200) {
      finishAction();
      return;
    }

    float ph = (t % 700) / 700.0 * 2.0 * PI;

    setServoAngles(
      PAN_CENTER + sin(ph) * 32,
      TILT_CENTER + cos(ph) * 18
    );
  }

  else if (currentAction == A_NOD) {
    if (t > 1600) {
      finishAction();
      return;
    }

    float ph = (t % 500) / 500.0 * 2.0 * PI;
    float sway = (t % 1000) / 1000.0 * 2.0 * PI;

    setServoAngles(
      PAN_CENTER + sin(sway) * NOD_PAN_SWAY,
      TILT_CENTER + sin(ph) * 22
    );
  }

  else if (currentAction == A_SHAKE) {
    if (t > 1600) {
      finishAction();
      return;
    }

    float ph = (t % 450) / 450.0 * 2.0 * PI;
    float sway = (t % 900) / 900.0 * 2.0 * PI;

    setServoAngles(
      PAN_CENTER + sin(ph) * 28,
      TILT_CENTER + sin(sway) * SHAKE_TILT_SWAY
    );
  }

  else if (currentAction == A_LOOK) {
    if (t < 800)
      setServoAngles(PAN_CENTER + 35, TILT_CENTER - 10);

    else if (t < 1600)
      setServoAngles(PAN_CENTER - 35, TILT_CENTER + 10);

    else if (t < 2200)
      setServoAngles(PAN_CENTER, TILT_CENTER);

    else
      finishAction();
  }
}

void updateServos() {
  updateServoEasing();
  updateAction();
}

void handleAction(const char* action) {
  if (strcmp(action, "dance") == 0)
    startAction(A_DANCE);

  else if (strcmp(action, "nod") == 0)
    startAction(A_NOD);

  else if (strcmp(action, "shake") == 0)
    startAction(A_SHAKE);

  else if (strcmp(action, "look") == 0)
    startAction(A_LOOK);

  else if (strcmp(action, "stop") == 0)
    stopServos();
}

// =====================================================
// DISPLAY
// =====================================================
void cleanText(const char* in, char* out, size_t n) {
  size_t j = 0;

  for (size_t i = 0; in[i] && j < n - 1; i++) {
    unsigned char c = (unsigned char)in[i];

    out[j++] = (c >= 32 && c <= 126) ? (char)c : '?';
  }

  out[j] = '\0';
}

void drawCentered(const char* text, int y, uint8_t size) {
  display.setTextSize(size);
  display.setTextColor(SSD1306_WHITE);

  int w = strlen(text) * 6 * size;

  display.setCursor((128 - w) / 2, y);
  display.print(text);
}

void drawFit(const char* text, int y, uint8_t maxSize) {
  char buf[22];

  strncpy(buf, text, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  uint8_t size = maxSize;

  while (size > 1 && strlen(buf) * 6 * size > 124) {
    size--;
  }

  drawCentered(buf, y, size);
}

void drawTimeScreen() {
  drawCentered("TIME", 2, 1);
  drawFit(screenValue[0] ? screenValue : "--", 24, 3);
}

void drawDateScreen() {
  char buf[40];

  strncpy(buf, screenValue, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  char* p1 = strstr(buf, ", ");

  if (!p1) {
    drawCentered("DATE", 2, 1);
    drawFit(screenValue[0] ? screenValue : "--", 24, 2);
    return;
  }

  *p1 = '\0';

  char* rest = p1 + 2;
  char* p2 = strstr(rest, ", ");

  if (!p2) {
    drawCentered(buf, 4, 2);
    drawFit(rest, 30, 2);
    return;
  }

  *p2 = '\0';

  drawCentered(buf, 2, 1);
  drawCentered(rest, 16, 3);
  drawCentered(p2 + 2, 46, 2);
}

// Temperature display, not a general weather screen.
void drawTempScreen() {
  drawCentered("TEMPERATURE", 2, 1);

  drawFit(
    screenValue[0] ? screenValue : "N/A",
    18,
    3
  );

  if (screenDesc[0]) {
    drawFit(screenDesc, 54, 1);
  }
}

void drawTimerScreen() {
  if (timerRemaining <= 0) {
    drawCentered("TIMER", 8, 2);
    drawCentered("No active timer", 40, 1);
    return;
  }

  drawFit(
    timerLabel[0] ? timerLabel : "TIMER",
    0,
    1
  );

  char mmss[12];

  snprintf(
    mmss,
    sizeof(mmss),
    "%02d:%02d",
    timerRemaining / 60,
    timerRemaining % 60
  );

  drawFit(mmss, 14, 4);

  const int barX = 4;
  const int barY = 52;
  const int barW = 120;
  const int barH = 9;

  display.drawRect(barX, barY, barW, barH, SSD1306_WHITE);

  int total = timerTotal > 0 ? timerTotal : timerRemaining;

  // total is guaranteed positive while timerRemaining is positive.
  int done = total - timerRemaining;

  if (done < 0) done = 0;

  int fillW = (long)(barW - 4) * done / total;

  if (fillW > barW - 4) {
    fillW = barW - 4;
  }

  display.fillRect(
    barX + 2,
    barY + 2,
    fillW,
    barH - 4,
    SSD1306_WHITE
  );
}

void drawScreen() {
  display.clearDisplay();

  if (screenMode == SCREEN_TIME)
    drawTimeScreen();

  else if (screenMode == SCREEN_DATE)
    drawDateScreen();

  else if (screenMode == SCREEN_TEMP)
    drawTempScreen();

  else if (screenMode == SCREEN_TIMER)
    drawTimerScreen();

  display.display();
}

void updateScreen() {
  if (
    screenMode != SCREEN_FACE &&
    millis() >= screenUntil
  ) {
    showFace();
  }

  if (screenMode == SCREEN_FACE) {
    updateFace();
  }

  else if (millis() - lastScreenDraw >= 200) {
    lastScreenDraw = millis();
    drawScreen();
  }
}

// =====================================================
// DISPLAY COMMAND HANDLER
// =====================================================
void handleDisplay(JsonDocument& doc) {
  const char* d = doc["display"] | "";

  if (strcmp(d, "show_time") == 0) {
    cleanText(
      doc["value"] | "",
      screenValue,
      sizeof(screenValue)
    );

    screenMode = SCREEN_TIME;
    screenUntil = millis() + DISPLAY_MS;
  }

  else if (strcmp(d, "show_date") == 0) {
    cleanText(
      doc["value"] | "",
      screenValue,
      sizeof(screenValue)
    );

    screenMode = SCREEN_DATE;
    screenUntil = millis() + DISPLAY_MS;
  }

  else if (strcmp(d, "show_temperature") == 0) {
    cleanText(
      doc["value"] | "",
      screenValue,
      sizeof(screenValue)
    );

    cleanText(
      doc["desc"] | "",
      screenDesc,
      sizeof(screenDesc)
    );

    screenMode = SCREEN_TEMP;
    screenUntil = millis() + DISPLAY_MS;
  }

  else if (strcmp(d, "show_timer") == 0) {
    timerRemaining = doc["remaining"] | 0;
    timerTotal = doc["total"] | 0;

    cleanText(
      doc["label"] | "",
      timerLabel,
      sizeof(timerLabel)
    );

    screenMode = SCREEN_TIMER;

    if (timerRemaining > 0) {
      screenUntil = millis() + TIMER_STALE_MS;
    } else {
      screenUntil = millis() + DISPLAY_MS;
    }
  }

  else {
    return;
  }

  lastScreenDraw = 0;
}

// =====================================================
// TIMER MESSAGE HANDLER
//
// Expected messages:
// {"type":"timer","action":"update","remaining":30,"total":60}
// {"type":"timer","action":"cancel"}
// =====================================================
void handleTimerMsg(JsonDocument& doc) {
  const char* a = doc["action"] | "";

  if (strcmp(a, "update") == 0) {
    int remaining = doc["remaining"] | 0;

    if (remaining <= 0) {
      return;
    }

    timerRemaining = remaining;

    int newTotal = doc["total"] | 0;

    if (newTotal > 0) {
      timerTotal = newTotal;
    }

    if (!doc["label"].isNull()) {
      cleanText(
        doc["label"] | "",
        timerLabel,
        sizeof(timerLabel)
      );
    }

    // A timer update refreshes the display's stale timeout.
    // It can also activate the timer screen if the backend
    // sends an update before the initial display command.
    if (
      screenMode == SCREEN_TIMER ||
      screenMode == SCREEN_FACE
    ) {
      screenMode = SCREEN_TIMER;
      screenUntil = millis() + TIMER_STALE_MS;
      lastScreenDraw = 0;
    }

    Serial.print("timer updated: ");
    Serial.println(timerRemaining);
  }

  else if (strcmp(a, "cancel") == 0) {
    timerRemaining = 0;
    timerTotal = 0;
    timerLabel[0] = '\0';

    if (screenMode == SCREEN_TIMER) {
      showFace();
    }

    Serial.println("timer cancelled");
  }
}

// =====================================================
// TIMER COMPLETION ALERT
// =====================================================
void handleAlert() {
  timerRemaining = 0;
  timerTotal = 0;
  timerLabel[0] = '\0';

  setEmotion(E_SURPRISED);

  // Timer completion is an alert, so the buzzer is allowed here.
  startTone(2500, 1500);

  Serial.println("alert: timer expired");
}

// =====================================================
// COMMAND ROUTING
// =====================================================
void handleCmd(JsonDocument& doc) {
  // Emotion
  const char* emotion = doc["emotion"] | "";

  if (strcmp(emotion, "neutral") == 0)
    setEmotion(E_NEUTRAL);

  else if (strcmp(emotion, "happy") == 0)
    setEmotion(E_HAPPY);

  else if (strcmp(emotion, "sad") == 0)
    setEmotion(E_SAD);

  else if (strcmp(emotion, "angry") == 0)
    setEmotion(E_ANGRY);

  else if (strcmp(emotion, "sleepy") == 0)
    setEmotion(E_SLEEPY);

  else if (strcmp(emotion, "surprised") == 0)
    setEmotion(E_SURPRISED);

  else if (strcmp(emotion, "confused") == 0)
    setEmotion(E_CONFUSED);

  // Movement must use "movement", not "action".
  if (!doc["movement"].isNull()) {
    handleAction(doc["movement"] | "");
  }

  // Display
  if (!doc["display"].isNull()) {
    handleDisplay(doc);
  }
}

void handleLine(const String& line) {
  JsonDocument doc;

  if (deserializeJson(doc, line)) {
    Serial.println("Invalid JSON received");
    return;
  }

  const char* type = doc["type"] | "";

  if (strcmp(type, "cmd") == 0) {
    handleCmd(doc);
  }

  else if (strcmp(type, "alert") == 0) {
    handleAlert();
  }

  else if (strcmp(type, "timer") == 0) {
    handleTimerMsg(doc);
  }
}

// =====================================================
// SERIAL COMMUNICATION
// =====================================================
String lineBuf = "";

void readSerial() {
  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n') {
      handleLine(lineBuf);
      lineBuf = "";
    }

    else if (c != '\r') {
      if (lineBuf.length() < 400) {
        lineBuf += c;
      } else {
        lineBuf = "";
        Serial.println("Serial message too long");
      }
    }
  }
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);

  for (int i = 0; i < 4; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW);
  }

  pinMode(BUZZER_PIN, OUTPUT);

  yawServo.setPeriodHertz(50);
  tiltServo.setPeriodHertz(50);

  yawServo.attach(SERVO_YAW_PIN, 500, 2400);
  tiltServo.attach(SERVO_TILT_PIN, 500, 2400);

  yawServo.write(PAN_CENTER);
  tiltServo.write(TILT_CENTER);

  lastServoStepMs = millis();

  Wire.begin(21, 22);
  Wire.setClock(400000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found");

    for (;;) {
      delay(100);
    }
  }

  setEmotion(E_NEUTRAL);

  Serial.println("ready");
}

// =====================================================
// MAIN LOOP
// =====================================================
void loop() {
  readSerial();

  updateScreen();
  updateBuzzer();
  updateServos();
}

// Robot Eyes Smartwatch - ESP32-C3 + 0.96" SSD1306 OLED + touch module + analog mic
// Libraries (Library Manager): Adafruit SSD1306, Adafruit GFX
#include <WiFi.h>
#include <time.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- SETTINGS ----------
const char* WIFI_SSID = "YOUR_WIFI";
const char* WIFI_PASS = "YOUR_PASSWORD";
const long  GMT_OFFSET_SEC = 0;     // e.g. India = 19800, US East = -18000
const int   DST_OFFSET_SEC = 0;     // 3600 if daylight saving is active
const int   SOUND_THRESHOLD = 800;  // lower = more sensitive to sound

#define SDA_PIN   8   // change if your board uses other I2C pins
#define SCL_PIN   9
#define TOUCH_PIN 4   // touch module OUT pin (GPIO2 is a boot pin, so avoid it)
#define MIC_PIN   3   // mic module analog OUT pin

Adafruit_SSD1306 display(128, 64, &Wire, -1);

enum Screen { SCREEN_EYES, SCREEN_CLOCK };
Screen mode = SCREEN_EYES;

// eye state
float lookX = 0, lookY = 0, targetX = 0, targetY = 0;
unsigned long nextLook = 0, nextBlink = 2000, blinkStart = 0;
bool blinking = false;
unsigned long surprisedUntil = 0, happyUntil = 0;
bool lastTouch = false;

const int EYE_W = 34, EYE_H = 34, EYE_CY = 24;

int readSoundLevel() {
  int mn = 4095, mx = 0;
  for (int i = 0; i < 60; i++) {
    int v = analogRead(MIC_PIN);
    if (v < mn) mn = v;
    if (v > mx) mx = v;
  }
  return mx - mn;
}

void drawEyes(float ox, float oy, int h, int w, bool happy) {
  int cxs[2] = {34, 94};
  for (int i = 0; i < 2; i++) {
    int x = cxs[i] - w / 2 + (int)ox;
    int y = EYE_CY - h / 2 + (int)oy;
    display.fillRoundRect(x, y, w, h, 9, WHITE);
    if (happy) display.fillRect(x - 1, EYE_CY + (int)oy + 2, w + 2, h / 2 + 2, BLACK);
  }
}

void drawTimeLine() {
  struct tm t;
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 56);
  if (getLocalTime(&t, 0)) {
    char buf[32];
    strftime(buf, sizeof(buf), "%H:%M  %a %d %b", &t);
    display.print(buf);
  } else {
    display.print("--:--  syncing...");
  }
}

void drawClock() {
  struct tm t;
  display.clearDisplay();
  display.setTextColor(WHITE);
  if (getLocalTime(&t, 0)) {
    char tm1[8], dt[24];
    strftime(tm1, sizeof(tm1), "%H:%M", &t);
    strftime(dt, sizeof(dt), "%A, %d %b", &t);
    display.setTextSize(4);
    display.setCursor(4, 8);
    display.print(tm1);
    display.setTextSize(1);
    display.setCursor(4, 50);
    display.print(dt);
  } else {
    display.setTextSize(1);
    display.setCursor(4, 28);
    display.print("Syncing time...");
  }
  display.display();
}

void updateEyes() {
  unsigned long now = millis();

  // pick a new look direction
  if (now > nextLook) {
    targetX = random(-3, 4) * 4;
    targetY = random(-1, 2) * 4;
    nextLook = now + random(1500, 4000);
  }
  lookX += (targetX - lookX) * 0.3;
  lookY += (targetY - lookY) * 0.3;

  // blink
  int h = EYE_H;
  if (!blinking && now > nextBlink) {
    blinking = true;
    blinkStart = now;
  }
  if (blinking) {
    float p = (now - blinkStart) / 160.0;
    if (p >= 1.0) {
      blinking = false;
      nextBlink = now + random(2000, 5000);
    } else {
      h = EYE_H - (int)((EYE_H - 4) * sin(p * PI));
    }
  }

  bool surprised = now < surprisedUntil;
  bool happy = now < happyUntil;
  int w = EYE_W, hh = h;
  if (surprised) { w = EYE_W + 8; hh = EYE_H + 8; }

  display.clearDisplay();
  drawEyes(surprised ? 0 : lookX, surprised ? 0 : lookY, hh, w, happy && !surprised);
  drawTimeLine();
  display.display();
}

void setup() {
  Wire.begin(SDA_PIN, SCL_PIN);
  pinMode(TOUCH_PIN, INPUT);
  analogReadResolution(12);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.print("Connecting WiFi...");
  display.display();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) delay(300);
  configTime(GMT_OFFSET_SEC, DST_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
  randomSeed(analogRead(MIC_PIN));
}

void loop() {
  // touch: tap to switch Eyes <-> Clock (eyes get happy when you wake them)
  bool touch = digitalRead(TOUCH_PIN) == HIGH;
  if (touch && !lastTouch) {
    mode = (mode == SCREEN_EYES) ? SCREEN_CLOCK : SCREEN_EYES;
    if (mode == SCREEN_EYES) happyUntil = millis() + 1500;
  }
  lastTouch = touch;

  // sound: loud noise makes eyes surprised
  if (mode == SCREEN_EYES && readSoundLevel() > SOUND_THRESHOLD) {
    surprisedUntil = millis() + 1200;
  }

  if (mode == SCREEN_EYES) updateEyes();
  else drawClock();

  delay(30);
}

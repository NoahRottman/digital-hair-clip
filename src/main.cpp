// Digital hair clip firmware. Controls and setup are in README.md.
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <sys/time.h>

#include "boards.h"
#include "scene.h"

static constexpr uint32_t WIFI_IDLE_OFF_MS = 10 * 60 * 1000;
static constexpr uint32_t FRAME_MS = 40;
static constexpr uint32_t HOLD_MS = 1500;
static constexpr uint32_t LONG_HOLD_MS = 4000;  // sleep, on boards with a single button
static constexpr int LOW_BATTERY_MV = 3300;
static constexpr int MAX_DRAW_FRAMES = 8;

static const char *const DRAWING_FILE = "/drawing.bin";
static const char *const PHOTO_FILE = "/photo.bin";
static const char *const TEMP_FILE = "/upload.tmp";

extern const char INDEX_HTML[] asm("_binary_src_index_html_start");
extern const char INDEX_HTML_END[] asm("_binary_src_index_html_end");

static LGFX lcd;
static WebServer server(80);
static Preferences prefs;

// ---------- settings ----------

static struct {
  uint8_t screen = SCR_HANGRY;
  Colors colors = {0x1B1035, 0xFF7AB6, 0x7DE2D1};
  uint8_t bright = 60;   // percent
  uint16_t speed = 100;  // percent
  bool flip = false;
  bool h24 = false;
  char text[MAX_TEXT + 1] = "HI <3";
} cfg;

static uint32_t unsavedSince = 0;  // 0 = nothing to save

static void markUnsaved() { unsavedSince = millis() | 1; }

static void loadSettings() {
  cfg.screen = prefs.getUChar("screen", cfg.screen);
  cfg.colors.bg = prefs.getUInt("bg", cfg.colors.bg);
  cfg.colors.fg = prefs.getUInt("fg", cfg.colors.fg);
  cfg.colors.accent = prefs.getUInt("accent", cfg.colors.accent);
  cfg.bright = constrain(prefs.getUChar("bright", cfg.bright), 5, 100);
  cfg.speed = constrain(prefs.getUShort("speed", cfg.speed), 25, 300);
  cfg.flip = prefs.getBool("flip", cfg.flip);
  cfg.h24 = prefs.getBool("h24", cfg.h24);
  if (prefs.isKey("text")) prefs.getString("text", cfg.text, sizeof(cfg.text));
}

static void saveSettings() {
  unsavedSince = 0;
  prefs.putUChar("screen", cfg.screen);
  prefs.putUInt("bg", cfg.colors.bg);
  prefs.putUInt("fg", cfg.colors.fg);
  prefs.putUInt("accent", cfg.colors.accent);
  prefs.putUChar("bright", cfg.bright);
  prefs.putUShort("speed", cfg.speed);
  prefs.putBool("flip", cfg.flip);
  prefs.putBool("h24", cfg.h24);
  prefs.putString("text", cfg.text);
}

// ---------- drawing to the display ----------

static Grid grid;
static uint8_t shown[MAX_GW * MAX_GH];
static bool redrawAll = true;
static uint32_t animTime = 0;

static void applyDisplaySettings() {
  lcd.setRotation(cfg.flip ? 3 : 1);
  lcd.setBrightness(cfg.bright * 255 / 100);
  redrawAll = true;
}

static bool screenAvailable(int screen) {
  switch (screen) {
    case SCR_CLOCK:   return time(nullptr) > 1700000000;  // set by the phone page
    case SCR_DRAWING: return LittleFS.exists(DRAWING_FILE);
    case SCR_PHOTO:   return LittleFS.exists(PHOTO_FILE);
    default:          return screen >= 0 && screen < SCR_COUNT;
  }
}

static void showScreen(uint8_t screen) {
  cfg.screen = screen;
  animTime = 0;
  redrawAll = true;
  markUnsaved();
}

static void stepScreen(int dir) {
  int s = cfg.screen;
  do s = (s + dir + SCR_COUNT) % SCR_COUNT;
  while (!screenAvailable(s));
  showScreen(s);
}

static size_t photoBytes() { return (size_t)lcd.width() * lcd.height() * 2; }

static void drawPhoto() {
  static uint8_t buf[320 * 2 * 8];
  File f = LittleFS.open(PHOTO_FILE, "r");
  if (!f || f.size() != photoBytes()) return;
  const int rowBytes = lcd.width() * 2, rows = sizeof(buf) / rowBytes;
  lcd.startWrite();
  for (int y = 0; y < lcd.height();) {
    int n = min(rows, (int)lcd.height() - y);
    if (f.read(buf, n * rowBytes) != (size_t)(n * rowBytes)) break;
    lcd.pushImage(0, y, lcd.width(), n, (const lgfx::swap565_t *)buf);
    y += n;
  }
  lcd.endWrite();
}

// Drawing file: 'H' 'C', frame count, grid width, grid height, delay / 10 ms, then one byte per cell.
static bool drawingHeaderOk(const uint8_t *h, size_t fileSize) {
  return h[0] == 'H' && h[1] == 'C' && h[2] >= 1 && h[2] <= MAX_DRAW_FRAMES && h[3] == grid.w && h[4] == grid.h &&
         h[5] >= 5 && fileSize == 6 + (size_t)h[2] * grid.w * grid.h;
}

static void loadDrawingFrame() {
  static uint8_t head[6];
  static int loaded = -1;
  if (redrawAll) loaded = -1;
  if (loaded >= 0) {
    int want = animTime / (head[5] * 10) % head[2];
    if (want == loaded) return;
  }
  File f = LittleFS.open(DRAWING_FILE, "r");
  if (!f || f.read(head, 6) != 6 || !drawingHeaderOk(head, f.size())) {
    memset(grid.c, BG, sizeof(grid.c));
    loaded = -1;
    return;
  }
  loaded = animTime / (head[5] * 10) % head[2];
  f.seek(6 + loaded * grid.w * grid.h);
  f.read(grid.c, grid.w * grid.h);
}

static void drawFrame() {
  if (cfg.screen == SCR_PHOTO) {
    if (redrawAll) drawPhoto();
    redrawAll = false;
    return;
  }
  if (cfg.screen == SCR_DRAWING) {
    loadDrawingFrame();
  } else {
    time_t now = time(nullptr);
    struct tm tm;
    gmtime_r(&now, &tm);  // the phone sends local time, so no time zone here
    renderScene(grid, cfg.screen, {animTime, cfg.text, tm.tm_hour, tm.tm_min, tm.tm_sec, cfg.h24});
  }

  // Send only the cells that changed, joining neighbours of the same colour.
  const Colors c = colorsFor(cfg.screen, cfg.colors);
  lcd.startWrite();
  for (int y = 0; y < grid.h; y++) {
    const uint8_t *now = grid.c + y * grid.w, *was = shown + y * grid.w;
    for (int x = 0; x < grid.w;) {
      if (!redrawAll && now[x] == was[x]) {
        x++;
        continue;
      }
      int end = x + 1;
      while (end < grid.w && now[end] == now[x] && (redrawAll || now[end] != was[end])) end++;
      lcd.fillRect(x * CELL, y * CELL, (end - x) * CELL, CELL, inkColor(now[x], c));
      x = end;
    }
  }
  lcd.endWrite();
  memcpy(shown, grid.c, sizeof(shown));
  redrawAll = false;
}

// ---------- battery ----------

static int batteryMv = -1;  // -1 = this board can't measure it

static void readBattery() {
#ifdef BATTERY_PIN
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(BATTERY_PIN);
  batteryMv = sum / 16 * 2;  // the board halves the voltage before measuring
#endif
}

static bool onUsb() { return batteryMv > 4300; }

static int batteryPercent() {
  static const int CURVE[][2] = {{3300, 0}, {3600, 10}, {3700, 30}, {3800, 55}, {3950, 75}, {4150, 100}};
  if (batteryMv < 0) return -1;
  if (batteryMv <= CURVE[0][0]) return 0;
  for (int i = 1; i < 6; i++)
    if (batteryMv < CURVE[i][0]) return map(batteryMv, CURVE[i - 1][0], CURVE[i][0], CURVE[i - 1][1], CURVE[i][1]);
  return 100;
}

// ---------- Wi-Fi and the phone page ----------

static bool wifiOn = false;
static bool wifiStopRequested = false;
static bool hideHelp = false;  // true once the page is open or the button dismissed the instructions
static uint32_t lastRequest = 0;
static char ssid[16], password[9];

static void startWifi() {
  setCpuFrequencyMhz(240);
  WiFi.mode(WIFI_AP);
  snprintf(ssid, sizeof(ssid), "HairClip-%04X", (unsigned)(ESP.getEfuseMac() >> 32) & 0xFFFF);
  if (prefs.getString("wifiPass", password, sizeof(password)) != sizeof(password)) {
    // First use: every clip makes its own password. esp_random() is truly random while Wi-Fi is on.
    static const char CHARS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    for (int i = 0; i < 8; i++) password[i] = CHARS[esp_random() % (sizeof(CHARS) - 1)];
    password[8] = 0;
    prefs.putString("wifiPass", password);
  }
  WiFi.softAP(ssid, password);
  server.begin();
  wifiOn = true;
  hideHelp = false;
  lastRequest = millis();
  Serial.printf("Wi-Fi on: %s, page at http://%s\n", ssid, WiFi.softAPIP().toString().c_str());
}

static void stopWifi() {
  if (!wifiOn) return;
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  setCpuFrequencyMhz(80);  // plenty for the animations, and saves battery
  wifiOn = false;
  redrawAll = true;
  Serial.println("Wi-Fi off");
}

// Two QR codes: join the Wi-Fi, then open the page. Returns true while they cover the screen.
static bool drawWifiHelp() {
  static int drawn = 0;
  int step = !wifiOn || hideHelp ? 0 : WiFi.softAPgetStationNum() == 0 ? 1 : 2;
  if (step == drawn && !(step && redrawAll)) return step != 0;
  drawn = step;
  redrawAll = step == 0;
  if (step == 0) return false;

  char code[64];
  if (step == 1)
    snprintf(code, sizeof(code), "WIFI:T:WPA;S:%s;P:%s;;", ssid, password);
  else
    snprintf(code, sizeof(code), "http://%s", WiFi.softAPIP().toString().c_str());

  const int side = lcd.height();
  const int x = side + 4;
  lcd.fillScreen(TFT_WHITE);
  lcd.qrcode(code, 6, 6, side - 12, 3);
  lcd.setTextColor(TFT_BLACK);
  lcd.setTextDatum(textdatum_t::top_left);
  lcd.setFont(&fonts::Font2);
  if (step == 1) {
    lcd.drawString("1. Join Wi-Fi", x, 12);
    lcd.setFont(&fonts::Font0);
    lcd.drawString(ssid, x, 42);
    lcd.drawString("Password:", x, 62);
    lcd.setFont(&fonts::Font2);
    lcd.drawString(password, x, 74);
  } else {
    lcd.drawString("2. Open page", x, 12);
    lcd.setFont(&fonts::Font0);
    lcd.drawString(code + 7, x, 42);
  }
  return true;
}

static String jsonText(const char *s) {
  String out = "\"";
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') out += '\\';
    out += *s;
  }
  return out + "\"";
}

static String hexColor(uint32_t rgb) {
  char buf[10];
  snprintf(buf, sizeof(buf), "\"#%06x\"", (unsigned)rgb & 0xFFFFFF);
  return buf;
}

static void handleState() {
  String j = "{\"w\":" + String(lcd.width()) + ",\"h\":" + String(lcd.height()) + ",\"gw\":" + String(grid.w) +
             ",\"gh\":" + String(grid.h) + ",\"screen\":" + String(cfg.screen) + ",\"bg\":" + hexColor(cfg.colors.bg) +
             ",\"fg\":" + hexColor(cfg.colors.fg) + ",\"accent\":" + hexColor(cfg.colors.accent) +
             ",\"bright\":" + String(cfg.bright) + ",\"speed\":" + String(cfg.speed) +
             ",\"flip\":" + String(cfg.flip ? 1 : 0) + ",\"text\":" + jsonText(cfg.text) +
             ",\"battery\":" + String(batteryPercent()) + ",\"usb\":" + (onUsb() ? "true" : "false") + ",\"screens\":[";
  bool first = true;
  for (int i = 0; i < SCR_COUNT; i++) {
    if (!screenAvailable(i)) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"id\":" + String(i) + ",\"name\":" + jsonText(SCREEN_NAMES[i]) + "}";
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j + "]}");
}

static void readColor(const char *name, uint32_t &color) {
  String v = server.arg(name);
  if (v.length() != 7 || v[0] != '#') return;
  char *end;
  uint32_t rgb = strtoul(v.c_str() + 1, &end, 16);
  if (*end == 0) color = rgb;
}

static void handleSet() {
  readColor("bg", cfg.colors.bg);
  readColor("fg", cfg.colors.fg);
  readColor("accent", cfg.colors.accent);
  if (server.hasArg("bright")) cfg.bright = constrain(server.arg("bright").toInt(), 5, 100);
  if (server.hasArg("speed")) cfg.speed = constrain(server.arg("speed").toInt(), 25, 300);
  if (server.hasArg("flip")) cfg.flip = server.arg("flip") == "1";
  if (server.hasArg("text")) {
    String v = server.arg("text");
    int n = 0;
    for (unsigned i = 0; i < v.length() && n < MAX_TEXT; i++)
      if (v[i] >= ' ' && v[i] <= '~') cfg.text[n++] = v[i];
    cfg.text[n] = 0;
    animTime = 0;
  }
  if (server.hasArg("screen") && screenAvailable(server.arg("screen").toInt())) showScreen(server.arg("screen").toInt());
  applyDisplaySettings();
  markUnsaved();
  server.send(200, "text/plain", "ok");
}

static void handleTime() {
  timeval tv = {(time_t)strtoul(server.arg("t").c_str(), nullptr, 10), 0};
  if (tv.tv_sec > 1700000000) settimeofday(&tv, nullptr);
  cfg.h24 = server.arg("h24") == "1";
  markUnsaved();
  server.send(200, "text/plain", "ok");
}

static const char *uploadError = "No file received.";
static bool uploadIsPhoto = false;

static void handleUploadData() {
  static File file;
  static size_t received;
  HTTPUpload &u = server.upload();
  lastRequest = millis();
  if (u.status == UPLOAD_FILE_START) {
    received = 0;
    uploadIsPhoto = u.name == "photo";
    file = LittleFS.open(TEMP_FILE, "w");
    uploadError = file ? nullptr : "The clip couldn't open its storage.";
  } else if (u.status == UPLOAD_FILE_WRITE) {
    received += u.currentSize;
    size_t limit = uploadIsPhoto ? photoBytes() : 6 + (size_t)MAX_DRAW_FRAMES * grid.w * grid.h;
    if (!uploadError && received > limit) uploadError = "That file is too big.";
    if (!uploadError && file.write(u.buf, u.currentSize) != u.currentSize) uploadError = "The clip's storage is full.";
  } else {
    if (file) file.close();
    if (u.status == UPLOAD_FILE_ABORTED) uploadError = "The upload was cut off. Try again.";
  }
}

static void handleUploadDone() {
  const char *error = uploadError;
  uploadError = "No file received.";
  if (!error) {
    File f = LittleFS.open(TEMP_FILE, "r");
    uint8_t head[6] = {0};
    bool ok = f && (uploadIsPhoto ? f.size() == photoBytes() : f.read(head, 6) == 6 && drawingHeaderOk(head, f.size()));
    f.close();
    if (!ok) error = "The clip couldn't read that file.";
  }
  const char *target = uploadIsPhoto ? PHOTO_FILE : DRAWING_FILE;
  if (!error && !LittleFS.rename(TEMP_FILE, target)) error = "The clip couldn't save that file.";
  if (error) {
    LittleFS.remove(TEMP_FILE);
    server.send(400, "text/plain", error);
    return;
  }
  showScreen(uploadIsPhoto ? SCR_PHOTO : SCR_DRAWING);
  server.send(200, "text/plain", "ok");
}

static void handleDrawing() {
  File f = LittleFS.open(DRAWING_FILE, "r");
  if (!f) return server.send(404, "text/plain", "No drawing saved.");
  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(f, "application/octet-stream");
}

static void setupServer() {
  // Wrap each handler so any request counts as activity for the Wi-Fi idle timer.
  auto on = [](const char *path, HTTPMethod method, void (*fn)()) {
    server.on(path, method, [fn]() {
      lastRequest = millis();
      fn();
    });
  };
  on("/", HTTP_GET, []() {
    hideHelp = true;
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML, INDEX_HTML_END - INDEX_HTML);
  });
  on("/state", HTTP_GET, handleState);
  on("/drawing", HTTP_GET, handleDrawing);
  on("/set", HTTP_POST, handleSet);
  on("/time", HTTP_POST, handleTime);
  on("/wifi-off", HTTP_POST, []() {
    server.send(200, "text/plain", "ok");
    wifiStopRequested = true;
  });
  server.on("/upload", HTTP_POST, handleUploadDone, handleUploadData);
}

// ---------- sleep ----------

static void goToSleep() {
  Serial.println("Sleeping");
  Serial.flush();
  if (unsavedSince) saveSettings();
  stopWifi();
  lcd.setBrightness(0);
  lcd.sleep();
  while (digitalRead(SLEEP_BUTTON) == LOW) delay(10);  // or the held button would wake it again
  delay(50);
#ifdef BATTERY_ENABLE_PIN
  digitalWrite(BATTERY_ENABLE_PIN, LOW);
#endif
#ifdef DISPLAY_POWER_PIN
  digitalWrite(DISPLAY_POWER_PIN, LOW);
#endif
  const gpio_num_t wake = (gpio_num_t)SLEEP_BUTTON;
  if (SLEEP_BUTTON_MODE == INPUT_PULLUP) {
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keeps the pull-up alive
    rtc_gpio_pullup_en(wake);
    rtc_gpio_pulldown_dis(wake);
  }
  esp_sleep_enable_ext0_wakeup(wake, LOW);
  esp_deep_sleep_start();
}

static void checkBattery() {
  static uint32_t last = 0;
  static int lowCount = 0;
  if (last && millis() - last < 5000) return;
  last = millis() | 1;
  readBattery();
  // Below 2.5 V means there is no real battery on the pin, so ignore it.
  lowCount = batteryMv > 2500 && batteryMv < LOW_BATTERY_MV ? lowCount + 1 : 0;
  if (lowCount < 3) return;
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(TFT_WHITE);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.setFont(&fonts::Font4);
  lcd.drawString("Charge me", lcd.width() / 2, lcd.height() / 2);
  delay(3000);
  goToSleep();
}

// ---------- buttons ----------

enum Press { NONE, TAP, HOLD, LONG_HOLD };

struct Button {
  int pin;
  bool down = true;  // starts "used up", so the press that woke the clip does nothing
  bool used = true;
  uint32_t since = 0;

  explicit Button(int p) : pin(p) {}

  // With `twoStage`, HOLD is reported on release so the press can still grow into LONG_HOLD.
  Press poll(bool twoStage) {
    bool now = digitalRead(pin) == LOW;
    uint32_t held = millis() - since;
    if (now != down) {
      if (held < 30) return NONE;  // contact bounce
      down = now;
      since = millis();
      if (now) {
        used = false;
        return NONE;
      }
      if (used) return NONE;
      return held < HOLD_MS ? TAP : HOLD;
    }
    if (!down || used) return NONE;
    if (held < (twoStage ? LONG_HOLD_MS : HOLD_MS)) return NONE;
    used = true;
    return twoStage ? LONG_HOLD : HOLD;
  }
};

static Button nextButton{NEXT_BUTTON};
#ifndef ONE_BUTTON
static Button backButton{SLEEP_BUTTON};
#endif

static void checkButtons() {
#ifdef ONE_BUTTON
  Press p = nextButton.poll(true);
  if (p == LONG_HOLD) goToSleep();
#else
  Press p = nextButton.poll(false);
  Press b = backButton.poll(false);
  if (b == HOLD) goToSleep();
  if (b == TAP) stepScreen(-1);
#endif
  if (p == HOLD) wifiOn ? stopWifi() : startWifi();
  if (p == TAP) {
    if (wifiOn && !hideHelp)
      hideHelp = true;
    else
      stepScreen(1);
  }
}

// ---------- main ----------

void setup() {
  Serial.begin(115200);
#ifdef DISPLAY_POWER_PIN
  pinMode(DISPLAY_POWER_PIN, OUTPUT);
  digitalWrite(DISPLAY_POWER_PIN, HIGH);
#endif
#ifdef BATTERY_ENABLE_PIN
  pinMode(BATTERY_ENABLE_PIN, OUTPUT);
  digitalWrite(BATTERY_ENABLE_PIN, HIGH);
#endif
  rtc_gpio_deinit((gpio_num_t)SLEEP_BUTTON);  // hand the wake button back after deep sleep
  pinMode(NEXT_BUTTON, INPUT_PULLUP);
  pinMode(SLEEP_BUTTON, SLEEP_BUTTON_MODE);

  while (!lcd.init()) {
    Serial.println("No display found. This firmware was built for: " BOARD_NAME);
    delay(2000);
  }
  prefs.begin("hairclip");
  loadSettings();
  if (!LittleFS.begin(true)) Serial.println("Storage failed, drawings and photos won't work");
  applyDisplaySettings();
  grid.w = min((int)lcd.width() / CELL, MAX_GW);
  grid.h = min((int)lcd.height() / CELL, MAX_GH);
  if (!screenAvailable(cfg.screen)) cfg.screen = SCR_HANGRY;
  setupServer();
  setCpuFrequencyMhz(80);
  Serial.printf("Hair clip ready on %s, %dx%d\n", BOARD_NAME, (int)lcd.width(), (int)lcd.height());
}

void loop() {
  static uint32_t lastFrame = 0;
  checkButtons();
  checkBattery();
  if (wifiOn) {
    server.handleClient();
    if (wifiStopRequested || millis() - lastRequest > WIFI_IDLE_OFF_MS) {
      if (wifiStopRequested) delay(200);  // let the reply reach the phone
      wifiStopRequested = false;
      stopWifi();
    }
  }
  uint32_t now = millis();
  if (now - lastFrame >= FRAME_MS) {
    animTime += min(now - lastFrame, (uint32_t)200) * cfg.speed / 100;
    lastFrame = now;
    if (!drawWifiHelp()) drawFrame();
  }
  if (unsavedSince && now - unsavedSince > 1500) saveSettings();
  delay(wifiOn ? 2 : 8);
}

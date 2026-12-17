#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <vector>
#include <algorithm>

// Shared SPI chip-select pins (NodeMCU ESP8266: D2 = GPIO4, D8 = GPIO15)
static constexpr uint8_t TFT_CS_PIN = D2;
static constexpr uint8_t SD_CS_PIN  = D8;

// Two push buttons wired to GND with INPUT_PULLUP
// Keep both unpressed at boot / reset / USB upload
static constexpr uint8_t BTN_MAIN_PIN = D3;  // Short: Next slide | Long (700ms): Open Menu
static constexpr uint8_t BTN_AUX_PIN  = D4;  // In playback: Short = Prev slide | Long = Pause/Resume
                                              // In menu: Short = Move cursor | Long = Select / Exit

// Optional backlight PWM pin (-1 if BL is wired to 3V3 or controlled externally)
static constexpr int8_t  BL_PIN       = -1;

// Frame & buffer sizing (160x128 RGB565 -> 40,960 bytes per slide)
static constexpr int16_t  FRAME_W          = 160;
static constexpr int16_t  FRAME_H          = 128;
static constexpr int16_t  BAND_H           = 8;     // 160 * 8 * 2 = 2560 bytes per band
static constexpr size_t   EXPECTED_BIN_SZ  = static_cast<size_t>(FRAME_W) * FRAME_H * 2;

static constexpr uint32_t DEBOUNCE_MS      = 35;
static constexpr uint32_t LONG_PRESS_MS    = 700;
static constexpr uint32_t STATUS_SHOW_MS   = 1500;
static constexpr bool     INVERT_PANEL     = false;
static constexpr bool     SWAP_RGB565_BYTE = true;

enum TransitionMode : uint8_t {
  TRANS_INSTANT = 0,
  TRANS_WIPE_DOWN,
  TRANS_INTERLEAVE,
  TRANS_COUNT
};

static const uint32_t DURATION_OPTIONS_MS[] = {2000, 4000, 8000, 15000};
static const char*    DURATION_LABELS[]     = {"2s", "4s", "8s", "15s"};
static constexpr uint8_t DURATION_COUNT     = 4;

static const uint8_t  BRIGHTNESS_OPTIONS[]  = {25, 50, 75, 100};
static constexpr uint8_t BRIGHTNESS_COUNT   = 4;

static const char*    TRANS_LABELS[]        = {"Instant", "Wipe", "Interleave"};

TFT_eSPI tft = TFT_eSPI();

std::vector<String> slidePaths;
size_t currentSlide = 0;
bool isPaused = false;
bool inMenu = false;
uint8_t menuCursor = 0;      // 0 = Duration, 1 = Brightness, 2 = Transition, 3 = Exit Menu

uint8_t durationIdx = 1;     // Default 4s
uint8_t brightnessIdx = 3;   // Default 100%
uint8_t transitionMode = TRANS_WIPE_DOWN;

uint32_t lastSwitchMs = 0;
uint32_t statusUntilMs = 0;

void selectSdBus() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, LOW);
}

void deselectAllSpi() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, HIGH);
}

void applyBrightness() {
  if (BL_PIN >= 0) {
    uint8_t pct = BRIGHTNESS_OPTIONS[brightnessIdx];
    uint16_t duty = static_cast<uint16_t>((pct * 1023UL) / 100UL);
    analogWrite(static_cast<uint8_t>(BL_PIN), duty);
  }
}

bool hasBinExtension(const String& name) {
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".bin");
}

void scanSdSlides() {
  slidePaths.clear();

  selectSdBus();
  File root = SD.open("/");
  if (!root) {
    deselectAllSpi();
    Serial.println("ERROR: Failed to open SD root directory.");
    return;
  }

  while (true) {
    File entry = root.openNextFile();
    if (!entry) {
      break;
    }

    if (!entry.isDirectory()) {
      String fname = String(entry.name());
      if (!fname.startsWith("/")) {
        fname = "/" + fname;
      }

      int slashIdx = fname.lastIndexOf('/');
      String baseName = (slashIdx >= 0) ? fname.substring(slashIdx + 1) : fname;

      if (!baseName.startsWith("._") &&
          hasBinExtension(baseName) &&
          entry.size() == EXPECTED_BIN_SZ) {
        slidePaths.push_back(fname);
      }
    }

    entry.close();
    yield();
  }

  root.close();
  deselectAllSpi();

  std::sort(slidePaths.begin(), slidePaths.end(), [](const String& a, const String& b) {
    return a.compareTo(b) < 0;
  });

  currentSlide = 0;
  Serial.printf("Found %u valid RGB565 slide(s) on SD.\n", static_cast<unsigned>(slidePaths.size()));
}

void showBadge(const char* text, uint32_t durationMs = STATUS_SHOW_MS) {
  statusUntilMs = millis() + durationMs;

  deselectAllSpi();
  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);

  const int16_t padX = 4;
  const int16_t padY = 3;
  const int16_t boxW = tft.textWidth(text) + padX * 2;
  const int16_t boxH = 8 + padY * 2;

  tft.fillRect(2, 2, boxW, boxH, TFT_BLACK);
  tft.drawRect(2, 2, boxW, boxH, TFT_WHITE);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(text, 2 + padX, 2 + padY);
}

bool readBandAtRow(File& f, int16_t rowY, int16_t h, uint16_t* lineBuf) {
  size_t byteOffset = static_cast<size_t>(rowY) * FRAME_W * sizeof(uint16_t);
  size_t bytesToRead = static_cast<size_t>(FRAME_W) * h * sizeof(uint16_t);

  selectSdBus();
  if (!f.seek(byteOffset)) {
    deselectAllSpi();
    return false;
  }
  size_t got = f.read(reinterpret_cast<uint8_t*>(lineBuf), bytesToRead);
  deselectAllSpi();
  return (got == bytesToRead);
}

bool drawRawRgb565WithTransition(const char* path, TransitionMode mode) {
  uint16_t lineBuf[FRAME_W * BAND_H];

  selectSdBus();
  File f = SD.open(path, FILE_READ);
  if (!f || f.size() != EXPECTED_BIN_SZ) {
    if (f) f.close();
    deselectAllSpi();
    Serial.printf("%s -> missing or invalid size\n", path);
    return false;
  }

  deselectAllSpi();
  tft.setSwapBytes(SWAP_RGB565_BYTE);

  bool ok = true;

  if (mode == TRANS_INTERLEAVE) {
    // Pass 1: even bands (0, 16, 32...)
    for (int16_t y = 0; y < FRAME_H; y += BAND_H * 2) {
      int16_t h = min<int16_t>(BAND_H, FRAME_H - y);
      if (!readBandAtRow(f, y, h, lineBuf)) { ok = false; break; }
      digitalWrite(SD_CS_PIN, HIGH);
      tft.pushImage(0, y, FRAME_W, h, lineBuf);
      delay(12);
      yield();
    }
    // Pass 2: odd bands (8, 24, 40...)
    if (ok) {
      for (int16_t y = BAND_H; y < FRAME_H; y += BAND_H * 2) {
        int16_t h = min<int16_t>(BAND_H, FRAME_H - y);
        if (!readBandAtRow(f, y, h, lineBuf)) { ok = false; break; }
        digitalWrite(SD_CS_PIN, HIGH);
        tft.pushImage(0, y, FRAME_W, h, lineBuf);
        delay(12);
        yield();
      }
    }
  } else {
    for (int16_t y = 0; y < FRAME_H; y += BAND_H) {
      int16_t h = min<int16_t>(BAND_H, FRAME_H - y);
      if (!readBandAtRow(f, y, h, lineBuf)) { ok = false; break; }
      digitalWrite(SD_CS_PIN, HIGH);
      tft.pushImage(0, y, FRAME_W, h, lineBuf);
      if (mode == TRANS_WIPE_DOWN) {
        delay(10);
      }
      yield();
    }
  }

  f.close();
  deselectAllSpi();
  return ok;
}

void drawSlide(size_t index, TransitionMode mode = static_cast<TransitionMode>(transitionMode)) {
  if (slidePaths.empty()) {
    deselectAllSpi();
    tft.fillScreen(TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("No .BIN on SD", FRAME_W / 2, FRAME_H / 2);
    return;
  }

  const String& path = slidePaths[index];
  bool ok = drawRawRgb565WithTransition(path.c_str(), mode);

  Serial.printf("Slide %s -> %s (heap: %u B)\n",
                path.c_str(),
                ok ? "OK" : "ERR",
                static_cast<unsigned>(ESP.getFreeHeap()));

  if (!inMenu && isPaused) {
    showBadge("PAUSED", 60000);
  } else if (!inMenu) {
    statusUntilMs = 0;
  }
}

void renderMenu() {
  deselectAllSpi();
  tft.fillScreen(TFT_BLACK);
  tft.drawRect(1, 1, FRAME_W - 2, FRAME_H - 2, TFT_WHITE);

  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("SETTINGS (D3:Next D4:Sel)", 8, 8);

  char line0[32];
  char line1[32];
  char line2[32];

  snprintf(line0, sizeof(line0), "Duration : %s", DURATION_LABELS[durationIdx]);
  if (BL_PIN >= 0) {
    snprintf(line1, sizeof(line1), "Bright   : %u%%", BRIGHTNESS_OPTIONS[brightnessIdx]);
  } else {
    snprintf(line1, sizeof(line1), "Bright   : 3V3 Fixed");
  }
  snprintf(line2, sizeof(line2), "Anim     : %s", TRANS_LABELS[transitionMode]);

  const char* items[4] = {line0, line1, line2, "Exit Menu"};
  for (uint8_t i = 0; i < 4; i++) {
    int16_t y = 28 + i * 20;
    bool selected = (menuCursor == i);
    tft.setTextColor(selected ? TFT_GREEN : TFT_WHITE, TFT_BLACK);
    tft.drawString(selected ? ">" : " ", 10, y);
    tft.drawString(items[i], 20, y);
  }
}

void activateMenuItem() {
  if (menuCursor == 0) {
    durationIdx = (durationIdx + 1) % DURATION_COUNT;
    renderMenu();
  } else if (menuCursor == 1) {
    brightnessIdx = (brightnessIdx + 1) % BRIGHTNESS_COUNT;
    applyBrightness();
    renderMenu();
  } else if (menuCursor == 2) {
    transitionMode = (transitionMode + 1) % TRANS_COUNT;
    renderMenu();
  } else {
    inMenu = false;
    lastSwitchMs = millis();
    drawSlide(currentSlide, TRANS_INSTANT);
  }
}

void handleButtons(uint32_t now) {
  // Button 1 on D3: Short = Next slide (or move cursor in menu) | Long = Toggle Menu
  static bool mainStable = false;
  static bool mainLastRaw = false;
  static uint32_t mainDebounceMs = 0;
  static uint32_t mainPressStartMs = 0;
  static bool mainLongFired = false;

  bool mainRaw = (digitalRead(BTN_MAIN_PIN) == LOW);
  if (mainRaw != mainLastRaw) {
    mainLastRaw = mainRaw;
    mainDebounceMs = now;
  }
  if ((now - mainDebounceMs) >= DEBOUNCE_MS && mainRaw != mainStable) {
    mainStable = mainRaw;
    if (mainStable) {
      mainPressStartMs = now;
      mainLongFired = false;
    } else if (!mainLongFired) {
      if (inMenu) {
        menuCursor = (menuCursor + 1) % 4;
        renderMenu();
      } else if (!slidePaths.empty()) {
        currentSlide = (currentSlide + 1) % slidePaths.size();
        lastSwitchMs = now;
        drawSlide(currentSlide);
      }
    }
  }
  if (mainStable && !mainLongFired && (now - mainPressStartMs >= LONG_PRESS_MS)) {
    mainLongFired = true;
    inMenu = !inMenu;
    lastSwitchMs = now;
    if (inMenu) {
      menuCursor = 0;
      renderMenu();
    } else {
      drawSlide(currentSlide, TRANS_INSTANT);
    }
  }

  // Button 2 on D4: In menu = Cycle/Select item | In playback: Short = Prev slide, Long = Pause/Resume
  static bool auxStable = false;
  static bool auxLastRaw = false;
  static uint32_t auxDebounceMs = 0;
  static uint32_t auxPressStartMs = 0;
  static bool auxLongFired = false;

  bool auxRaw = (digitalRead(BTN_AUX_PIN) == LOW);
  if (auxRaw != auxLastRaw) {
    auxLastRaw = auxRaw;
    auxDebounceMs = now;
  }
  if ((now - auxDebounceMs) >= DEBOUNCE_MS && auxRaw != auxStable) {
    auxStable = auxRaw;
    if (auxStable) {
      auxPressStartMs = now;
      auxLongFired = false;
    } else if (!auxLongFired) {
      if (inMenu) {
        activateMenuItem();
      } else if (!slidePaths.empty()) {
        currentSlide = (currentSlide + slidePaths.size() - 1) % slidePaths.size();
        lastSwitchMs = now;
        drawSlide(currentSlide);
      }
    }
  }
  if (!inMenu && auxStable && !auxLongFired && (now - auxPressStartMs >= LONG_PRESS_MS)) {
    auxLongFired = true;
    isPaused = !isPaused;
    lastSwitchMs = now;
    if (isPaused) {
      showBadge("PAUSED", 60000);
    } else {
      showBadge("AUTO", STATUS_SHOW_MS);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n--- ESP8266 ST7735 RGB565 Frame + Menu ---");

  pinMode(TFT_CS_PIN, OUTPUT);
  pinMode(SD_CS_PIN, OUTPUT);
  pinMode(BTN_MAIN_PIN, INPUT_PULLUP);
  pinMode(BTN_AUX_PIN, INPUT_PULLUP);
  if (BL_PIN >= 0) {
    pinMode(static_cast<uint8_t>(BL_PIN), OUTPUT);
  }
  deselectAllSpi();

  tft.init();
  tft.invertDisplay(INVERT_PANEL);
  tft.setRotation(1);  // 160x128 landscape
  applyBrightness();
  deselectAllSpi();
  tft.fillScreen(TFT_BLACK);

  selectSdBus();
  if (!SD.begin(SD_CS_PIN)) {
    deselectAllSpi();
    Serial.println("ERROR: SD.begin() failed! Check 3V3, GND, and D8 (SD_CS).");
    while (true) {
      delay(1000);
    }
  }
  deselectAllSpi();
  Serial.println("SD card initialized.");

  scanSdSlides();
  drawSlide(currentSlide, TRANS_INSTANT);
  lastSwitchMs = millis();
}

void loop() {
  uint32_t now = millis();

  handleButtons(now);

  if (!inMenu) {
    if (!isPaused && statusUntilMs > 0 && static_cast<int32_t>(now - statusUntilMs) >= 0) {
      statusUntilMs = 0;
      if (!slidePaths.empty()) {
        drawSlide(currentSlide, TRANS_INSTANT);
      }
    }

    uint32_t activeDelay = DURATION_OPTIONS_MS[durationIdx];
    if (!isPaused && !slidePaths.empty() && (now - lastSwitchMs >= activeDelay)) {
      lastSwitchMs = now;
      currentSlide = (currentSlide + 1) % slidePaths.size();
      drawSlide(currentSlide);
    }
  }

  yield();
}

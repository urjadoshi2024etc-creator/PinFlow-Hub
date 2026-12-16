#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <vector>
#include <algorithm>

// Shared SPI chip-select pins (NodeMCU ESP8266: D2 = GPIO4, D8 = GPIO15)
static constexpr uint8_t TFT_CS_PIN = D2;
static constexpr uint8_t SD_CS_PIN  = D8;

// Control button: wire between D1 (GPIO5) and GND using internal pull-up
static constexpr uint8_t BTN_PIN = D1;

// Slideshow & UI timing settings
static constexpr uint32_t SLIDE_DELAY_MS    = 4000;   // Auto-advance interval (ms)
static constexpr uint32_t DEBOUNCE_MS       = 35;     // Button debounce window (ms)
static constexpr uint32_t LONG_PRESS_MS     = 700;    // Hold >= 700ms to toggle Pause
static constexpr uint32_t STATUS_SHOW_MS    = 1800;   // How long status badge stays visible
static constexpr bool     SWAP_RGB_BYTES    = true;   // Set false if colors look swapped
static constexpr bool     INVERT_PANEL      = false;  // Set true if tone looks inverted

TFT_eSPI tft = TFT_eSPI();

std::vector<String> slidePaths;
size_t currentSlide = 0;
bool isPaused = false;
uint32_t lastSwitchMs = 0;
uint32_t statusUntilMs = 0;
String lastStatusText = "";

void selectSdBus() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, LOW);
}

void deselectAllSpi() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, HIGH);
}

bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (x >= tft.width() || y >= tft.height()) {
    return true;
  }
  digitalWrite(SD_CS_PIN, HIGH);
  tft.pushImage(x, y, w, h, bitmap);
  return true;
}

bool hasJpegExtension(const String& name) {
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".jpg") || lower.endsWith(".jpeg");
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
      // Skip hidden/macOS resource files like ._001.jpg
      int slashIdx = fname.lastIndexOf('/');
      String baseName = (slashIdx >= 0) ? fname.substring(slashIdx + 1) : fname;
      if (!baseName.startsWith("._") && hasJpegExtension(baseName) && entry.size() > 0) {
        slidePaths.push_back(fname);
      }
    }
    entry.close();
  }
  root.close();
  deselectAllSpi();

  std::sort(slidePaths.begin(), slidePaths.end(), [](const String& a, const String& b) {
    return a.compareTo(b) < 0;
  });

  currentSlide = 0;
  Serial.printf("Found %u valid JPEG slide(s) on SD.\n", static_cast<unsigned>(slidePaths.size()));
  for (size_t i = 0; i < slidePaths.size(); i++) {
    Serial.printf("  [%u] %s\n", static_cast<unsigned>(i + 1), slidePaths[i].c_str());
  }
}

void showBadge(const String& text, uint32_t durationMs = STATUS_SHOW_MS) {
  lastStatusText = text;
  statusUntilMs = millis() + durationMs;

  deselectAllSpi();
  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);
  int16_t padX = 4;
  int16_t padY = 3;
  int16_t boxW = tft.textWidth(text) + padX * 2;
  int16_t boxH = 8 + padY * 2;

  tft.fillRect(2, 2, boxW, boxH, TFT_BLACK);
  tft.drawRect(2, 2, boxW, boxH, TFT_WHITE);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(text, 2 + padX, 2 + padY);
}

void drawSlide(size_t index) {
  if (slidePaths.empty()) {
    deselectAllSpi();
    tft.fillScreen(TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("No .JPG on SD", tft.width() / 2, tft.height() / 2);
    return;
  }

  const String& path = slidePaths[index];

  selectSdBus();
  File f = SD.open(path.c_str(), FILE_READ);
  size_t fileSize = f ? f.size() : 0;
  if (f) {
    f.close();
  }
  deselectAllSpi();

  if (fileSize == 0) {
    Serial.printf("%s -> missing or 0 bytes (skipping)\n", path.c_str());
    return;
  }

  // Full black clear keeps letterbox/pillarbox margins clean and erases prior badge
  deselectAllSpi();
  tft.fillScreen(TFT_BLACK);

  selectSdBus();
  JRESULT res = TJpgDec.drawSdJpg(0, 0, path.c_str());
  deselectAllSpi();

  Serial.printf("[%u/%u] %s (%u B) -> code: %d\n",
                static_cast<unsigned>(index + 1),
                static_cast<unsigned>(slidePaths.size()),
                path.c_str(),
                static_cast<unsigned>(fileSize),
                static_cast<int>(res));

  char badge[24];
  snprintf(badge, sizeof(badge), "%u/%u%s",
           static_cast<unsigned>(index + 1),
           static_cast<unsigned>(slidePaths.size()),
           isPaused ? " PAUSED" : "");
  showBadge(badge, STATUS_SHOW_MS);
}

void handleButton(uint32_t now) {
  static bool stablePressed = false;
  static bool lastRawPressed = false;
  static uint32_t lastDebounceMs = 0;
  static uint32_t pressStartMs = 0;
  static bool longPressFired = false;

  bool rawPressed = (digitalRead(BTN_PIN) == LOW);
  if (rawPressed != lastRawPressed) {
    lastRawPressed = rawPressed;
    lastDebounceMs = now;
  }

  if ((now - lastDebounceMs) >= DEBOUNCE_MS && rawPressed != stablePressed) {
    stablePressed = rawPressed;
    if (stablePressed) {
      pressStartMs = now;
      longPressFired = false;
    } else {
      // Released before long-press threshold -> Next Slide
      if (!longPressFired && !slidePaths.empty()) {
        currentSlide = (currentSlide + 1) % slidePaths.size();
        lastSwitchMs = now;
        drawSlide(currentSlide);
      }
    }
  }

  if (stablePressed && !longPressFired && (now - pressStartMs >= LONG_PRESS_MS)) {
    longPressFired = true;
    isPaused = !isPaused;
    lastSwitchMs = now;
    if (isPaused) {
      Serial.println("Slideshow PAUSED.");
      showBadge("PAUSED", 60000);
    } else {
      Serial.println("Slideshow RESUMED.");
      char badge[24];
      snprintf(badge, sizeof(badge), "%u/%u AUTO",
               static_cast<unsigned>(currentSlide + 1),
               static_cast<unsigned>(slidePaths.size()));
      showBadge(badge, STATUS_SHOW_MS);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n--- ESP8266 ST7735 Desk Frame (Auto-Scan + Button) ---");

  pinMode(TFT_CS_PIN, OUTPUT);
  pinMode(SD_CS_PIN, OUTPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);
  deselectAllSpi();

  tft.init();
  tft.invertDisplay(INVERT_PANEL);
  tft.setRotation(1);  // Landscape: 160x128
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

  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(SWAP_RGB_BYTES);
  TJpgDec.setCallback(tftOutput);

  scanSdSlides();
  drawSlide(currentSlide);
  lastSwitchMs = millis();
}

void loop() {
  uint32_t now = millis();

  handleButton(now);

  // Clear temporary badge once its display window expires (unless paused)
  if (!isPaused && statusUntilMs > 0 && static_cast<int32_t>(now - statusUntilMs) >= 0) {
    statusUntilMs = 0;
    if (!slidePaths.empty()) {
      drawSlide(currentSlide);
    }
  }

  // Auto-advance when running
  if (!isPaused && !slidePaths.empty() && (now - lastSwitchMs >= SLIDE_DELAY_MS)) {
    lastSwitchMs = now;
    currentSlide = (currentSlide + 1) % slidePaths.size();
    drawSlide(currentSlide);
  }

  yield();
}
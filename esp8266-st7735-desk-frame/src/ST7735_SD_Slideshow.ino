#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>

static constexpr uint8_t TFT_CS_PIN = D2;
static constexpr uint8_t SD_CS_PIN = D8;

static constexpr uint8_t MAX_SLIDES      = 10;
static constexpr uint32_t SLIDE_DELAY_MS = 4000;
static constexpr bool     SWAP_RGB_BYTES = true;
static constexpr bool     INVERT_PANEL   = false;

TFT_eSPI tft = TFT_eSPI();

bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (x >= tft.width() || y >= tft.height()) {
    return true;
  }
  digitalWrite(SD_CS_PIN, HIGH);
  tft.pushImage(x, y, w, h, bitmap);
  return true;
}

void selectSdBus() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, LOW);
}

void deselectAllSpi() {
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(SD_CS_PIN, HIGH);
}

void drawSlide(uint8_t index) {
  char path[16];
  snprintf(path, sizeof(path), "/%03u.jpg", index);

  selectSdBus();
  File f = SD.open(path, FILE_READ);
  size_t fileSize = f ? f.size() : 0;
  if (f) {
    f.close();
  }
  deselectAllSpi();

  if (fileSize == 0) {
    Serial.printf("%s -> missing or 0 bytes (skipping)\n", path);
    return;
  }

  tft.fillScreen(TFT_BLACK);

  selectSdBus();
  JRESULT res = TJpgDec.drawSdJpg(0, 0, path);
  deselectAllSpi();

  Serial.printf("%s (%u B) -> code: %d\n",
                path,
                static_cast<unsigned>(fileSize),
                static_cast<int>(res));
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n--- ST7735 160x128 SD Slideshow ---");

  pinMode(TFT_CS_PIN, OUTPUT);
  pinMode(SD_CS_PIN, OUTPUT);
  deselectAllSpi();

  tft.init();
  tft.invertDisplay(INVERT_PANEL);
  tft.setRotation(1);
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
}

void loop() {
  static uint8_t slideIndex = 1;
  static uint32_t lastSwitchMs = 0;
  static bool firstRun = true;

  uint32_t now = millis();
  if (firstRun || (now - lastSwitchMs >= SLIDE_DELAY_MS)) {
    firstRun = false;
    lastSwitchMs = now;

    drawSlide(slideIndex);

    slideIndex++;
    if (slideIndex > MAX_SLIDES) {
      slideIndex = 1;
    }
  }

  yield();
}

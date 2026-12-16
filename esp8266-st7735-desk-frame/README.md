# ESP8266 ST7735 Desk Photo Frame

A compact embedded photo-frame project using an ESP8266 NodeMCU, a 1.8-inch ST7735 TFT display and a microSD card. The firmware reads numbered JPEG images from the card, decodes them with TJpg_Decoder and displays them as a looping slideshow.

> **Development note:** The original implementation and successful validation were completed on an ESP8266 NodeMCU. An ESP32-S3 SuperMini was also investigated during troubleshooting, but this repository documents the final verified ESP8266 build.

## Features

- Displays JPEG images from a FAT32 microSD card.
- Landscape display output at 160 × 128 pixels.
- Preserves source-image aspect ratio by fitting and padding images instead of cropping.
- Cycles through `001.jpg` to `010.jpg` every four seconds.
- Reports file size and JPEG decoder status over Serial at 115200 baud.
- Includes a development log covering hardware, image preparation, SD-card handling and debugging.

## Hardware

- NodeMCU ESP8266 development board
- 1.8-inch ST7735 TFT LCD (128 × 160 native panel, landscape rotation)
- SPI microSD-card module
- microSD card (the recorded card appeared as approximately 1.8 GB in Fedora)
- Jumper wires and USB cable

### ESP8266 wiring

| Signal | NodeMCU pin | GPIO | TFT | microSD module |
|---|---:|---:|---|---|
| 3.3 V | 3V3 | — | VCC / BL as supported by module | VCC (check module specification) |
| Ground | GND | — | GND | GND |
| SPI clock | D5 | GPIO14 | SCL / SCK | SCK |
| SPI MOSI | D7 | GPIO13 | SDA / MOSI | MOSI |
| SPI MISO | D6 | GPIO12 | Not connected | MISO |
| TFT chip select | D2 | GPIO4 | CS | — |
| TFT data/command | D1 | GPIO5 | DC / A0 | — |
| TFT reset | D0 | GPIO16 | RST / RES | — |
| SD chip select | D8 | GPIO15 | — | CS |

**Electrical warning:** Confirm the exact microSD breakout-board input-voltage specification before powering it. The ESP8266 GPIOs are 3.3 V logic. Do not connect a bare 3.3 V-only SD module to 5 V. Keep all module grounds common. Disconnect USB before changing wiring or inserting/removing the card.

## Software

- Arduino IDE with ESP8266 board support
- `TFT_eSPI`
- `TJpg_Decoder`
- Arduino `SPI` and `SD` libraries
- Fedora Linux was the documented image-preparation and SD-card workflow host
- FFmpeg was used to prepare compatible images

## Repository layout

```text
esp8266-st7735-desk-frame/
├── README.md
├── DOCUMENTATION.md
├── .gitignore
└── src/
    └── ST7735_SD_Slideshow.ino
```

## Quick start

1. Configure `TFT_eSPI` for the ST7735 and the pin mapping above. The TFT_eSPI setup is a local library configuration and is not automatically included by this sketch.
2. Install `TJpg_Decoder` and the ESP8266 board package in Arduino IDE.
3. Prepare 160 × 128 baseline JPEG files using the workflow in [DOCUMENTATION.md](DOCUMENTATION.md).
4. Put `001.jpg` through `010.jpg` in the root of a FAT32 microSD card.
5. Safely eject/unmount the card before removing it from the computer.
6. With the NodeMCU powered off, insert the card into the module and check the wiring.
7. Connect USB, select **NodeMCU 1.0 (ESP-12E Module)**, upload the sketch and open Serial Monitor at **115200 baud**.

A successful run reports `SD card initialized.` and decoder result `code: 0` for each valid image.

## Configuration

Edit the constants near the top of the sketch:

- `MAX_SLIDES`: number of numbered JPEGs in the SD-card root.
- `SLIDE_DELAY_MS`: time between slides in milliseconds.
- `SWAP_RGB_BYTES`: RGB565 byte-order setting for the panel.
- `INVERT_PANEL`: display inversion setting.

## Troubleshooting and engineering log

The full chronological troubleshooting record, command explanations, cross-platform SD-card formatting guidance and safe operating procedure are in [DOCUMENTATION.md](DOCUMENTATION.md).

## Scope and limitations

This is a locally stored JPEG slideshow, not a Wi-Fi photo frame. The firmware expects consecutively numbered files in the SD-card root. The repository intentionally does not include personal wallpaper collections or the contents of the microSD card.

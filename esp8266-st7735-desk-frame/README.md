# ESP8266 ST7735 Desk Photo Frame

A compact, locally stored JPEG photo-frame project built around an **ESP8266 NodeMCU**, a **1.8-inch ST7735 SPI TFT (128 × 160)**, and a **separate SPI microSD breakout module**.

The ESP8266 reads numbered JPEG files from the microSD card, decodes them with `TJpg_Decoder`, and displays them in landscape orientation as a looping slideshow.

> **Project status:** The ESP8266-based slideshow was tested successfully during development. The component images in this repository are reference/product images supplied during documentation, not photographs of the assembled prototype. The 2D wiring map and 3D assembly are documentation aids; verify the physical circuit before applying power.

---

## Project at a glance

| Item | Description |
|---|---|
| Controller | ESP8266 NodeMCU development board |
| Display | 1.8-inch ST7735 SPI TFT, 128 × 160 native resolution |
| Storage | Separate SPI microSD breakout module |
| Display orientation | Landscape, 160 × 128 logical pixels |
| Image format | Baseline JPEG |
| Image sequence | `001.jpg` to `010.jpg` |
| Slide interval | 4 seconds |
| Firmware environment | Arduino IDE / ESP8266 Arduino Core |
| Image preparation | FFmpeg through a Bash script |

## Visual overview

### Hardware components

The TFT board shown below has its own microSD socket, but **that socket is not used** in this project. Storage is provided by the separate blue SPI microSD module.

<table>
  <tr>
    <td align="center" width="33%">
      <img src="hardware/photographs/esp8266-nodemcu-reference.webp" alt="ESP8266 NodeMCU reference board" width="220"><br>
      <b>ESP8266 NodeMCU</b><br>
      <sub>Main controller</sub>
    </td>
    <td align="center" width="33%">
      <img src="hardware/photographs/1.8-inch-st7735-tft-reference.webp" alt="1.8 inch ST7735 TFT reference module front and back" width="220"><br>
      <b>1.8-inch ST7735 TFT</b><br>
      <sub>128 × 160 display; onboard SD socket unused</sub>
    </td>
    <td align="center" width="33%">
      <img src="hardware/photographs/spi-microsd-module-reference.webp" alt="Separate SPI microSD breakout reference module" width="220"><br>
      <b>SPI microSD breakout</b><br>
      <sub>Separate image storage</sub>
    </td>
  </tr>
</table>

### Wiring diagram

The TFT and SD breakout share the SPI clock and MOSI lines. The SD module additionally uses MISO. Each device has its own chip-select signal.

![ESP8266, ST7735 TFT and separate microSD wiring map](hardware/wiring-diagram/connection-map.png)

- [Open the wiring map (PNG)](hardware/wiring-diagram/connection-map.png)
- [Open the scalable wiring map (SVG)](hardware/wiring-diagram/connection-map.svg)

### 3D assembly concept

![Conceptual 3D assembly of the ESP8266 photo frame electronics](hardware/3d-model/assembly-preview.png)

3D model files:
- [STL model](hardware/3d-model/assembly.stl)
- [OpenSCAD source](hardware/3d-model/assembly.scad)
- [Preview image](hardware/3d-model/assembly-preview.png)

> **3D model limitation:** This is a conceptual layout to communicate component placement and wiring intent. It is not a dimensionally verified CAD model of the exact purchased boards, connectors, or enclosure. The wire routing is illustrative.

### Demonstration video

The demonstration video has not yet been added to this repository. Once the final project video is recorded, place it at:

```text
media/demonstration.mp4
```

Then replace this note with a preview GIF (recommended: `media/slideshow-preview.gif`) and a link to the MP4. Do not treat the component reference photographs above as evidence of the assembled prototype.

---

## Features

- Reads JPEG images from a FAT32 microSD card.
- Displays images at 160 × 128 in landscape orientation.
- Fits the complete source image while preserving aspect ratio; unused space is padded black during conversion.
- Cycles through `/001.jpg` to `/010.jpg`.
- Uses a four-second slide interval by default.
- Prints SD initialization, file size, and JPEG decoder status to Serial at 115200 baud.
- Uses independent chip-select lines for the TFT and separate SD module.
- Includes a reusable FFmpeg-based batch image conversion script.

## Hardware

### Bill of materials

| Component | Purpose | Notes |
|---|---|---|
| ESP8266 NodeMCU | Main controller | 3.3 V GPIO logic |
| 1.8-inch ST7735 TFT | Image display | 128 × 160 native panel; landscape rotation in firmware |
| SPI microSD breakout | Image storage interface | Separate module; not the TFT board's integrated SD socket |
| microSD card | Stores JPEG slides | FAT32 used in the documented workflow |
| Jumper wires | Interconnects modules | Keep all grounds common |
| USB cable | Programming and power | Disconnect before changing wiring |

### Pin mapping

| Signal | NodeMCU label | ESP8266 GPIO | TFT pin | Separate SD module pin |
|---|---:|---:|---|---|
| SPI clock | D5 | GPIO14 | SCK / SCL | SCK |
| SPI MOSI | D7 | GPIO13 | SDA / MOSI | MOSI |
| SPI MISO | D6 | GPIO12 | Not connected | MISO |
| TFT chip select | D2 | GPIO4 | CS | — |
| TFT data/command | D1 | GPIO5 | A0 / DC | — |
| TFT reset | D0 | GPIO16 | RESET / RST | — |
| SD chip select | D8 | GPIO15 | — | CS |
| Supply | 3V3 | — | VCC* | VCC* |
| Ground | GND | — | GND | GND |

`*` Confirm the exact breakout board's supply requirements and backlight arrangement. Do not assume every microSD breakout accepts 5 V. The ESP8266 GPIO interface is 3.3 V logic. All grounds must be connected together.

**Important:** D8 / GPIO15 is an ESP8266 boot-strapping pin. External circuitry or pull-ups on this line can affect boot behaviour. Verify the actual board and SD breakout before finalising a permanent build.

## Software and libraries

- Arduino IDE
- ESP8266 Arduino Core
- `TFT_eSPI`
- `TJpg_Decoder`
- Arduino `SPI` and `SD` libraries
- FFmpeg (for preparing JPEG assets)
- Bash (for batch conversion)

The `TFT_eSPI` library requires a local setup matching the display driver and pins. The sketch does not automatically install or configure that library setup.

## Quick start

1. Install the ESP8266 board package in Arduino IDE.
2. Install `TFT_eSPI` and `TJpg_Decoder`.
3. Configure `TFT_eSPI` for the ST7735 panel and the TFT pins in the table above.
4. Prepare JPEG files at 160 × 128 using the conversion script described below.
5. Copy ten images to the root of a FAT32 microSD card as `001.jpg` through `010.jpg`.
6. Safely eject the card from your computer.
7. With power disconnected, insert the card into the **separate SPI microSD breakout** and check all wiring.
8. Select **NodeMCU 1.0 (ESP-12E Module)** in Arduino IDE.
9. Upload `src/ST7735_SD_Slideshow.ino`.
10. Open Serial Monitor at **115200 baud**.

A successful run should report `SD card initialized.` and the JPEG decoder should report `code: 0` for valid images.

## Preparing images

The display's landscape area is 160 × 128 pixels. The project uses FFmpeg to resize images with Lanczos resampling, preserve aspect ratio, and add black padding where necessary.

Default folders:

```text
~/Pictures/wallpapers/       # Source JPEGs
~/Pictures/tft_160x128/      # Converted display-ready JPEGs
```

Run from the repository root:

```bash
chmod +x scripts/convert_images.sh
./scripts/convert_images.sh
```

Custom source and destination folders can be passed as arguments:

```bash
./scripts/convert_images.sh "$HOME/Pictures/wallpapers" "$HOME/Pictures/tft_160x128"
```

The script expects FFmpeg to be installed. It writes converted JPEGs to the output directory; it does not rename them into the numbered slideshow sequence automatically. Rename/copy the selected files as `001.jpg` through `010.jpg` before putting them on the card.

**Why Bash + FFmpeg instead of Python?** The development workflow used FFmpeg commands in a Fedora terminal. No Python/Pillow conversion script was part of the recorded implementation, so this repository documents the actual toolchain rather than inventing a Python script.

## Firmware configuration

The current sketch defines these settings near the top:

```cpp
static constexpr uint8_t MAX_SLIDES      = 10;
static constexpr uint32_t SLIDE_DELAY_MS = 4000;
static constexpr bool     SWAP_RGB_BYTES = true;
static constexpr bool     INVERT_PANEL   = false;
```

- `MAX_SLIDES`: number of sequentially numbered JPEGs.
- `SLIDE_DELAY_MS`: interval between slides in milliseconds.
- `SWAP_RGB_BYTES`: RGB565 byte-order setting; panel-dependent.
- `INVERT_PANEL`: display inversion setting; panel-dependent.

The TFT panel's tab/colour variant and offsets may require adjustment in the `TFT_eSPI` setup.

## Repository structure

```text
esp8266-st7735-desk-frame/
├── README.md
├── DOCUMENTATION.md
├── src/
│   └── ST7735_SD_Slideshow.ino
├── scripts/
│   └── convert_images.sh
├── hardware/
│   ├── photographs/
│   │   ├── esp8266-nodemcu-reference.webp
│   │   ├── 1.8-inch-st7735-tft-reference.webp
│   │   └── spi-microsd-module-reference.webp
│   ├── wiring-diagram/
│   │   ├── connection-map.png
│   │   └── connection-map.svg
│   └── 3d-model/
│       ├── assembly-preview.png
│       ├── assembly.stl
│       └── assembly.scad
└── media/
    ├── README.md
    ├── demonstration.mp4       # To be added
    └── slideshow-preview.gif   # To be added
```

## Troubleshooting notes

| Symptom | Checks |
|---|---|
| `SD.begin()` fails | Check SD CS on D8, 3.3 V supply compatibility, common GND, card seating, and FAT32 format |
| File not found | Confirm filenames, leading zeros, `.jpg` extension, and that files are in the card root |
| JPEG decoder error | Re-encode as baseline JPEG; check 160 × 128 dimensions and `yuvj420p` output |
| Image is cropped or stretched | Re-run the conversion script; it fits the source and pads rather than cropping |
| Colours appear incorrect | Check `SWAP_RGB_BYTES`, panel variant, and TFT_eSPI configuration |
| Display remains blank | Verify TFT power, GND, CS, DC, reset, backlight wiring, and SPI clock/MOSI |
| ESP8266 does not boot reliably | Inspect external loading on boot-strapping pins, especially D8 / GPIO15 |

For the detailed development history, SD-card formatting notes, and command explanations, see [DOCUMENTATION.md](DOCUMENTATION.md).

## Scope and limitations

- This is an **offline local JPEG slideshow**, not a Wi-Fi photo frame.
- The firmware expects sequentially numbered files in the SD-card root.
- The current configuration loops over ten images.
- The integrated SD socket on the TFT module is not used; a separate SD breakout is used.
- The repository does not include the user's personal image collection or SD-card contents.
- Actual assembled-hardware photographs and the demonstration video are still to be added.
- The supplied 3D assembly is illustrative and does not replace an electrical schematic or mechanical CAD verification.

## Safety and verification

- Disconnect USB power before changing wiring or inserting/removing the microSD card.
- Confirm module VCC requirements from the exact board documentation.
- Do not apply 5 V directly to ESP8266 GPIO pins.
- Keep NodeMCU, TFT, and SD module grounds common.
- Verify the physical pin labels and board orientation against the actual modules before powering the circuit.

## License

Add a license file before publishing this repository for reuse. If you intend to permit open-source reuse, choose a license that matches how you want others to use, modify, and distribute the hardware and software.

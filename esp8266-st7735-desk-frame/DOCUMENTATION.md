# Technical Documentation — ESP8266 ST7735 Desk Photo Frame

This document records the hardware configuration, image-processing workflow, SD-card handling, firmware architecture, debugging history and GitHub workflow for the ESP8266 desk photo frame.

## 1. Project objective

Build a small desk photo frame that reads JPEG images from removable microSD storage and renders them on a 1.8-inch ST7735 TFT using an ESP8266 NodeMCU.

The panel is physically 128 × 160 pixels. The firmware rotates it into landscape orientation, giving a 160 × 128 display area. Images are prepared to fit that area without cropping or stretching.

## 2. Final verified platform and result

The final documented implementation is the **ESP8266 NodeMCU + ST7735 + SPI microSD module**.

The development record also shows an attempted move to an ESP32-S3 SuperMini after repeated ESP8266 SD initialization problems. The later troubleshooting returned to a working ESP8266 setup. Do not describe the ESP32-S3 as the final platform for this repository.

The recorded successful result was:
- SD card initialization succeeded.
- Numbered JPEGs were opened from the card.
- `TJpg_Decoder` returned `code: 0` for the tested slides.
- Images appeared on the TFT in landscape orientation.
- Slides advanced at approximately four-second intervals.
- A key physical correction was discovering that the TFT and SD reader modules had not initially been powered from the ESP8266 3.3 V rail with common ground.

The PDF does not establish a complete, independently verified reformatting operation on Linux, Windows and macOS. The recorded card was already mounted by Fedora as `MP3CARD` and was treated as a FAT32 card during the project. The cross-platform formatting section below is therefore a reusable procedure, not a claim that all three operating systems were used during the original build.

## 3. Hardware connections

| Signal | NodeMCU | GPIO | TFT | SD module |
|---|---|---:|---|---|
| Supply | 3V3 | — | VCC / BL according to module | VCC according to module |
| Ground | GND | — | GND | GND |
| SCK | D5 | 14 | SCL / SCK | SCK |
| MOSI | D7 | 13 | SDA / MOSI | MOSI |
| MISO | D6 | 12 | Not used | MISO |
| TFT CS | D2 | 4 | CS | — |
| TFT DC | D1 | 5 | DC / A0 | — |
| TFT reset | D0 | 16 | RST / RES | — |
| SD CS | D8 | 15 | — | CS |

Both peripherals share SPI clock and MOSI. The SD module also uses MISO. Each SPI peripheral has its own chip-select signal.

**Important electrical checks**
- Disconnect USB before moving wires or inserting/removing the microSD card.
- Connect NodeMCU GND, TFT GND and SD-module GND together.
- Verify the module's VCC rating. A bare microSD breakout is not necessarily 5 V tolerant.
- The ESP8266 GPIO interface is 3.3 V logic.
- Ensure the TFT and SD module are actually powered; this was a real omission during the original debugging.
- D8/GPIO15 is an ESP8266 boot-strapping pin. Wiring or external pull-ups on this pin can affect boot behaviour.

## 4. Arduino IDE and libraries

Select:
- Board: `NodeMCU 1.0 (ESP-12E Module)`
- Upload speed: use a stable supported speed (the recorded troubleshooting used 115200 in several tests)
- Serial Monitor: `115200 baud`

Libraries:
- `TFT_eSPI`
- `TJpg_Decoder`
- ESP8266 core-provided `SPI` and `SD`

The TFT_eSPI library requires a matching user setup. The recorded ESP8266 setup used:
- ST7735 driver
- 128 × 160 native dimensions
- TFT CS = GPIO4 / D2
- TFT DC = GPIO5 / D1
- TFT RST = GPIO16 / D0
- TFT MOSI = GPIO13 / D7
- TFT SCLK = GPIO14 / D5

The exact tab setting (GREEN/RED/BLACK tab) depends on the physical panel. If the image has shifted offsets or incorrect colors, check the panel variant and library setup.

## 5. microSD format and filesystem

### Recommended target for this project

Use:
- Partition table: **MBR** (Master Boot Record)
- Filesystem: **FAT32**
- One primary partition covering the card
- A simple root directory containing `001.jpg`, `002.jpg`, …, `010.jpg`

FAT32 was the filesystem assumed by the project's ESP8266 SD workflow. The recorded Fedora card appeared as approximately 1.8 GB and was mounted at `/run/media/nexus/MP3CARD`.

**Formatting erases the selected card.** Confirm the device by capacity/model before formatting. Never guess a Linux device name such as `/dev/sda`; it may be your computer's drive.

### A. Fedora / Linux — graphical method

1. Insert the microSD card into a card reader.
2. Open **Disks** (GNOME Disks). Alternatively, use GParted if installed.
3. Identify the physical microSD device by model and capacity. Do not select your internal NVMe/SSD.
4. Open the disk menu and choose **Format Disk**.
5. Select an MBR/DOS-compatible partitioning scheme if offered.
6. Create one partition using the available space.
7. Format that partition as **FAT32** (sometimes labelled `FAT` for smaller cards).
8. Give it a label such as `MP3CARD`.
9. Wait for formatting to finish, then safely eject/unmount it.

### B. Fedora / Linux — terminal method (destructive)

First identify the card:

```bash
lsblk -o NAME,SIZE,MODEL,TRAN,FSTYPE,MOUNTPOINTS
```

The historical card appeared as `/dev/sda` with partition `/dev/sda1`, mounted at `/run/media/nexus/MP3CARD`. Your device name may be different.

After positively identifying the whole card, substitute the correct device below. The following commands erase the selected device:

```bash
# Replace /dev/sdX with the verified WHOLE microSD device, not a partition.
sudo umount /dev/sdX1 2>/dev/null || true
sudo parted /dev/sdX --script mklabel msdos
sudo parted /dev/sdX --script mkpart primary fat32 1MiB 100%
sudo mkfs.fat -F 32 -n MP3CARD /dev/sdX1
```

If the partition number is not `1`, inspect `lsblk` and use the actual partition. Re-run `lsblk -f` to verify the result. These commands are provided as a general Linux method; the original project log does not show that this formatting sequence was executed.

### C. Windows — File Explorer method

1. Insert the microSD card.
2. Open **File Explorer → This PC**.
3. Identify the removable drive by its capacity. Be absolutely certain it is the card.
4. Right-click the card and choose **Format**.
5. Choose **FAT32** if Windows offers it.
6. Choose a default allocation-unit size and optionally set the volume label to `MP3CARD`.
7. For a normal reformat, leave **Quick Format** selected; it recreates filesystem metadata but does not perform a full media surface test.
8. Click **Start** and confirm the erase warning.
9. Use **Safely Remove Hardware / Eject** before removing the card.

Windows' built-in formatter may not offer FAT32 for larger SDXC cards. Do not silently choose exFAT if the target ESP8266 SD library expects FAT32. Use a reputable SD-card formatter or a suitable FAT32-capable partition utility, and verify the card's filesystem afterward.

### D. macOS — Disk Utility method

1. Insert the microSD card.
2. Open **Disk Utility**.
3. Choose **View → Show All Devices**.
4. Select the physical microSD device by capacity/model, not the internal Mac disk.
5. Click **Erase**.
6. Set **Format** to **MS-DOS (FAT)**.
7. Set **Scheme** to **Master Boot Record**.
8. Set the name to `MP3CARD` if desired.
9. Click **Erase** and wait for completion.
10. Eject the card in Finder or Disk Utility before removing it.

On macOS, **MS-DOS (FAT)** is the Disk Utility label used for FAT formatting; the exact FAT variant can depend on the card size and macOS. Verify the resulting filesystem rather than assuming it is FAT32.

### Cross-platform verification

After formatting, check that the card mounts and that the reported filesystem is FAT32. Then create a small test file, eject safely, reinsert it and confirm the file remains readable. Do not format repeatedly when the existing FAT32 card is already working.

## 6. Preparing images for the TFT

### Source and output folders used in the project

```text
~/Pictures/wallpapers/       # Original high-resolution images; keep unchanged
~/Pictures/tft_160x128/      # Processed images for the landscape display
```

Create the output folder:

```bash
mkdir -p "$HOME/Pictures/tft_160x128"
```

Convert source JPEGs to 160 × 128, preserving the complete image and adding black padding where required:

```bash
for f in "$HOME/Pictures/wallpapers/"*.jpg; do
  [ -e "$f" ] || continue
  base="$(basename "$f")"
  ffmpeg -y -i "$f" \
    -vf "scale=160:128:force_original_aspect_ratio=decrease:flags=lanczos,pad=160:128:(ow-iw)/2:(oh-ih)/2:black,setsar=1" \
    -pix_fmt yuvj420p -q:v 3 \
    "$HOME/Pictures/tft_160x128/$base"
done
```

Check the output:

```bash
file "$HOME/Pictures/tft_160x128/"*.jpg
```

The development log checked for baseline JPEG, 8-bit precision, 160 × 128 dimensions and three components. It also records conversion to `yuvj420p` to avoid decoder incompatibilities encountered during testing.

### Why these FFmpeg options matter

- `-y`: overwrite an existing output file without an interactive prompt.
- `-i "$f"`: select the original image as input.
- `scale=160:128:force_original_aspect_ratio=decrease`: fit the complete image within 160 × 128 without cropping or stretching.
- `flags=lanczos`: use Lanczos resampling for resizing.
- `pad=160:128:...:black`: add black borders to fill the unused display area.
- `setsar=1`: set square sample aspect ratio.
- `-pix_fmt yuvj420p`: request 4:2:0 JPEG pixel format used in the tested workflow.
- `-q:v 3`: set FFmpeg's JPEG quality level (lower values generally mean higher quality/larger files).
- `file`: inspect the resulting file metadata; it does not decode-test the entire image.

The earlier portrait workflow used 128 × 160 and was later replaced by the final landscape 160 × 128 workflow. Keep the dimensions consistent with `tft.setRotation(1)` and the firmware.

### Reusable conversion script

The recorded project used FFmpeg commands in a Fedora Bash terminal, not Python/Pillow. To make that workflow reproducible, this repository includes `scripts/convert_images.sh`.

Run it from the repository root:

```bash
chmod +x scripts/convert_images.sh
./scripts/convert_images.sh
```

By default, it reads JPG/JPEG files from `~/Pictures/wallpapers/` and writes converted files to `~/Pictures/tft_160x128/`. You can override both directories:

```bash
./scripts/convert_images.sh "$HOME/Pictures/wallpapers" "$HOME/Pictures/tft_160x128"
```

The script uses FFmpeg's scale filter with Lanczos resampling, `force_original_aspect_ratio=decrease`, black padding to 160 × 128, square sample aspect ratio, and `yuvj420p` JPEG output. It preserves the complete source image rather than cropping it.

**Why a shell script instead of Python?** The original workflow already used FFmpeg from the terminal. Bash automates the batch loop and FFmpeg performs the image conversion. No Python conversion script is evidenced in the development record, so this repository does not falsely claim that Python was used.

## 7. Numbering and copying images to the card

The sketch expects files in the root directory named exactly:

```text
/001.jpg
/002.jpg
...
/010.jpg
```

Rename or copy the chosen ten processed images to these names. The original work used a card label `MP3CARD`, mounted by Fedora at `/run/media/nexus/MP3CARD`.

Example Fedora copy workflow (adjust the mount path if yours differs):

```bash
lsblk -f
udisksctl mount -b /dev/sdX1
```

Then copy only the first ten images, avoiding the earlier mistake of copying more than 160 files onto a roughly 1.8 GB card:

```bash
i=1
for f in "$HOME/Pictures/tft_160x128/"*.jpg; do
  [ -e "$f" ] || continue
  [ "$i" -gt 10 ] && break
  printf -v out "/run/media/$USER/MP3CARD/%03d.jpg" "$i"
  cp "$f" "$out"
  i=$((i + 1))
done
```

Check the actual mount path with `lsblk -f` or your file manager before running the copy loop. The historical mount path was `/run/media/nexus/MP3CARD`; the command above uses the current Linux username.

Flush writes and unmount:

```bash
sync
udisksctl unmount -b /dev/sdX1
```

Alternatively, if mounted at the historical path:

```bash
sync
sudo umount /run/media/nexus/MP3CARD
```

Only remove the card after the unmount/eject operation completes successfully.

### Meaning of storage commands

- `lsblk`: lists block devices, partitions, sizes and mount points. Use it to identify the card.
- `udisksctl mount -b DEVICE`: asks the desktop storage service to mount a partition.
- `cp`: copies image files to the mounted filesystem.
- `sync`: asks the operating system to flush pending filesystem writes.
- `umount` / `udisksctl unmount`: detaches the filesystem cleanly so it can be removed safely.
- `2>/dev/null`: redirects error output to `/dev/null`.
- `|| true`: makes the shell command return success even if the preceding command failed. Use this only when you understand why a mount may already exist; do not use it to hide an unknown failure.

## 8. Safe USB and SD-card handling sequence

### When preparing the card on a computer

1. Stop the slideshow / disconnect the microcontroller from USB power.
2. Remove the card from the SD module only when the board is powered off.
3. Insert the card into the computer's card reader.
4. Copy the numbered JPEG files.
5. Run `sync` and safely unmount/eject the card.
6. Wait for the operating system to confirm eject/unmount.
7. Remove the card from the computer.

### When returning the card to the hardware

1. Keep the NodeMCU USB cable disconnected.
2. Insert the microSD card fully into the module.
3. Check 3.3 V, GND, SCK, MOSI, MISO and CS wiring.
4. Connect USB to power the NodeMCU.
5. Upload firmware if required.
6. Open Serial Monitor at 115200 baud.

Never remove the microSD card while the firmware is reading it. Never change jumper wires with the board powered.

## 9. Firmware walkthrough

The working sketch is `src/ST7735_SD_Slideshow.ino`.

### Includes

- `Arduino.h`: core Arduino functions and types.
- `SPI.h`: SPI bus interface shared by the display and SD card.
- `SD.h`: FAT filesystem and file access.
- `TFT_eSPI.h`: ST7735 display control and pixel transfer.
- `TJpg_Decoder.h`: JPEG decoding.

### Configuration constants

- `TFT_CS_PIN = D2`: display chip-select.
- `SD_CS_PIN = D8`: SD module chip-select.
- `MAX_SLIDES = 10`: number of sequential files.
- `SLIDE_DELAY_MS = 4000`: slideshow interval, in milliseconds.
- `SWAP_RGB_BYTES`: selects RGB565 byte-order handling.
- `INVERT_PANEL`: toggles display color inversion.

### `tftOutput(...)`

TJpg_Decoder calls this callback with a decoded rectangular block of pixels. The callback sends the block to `tft.pushImage(...)`. It checks whether the block begins outside the display bounds before attempting the transfer.

### `selectSdBus()` and `deselectAllSpi()`

SPI peripherals share bus wires. Chip-select signals determine which peripheral responds. The code selects the SD device for SD operations and sets both chip-select lines inactive when neither should be selected. This is intended to prevent the TFT and SD module from responding to the same SPI transaction.

### `drawSlide(index)`

1. Builds a zero-padded filename such as `/003.jpg`.
2. Opens the file and reads its size.
3. Closes the temporary file handle.
4. Skips missing or zero-byte files.
5. Clears the display.
6. Calls `TJpgDec.drawSdJpg(0, 0, path)` to decode and draw the JPEG.
7. Prints filename, byte count and decoder result to Serial.

### `setup()`

Runs once after reset:
1. Starts Serial at 115200 baud.
2. Configures chip-select pins as outputs and deselects both peripherals.
3. Initializes the TFT.
4. Applies inversion and landscape rotation.
5. Clears the display.
6. Initializes the SD card.
7. Stops in a safe error loop if SD initialization fails.
8. Configures JPEG scale, RGB565 byte swapping and the display callback.

### `loop()`

Uses `millis()` to measure elapsed time without a long blocking `delay()` between slides. It draws the first image immediately, then advances at the configured interval and wraps back to slide 1 after the last slide. `yield()` allows the ESP8266 background tasks to run.

### Serial output interpretation

- `SD card initialized.` means the SD initialization call succeeded.
- `... -> code: 0` means the JPEG decoder returned `JDR_OK` (successful decode).
- A nonzero decoder result indicates a decoding/input problem; investigate the file encoding, file integrity and SPI reads.
- The earlier diagnostic work recorded `code: 8` (`JDR_FMT3`) for incompatible JPEG streams. The final workflow converted images to baseline `yuvj420p` JPEGs and validated the final output.

## 10. Troubleshooting history — what happened and what was learned

This is a condensed chronological record based on the development log. Some intermediate explanations were hypotheses tested during debugging, not proven root causes.

| Symptom / failure | Investigation and correction | Engineering lesson |
|---|---|---|
| `SD.exists()` returned false for files that were expected on the card | Listed the SD root, checked file sizes and tested SD access independently from display drawing | Verify the filesystem view before debugging JPEG decoding |
| `SD.begin()` failed after TFT initialization | Tried changing initialization order, lowering SPI speed, isolating the SD module and checking chip-select states | Isolate subsystems and change one variable at a time |
| ESP8266 SD initialization still failed with TFT disconnected | Checked D8/GPIO15 boot-strapping behaviour, CS wiring, card/module compatibility and power | ESP8266 boot pins and external loads can affect startup |
| Repeated failures and confusing Serial output | Replaced fragmented pasted snippets with one complete sketch and added an `sdReady` guard in diagnostic iterations | Keep one `setup()` and one `loop()`; guard code after failed initialization |
| SD file open/decoder errors | Printed directory entries and file sizes; checked that the expected path existed | Separate file-access failure from image-decoder failure |
| `code: 8` and blank display | Checked JPEG dimensions/encoding and converted images to baseline `yuvj420p` | Embedded decoders may support a narrower JPEG subset than desktop viewers |
| `No option name near 'lanczos'` in FFmpeg | Moved the Lanczos flag into the scale filter as `flags=lanczos` / the documented `sws_flags` form | FFmpeg filter options have specific syntax and placement |
| Images were cropped or stretched | Changed from crop/fill to aspect-ratio-preserving fit plus black padding | Preserve image geometry rather than forcing source aspect ratio |
| `No space left on device` while copying | The copy loop attempted to copy more than 160 images to a card reported at about 1.8 GB; limited the transfer to ten numbered slides | Match data volume to storage capacity and firmware requirements |
| `umount: no mount point specified` | The partition was no longer mounted after the failed copy or had already been unmounted | Check mount state before unmounting; do not assume earlier commands succeeded |
| Washed-out, inverted or swapped colors | Tested RGB565 byte swapping, panel inversion and ST7735 tab/RGB setup | Color output depends on both pixel byte order and panel configuration |
| TFT and SD initially did not work together | Discovered that power had not been connected from the ESP8266 to the TFT and SD reader; corrected 3.3 V and common ground | Check power and ground before assuming a software/SPI defect |

### Platform change documented

After the ESP8266 board repeatedly failed SD initialization, the work explored an ESP32-S3 SuperMini pin map and TFT_eSPI setup. This was a troubleshooting branch, not the final repository target. The final documented success message and working slideshow belong to the ESP8266 build.

## 11. GitHub repository setup and upload (Fedora)

### Files to keep in Git

```text
esp8266-st7735-desk-frame/
├── README.md
├── DOCUMENTATION.md
├── .gitignore
├── scripts/
│   └── convert_images.sh
└── src/
    └── ST7735_SD_Slideshow.ino
```

Do upload:
- `README.md`
- `DOCUMENTATION.md`
- `src/ST7735_SD_Slideshow.ino`
- `.gitignore`

Do not upload:
- Your entire personal wallpaper folder
- Temporary converted image batches
- SD-card contents
- Arduino build output, object files or binaries
- Private credentials or unrelated personal files

### Create the project directory

```bash
mkdir -p "$HOME/Projects/esp8266-st7735-desk-frame/src"
cd "$HOME/Projects/esp8266-st7735-desk-frame"
```

Save the three project files in this directory and the sketch inside `src/`.

### Initialize Git and commit

```bash
git init
git branch -M main
git add README.md DOCUMENTATION.md .gitignore src/ST7735_SD_Slideshow.ino
git status
git commit -m "Add ESP8266 ST7735 SD photo frame and build documentation"
```

`git status` lets you inspect exactly what is staged before committing.

### Create the remote repository

1. Sign in to GitHub.
2. Create a new repository named `esp8266-st7735-desk-frame`.
3. Choose Public if you want it visible in your portfolio, or Private if you want to restrict access.
4. Do not initialize it with a README if you have already created the local README.
5. Copy the repository's HTTPS URL.

Then connect and push (replace the URL with the one shown by GitHub):

```bash
git remote add origin https://github.com/YOUR-USERNAME/esp8266-st7735-desk-frame.git
git push -u origin main
```

The historical project notes contained this intended remote:
`https://github.com/urjadoshi2024etc-creator/esp8266-st7735-desk-frame.git`

Use it only if that is the GitHub account/repository you intend to publish to.

### Verify the upload

```bash
git remote -v
git status
git log --oneline -1
```

Expected:
- `origin` points to the intended GitHub repository.
- `git status` reports a clean working tree.
- The GitHub page shows `README.md`, `DOCUMENTATION.md`, `.gitignore` and `src/ST7735_SD_Slideshow.ino`.

For future changes:

```bash
git add README.md DOCUMENTATION.md src/ST7735_SD_Slideshow.ino
git commit -m "Describe the change"
git push
```

## 12. Evidence to add to the repository

For a stronger engineering portfolio, add your own photographs/screenshots:
- Final assembled NodeMCU + TFT + SD wiring
- Display showing a successfully rendered image
- Serial Monitor showing `SD card initialized.` and `code: 0`
- Arduino IDE board and library configuration
- A concise before/after troubleshooting photo if available

Use an `assets/` folder for a small number of project-specific images. Do not commit personal wallpaper collections.

## 13. Future improvements

- Scan the SD root automatically instead of hard-coding `MAX_SLIDES`.
- Add physical next/previous and pause controls.
- Add a startup diagnostic screen and clearer SD/JPEG error states.
- Add a simple enclosure and cable strain relief.
- Measure current consumption and document the power budget.
- Consider a more robust SD-card interface and display update architecture for a future revision.

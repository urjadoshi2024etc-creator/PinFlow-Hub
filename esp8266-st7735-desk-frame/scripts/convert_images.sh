#!/usr/bin/env bash
# Convert source wallpapers into ST7735-compatible 160x128 baseline JPEGs.
# Requires: ffmpeg
#
# Usage:
#   ./scripts/convert_images.sh
#   ./scripts/convert_images.sh "$HOME/Pictures/wallpapers" "$HOME/Pictures/tft_160x128"

set -euo pipefail

INPUT_DIR="${1:-$HOME/Pictures/wallpapers}"
OUTPUT_DIR="${2:-$HOME/Pictures/tft_160x128}"

if ! command -v ffmpeg >/dev/null 2>&1; then
    echo "Error: ffmpeg is not installed. Install it using your Linux distribution's package manager."
    exit 1
fi

if [[ ! -d "$INPUT_DIR" ]]; then
    echo "Error: input directory does not exist: $INPUT_DIR"
    exit 1
fi

mkdir -p "$OUTPUT_DIR"

shopt -s nullglob nocaseglob
files=("$INPUT_DIR"/*.jpg "$INPUT_DIR"/*.jpeg)

if (( ${#files[@]} == 0 )); then
    echo "No JPG/JPEG images found in: $INPUT_DIR"
    exit 0
fi

for input in "${files[@]}"; do
    filename="$(basename "$input")"
    output="$OUTPUT_DIR/${filename%.*}.jpg"

    echo "Converting: $filename"

    ffmpeg -hide_banner -loglevel error -y \
        -i "$input" \
        -vf "scale=160:128:force_original_aspect_ratio=decrease:flags=lanczos,pad=160:128:(ow-iw)/2:(oh-ih)/2:black,setsar=1" \
        -pix_fmt yuvj420p \
        -q:v 3 \
        -frames:v 1 \
        "$output"

    echo "Created: $output"
done

echo
echo "Conversion complete."
echo "Checking output image properties:"
file "$OUTPUT_DIR"/*.jpg

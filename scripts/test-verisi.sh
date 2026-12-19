#!/usr/bin/env bash
# Yalnız tests/fixtures içindeki sentetik denetim verilerini yeniden üretir.
set -eu
cd "$(dirname "$0")/../tests/fixtures"
mkdir -p images
for image in red.png green.png blue.jpg; do
  ffmpeg -nostdin -loglevel error -y -f lavfi -i "color=c=${image%.*}:s=16x12" \
    -frames:v 1 -threads 1 "images/$image"
done

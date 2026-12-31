#!/bin/bash
set -e
d=$(mktemp -d)/icon.iconset; mkdir "$d"
for s in 16 32 128 256 512; do sips -z $s $s "$1" --out "$d/icon_${s}x${s}.png" >/dev/null; sips -z $((s*2)) $((s*2)) "$1" --out "$d/icon_${s}x${s}@2x.png" >/dev/null; done
iconutil -c icns "$d" -o "$2"

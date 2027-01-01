#!/bin/bash
# appimage.sh <program> <output.AppImage>
set -e
here=$(cd "$(dirname "$0")" && pwd); d=$(mktemp -d)/AppDir; mkdir -p "$d/usr/bin" "$d/usr/share/licenses"
install -m755 "$1" "$d/usr/bin/hoboken-engine"; strip "$d/usr/bin/hoboken-engine"
cp "$here/hoboken-engine.desktop" "$d/"; cp "$here/recomplauncher.json" "$d/"; cp "$here/icon.png" "$d/hoboken-engine.png"; cp "$here/../LICENSE" "$here/../THIRD-PARTY.txt" "$d/usr/share/licenses/"
printf '#!/bin/sh\nexec "${0%%/*}/usr/bin/hoboken-engine" "$@"\n' > "$d/AppRun"; chmod +x "$d/AppRun"
tool=$(mktemp -d)/appimagetool; curl -fsSL -o "$tool" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; chmod +x "$tool"
ARCH=x86_64 "$tool" --appimage-extract-and-run --no-appstream "$d" "$2"

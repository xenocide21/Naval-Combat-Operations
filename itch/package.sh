#!/bin/sh
# Builds the itch.io downloads: the game's ROM with NetCart Desktop, for
# Windows (zip) and Linux (tar.gz).
#   itch/package.sh <NetCart Desktop win-unpacked dir> <linux-unpacked dir> [out dir]
# The two dirs are electron-builder's output in N64-NetCart's desktop/dist
# (npx electron-builder --win zip --linux tar.gz --x64).
set -eu
WIN="$1"; LIN="$2"; OUT="${3:-itch/out}"
here="$(cd "$(dirname "$0")" && pwd)"; root="$(dirname "$here")"
VER="alpha-0.10"
NAME="NavalCombatOperations-$VER"
rm -rf "$OUT/stage"; mkdir -p "$OUT/stage"
common() {   # $1: folder to fill
  cp "$root/builds/NavalCombatOperations.z64" "$root/MANUAL.md" "$1/"
  cp "$here/README.txt" "$1/README.txt"
}
w="$OUT/stage/$NAME-windows"; mkdir -p "$w"
cp -r "$WIN" "$w/NetCart Desktop"; common "$w"
cp "$here/play.bat" "$w/Play Naval Combat Operations.bat"
# Windows readers expect CRLF in a .txt
sed -i 's/$/\r/' "$w/README.txt"
l="$OUT/stage/$NAME-linux"; mkdir -p "$l"
cp -r "$LIN" "$l/netcart-desktop"; common "$l"
cp "$here/play.sh" "$l/play.sh"; chmod +x "$l/play.sh" "$l/netcart-desktop/netcart-desktop"
rm -f "$OUT/$NAME-windows.zip" "$OUT/$NAME-linux.tar.gz"
(cd "$OUT/stage" && zip -qr -9 "../$NAME-windows.zip" "$NAME-windows" && tar -czf "../$NAME-linux.tar.gz" "$NAME-linux")
rm -rf "$OUT/stage"
ls -la "$OUT"

#!/bin/sh
# Builds the itch.io downloads: the game's ROM with NetCart Desktop, for
# Windows (zip), Linux (tar.gz) and Intel Macs (zip).
#   itch/package.sh <NetCart Desktop win-unpacked dir> <linux-unpacked dir> <NetCart Desktop.app> [out dir]
# The first two are electron-builder's output in N64-NetCart's desktop/dist
# (npx electron-builder --win zip --linux tar.gz --x64), or a release's
# NetCart-Desktop-<version>-win.zip and -linux-x64.tar.gz, unpacked;
# the app is from its -mac-intel.zip. Used for alpha 0.10.1: 0.5.0 (Windows, Linux) and 0.5.1 (Mac).
set -eu
WIN="$1"; LIN="$2"; MAC="$3"; OUT="${4:-itch/out}"
here="$(cd "$(dirname "$0")" && pwd)"; root="$(dirname "$here")"
VER="alpha-0.10.1"
NAME="NavalCombatOperations-$VER"
rm -rf "$OUT/stage"; mkdir -p "$OUT/stage"
common() {   # $1: folder to fill
  cp "$root/builds/NavalCombatOperations.z64" "$1/"
  cp "$root/manual/NavalCombatOperations-Manual.pdf" "$1/Manual.pdf"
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
# The app is signed as it is, links and all: nothing in it may change, or macOS
# calls it damaged. No starter script: macOS would block that too, and the app
# remembers the ROM.
m="$OUT/stage/$NAME-mac-intel"; mkdir -p "$m"
cp -a "$MAC" "$m/NetCart Desktop.app"; common "$m"
rm -f "$OUT/$NAME-windows.zip" "$OUT/$NAME-linux.tar.gz" "$OUT/$NAME-mac-intel.zip"
(cd "$OUT/stage" && zip -qry "../$NAME-mac-intel.zip" "$NAME-mac-intel") &
(cd "$OUT/stage" && zip -qr "../$NAME-windows.zip" "$NAME-windows") &
(cd "$OUT/stage" && tar -czf "../$NAME-linux.tar.gz" "$NAME-linux") &
wait
rm -rf "$OUT/stage"
cp "$root/builds/NavalCombatOperations.z64" "$OUT/"
cp "$root/manual/NavalCombatOperations-Manual.pdf" "$OUT/Naval Combat Operations - Players Manual.pdf"
ls -la "$OUT"

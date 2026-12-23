#!/bin/sh
# Starts Naval Combat Operations in NetCart Desktop.
# --no-sandbox: Ubuntu 24.04+ blocks Chromium's sandbox for apps outside the
# package manager; the app loads only its own files and your ROMs.
here="$(cd "$(dirname "$0")" && pwd)"
exec "$here/netcart-desktop/netcart-desktop" --no-sandbox "$here/NavalCombatOperations.z64" "$@"

#!/usr/bin/env bash
# CCXBot · descarga las tipografías de sus repos oficiales y regenera main/fonts/*.c (REQ-SIS-14).
# Los TTF no se versionan: se descargan en un directorio temporal. Licencias: main/fonts/*-OFL.txt
set -euo pipefail
cd "$(dirname "$0")/.."
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# IBM Plex Sans (IBM, SIL OFL 1.1)
curl -fsSL -o "$TMP/IBMPlexSans-Regular.ttf" \
  https://raw.githubusercontent.com/IBM/plex/master/packages/plex-sans/fonts/complete/ttf/IBMPlexSans-Regular.ttf
# Space Grotesk (Florian Karsten, SIL OFL 1.1)
curl -fsSL -o "$TMP/SpaceGrotesk-Medium.ttf" \
  https://raw.githubusercontent.com/floriankarsten/space-grotesk/master/fonts/ttf/static/SpaceGrotesk-Medium.ttf

python3 tools/fontgen.py "$TMP" main/fonts

#!/bin/bash
# Packs the finished mod (run build.sh first).
# PRISM=<folder of the unpacked prism-windows-x64.zip, version 0.18.4>  DEST=<folder for the ZIP, default: dist>
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
: "${PRISM:?Please set PRISM to the unpacked Prism release (https://github.com/ethindp/prism)}"
DEST="${DEST:-$ROOT/dist}"; mkdir -p "$DEST"; DEST="$(cd "$DEST" && pwd)"
V=$(grep -o 'MOD_VERSION "[^"]*"' "$ROOT/src/dll/mod.h" | cut -d'"' -f2)
grep -a -q "$V" "$ROOT/out/xinput1_3.dll" || { echo "out/xinput1_3.dll is not version $V, run build.sh"; exit 1; }
P="$ROOT/pkg"; rm -rf "$P"; mkdir -p "$P/DDAccess/licenses/prism"
crlf() { sed 's/\r$//; s/$/\r/' "$1"; }
cp "$ROOT/out/xinput1_3.dll" "$P/"
cp "$ROOT/out/DDAccessSpeech.exe" "$ROOT/out/DDAccessSpeech64.exe" "$PRISM/dynamic/release/bin/prism.dll" "$P/DDAccess/"
cp -r "$PRISM/LICENSES" "$PRISM/NOTICE" "$P/DDAccess/licenses/prism/"
crlf "$ROOT/dist_src/DDAccess_README.txt" | sed '1s/^/\xef\xbb\xbf/' > "$P/DDAccess_README.txt"
crlf "$ROOT/dist_src/DDAccess_Daten_sammeln.bat" > "$P/DDAccess_Daten_sammeln.bat"
crlf "$ROOT/LICENSE" > "$P/DDAccess/LICENSE.txt"
crlf "$ROOT/THIRD_PARTY_NOTICES.md" > "$P/DDAccess/THIRD_PARTY_NOTICES.txt"
rm -f "$DEST/DDAccess_$V.zip"
(cd "$P" && zip -qr9 "$DEST/DDAccess_$V.zip" .)
echo "$DEST/DDAccess_$V.zip"

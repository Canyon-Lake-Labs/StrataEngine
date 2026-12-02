#!/bin/sh
# SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
# Package a portable Win64 folder from a MinGW cross-build.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT="$ROOT/dist/windows/StrataEngine-0.3.10"
rm -rf "$OUT"
mkdir -p "$OUT"
cp "$ROOT/build-win/StrataEditor.exe" "$ROOT/build-win/StrataPlayer.exe" "$ROOT/build-win/StrataHub.exe" "$OUT/"
cp "$ROOT/dist/windows/libgcc_s_seh-1.dll" "$ROOT/dist/windows/libstdc++-6.dll" \
   "$ROOT/dist/windows/libwinpthread-1.dll" "$OUT/"
cp -a "$ROOT/Templates" "$ROOT/Resources" "$OUT/"
cp "$ROOT/README.md" "$ROOT/LICENSE" "$ROOT/LICENSE-NOTICES.md" "$ROOT/NOTICE.md" \
   "$ROOT/TRADEMARK.md" "$ROOT/THIRD-PARTY-LICENSES.md" "$ROOT/COPYRIGHT.md" "$OUT/"
cat > "$OUT/StrataEditor.bat" <<'BAT'
@echo off
cd /d "%~dp0"
start "" StrataEditor.exe %*
BAT
cat > "$OUT/StrataPlayer.bat" <<'BAT'
@echo off
cd /d "%~dp0"
StrataPlayer.exe %*
BAT
cat > "$OUT/StrataHub.bat" <<'BAT'
@echo off
cd /d "%~dp0"
start "" StrataHub.exe %*
BAT
# Zip if available; otherwise leave the portable folder.
if command -v zip >/dev/null 2>&1; then
    (cd "$ROOT/dist/windows" && zip -qr "StrataEngine-0.3.10-win64.zip" "StrataEngine-0.3.10")
    echo "Packaged: $ROOT/dist/windows/StrataEngine-0.3.10-win64.zip"
else
    echo "dist folder: $OUT"
fi

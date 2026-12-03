#!/bin/sh
# SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
# Package a portable Linux build from build-make/ (run after a successful build).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT="$ROOT/dist/linux/StrataEngine-0.3.13"
rm -rf "$OUT"
mkdir -p "$OUT"
cp "$ROOT/build-make/StrataEditor" "$ROOT/build-make/StrataPlayer" "$ROOT/build-make/StrataHub" "$OUT/"
cp "$ROOT/build-make/StrataLauncher" "$ROOT/build-make/libStrataGame.so" "$OUT/" 2>/dev/null || true
cp -a "$ROOT/Templates" "$ROOT/Resources" "$OUT/"
cp "$ROOT/README.md" "$ROOT/LICENSE" "$ROOT/LICENSE-NOTICES.md" \
   "$ROOT/THIRD-PARTY-LICENSES.md" "$ROOT/COPYRIGHT.md" "$ROOT/NOTICE.md" "$ROOT/TRADEMARK.md" "$OUT/"
cp -a "$ROOT/docs" "$OUT/"
cat > "$OUT/StrataEditor.sh" <<'SH'
#!/bin/sh
cd "$(dirname "$0")" || exit 1
exec ./StrataEditor "$@"
SH
cat > "$OUT/StrataHub.sh" <<'SH'
#!/bin/sh
cd "$(dirname "$0")" || exit 1
exec ./StrataHub "$@"
SH
chmod +x "$OUT/StrataEditor.sh" "$OUT/StrataHub.sh" "$OUT/StrataEditor" "$OUT/StrataHub" "$OUT/StrataPlayer"
tar -C "$ROOT/dist/linux" -czf "$ROOT/dist/linux/StrataEngine-0.3.13-linux-x86_64.tar.gz" "StrataEngine-0.3.13"
echo "Packaged: $ROOT/dist/linux/StrataEngine-0.3.13-linux-x86_64.tar.gz"

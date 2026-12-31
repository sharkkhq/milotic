#!/bin/sh
# tools/vendor-style.sh — Vendor a pinned Jirachi release artifact into Milotic.
#
# Usage:
#   tools/vendor-style.sh /path/to/jirachi/dist/jirachi-<version>
#
# Copies system.css, manifest.json, and NOTICE into styles/, verifies SHA-256
# checksums across all required files, and avoids submodules or network fetches.
set -eu

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 <path-to-jirachi-dist-dir>" >&2
    exit 2
fi

SRC_DIR="$1"
ROOT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

for f in system.css manifest.json NOTICE checksums.sha256; do
    if [ ! -f "$SRC_DIR/$f" ]; then
        echo "[FAIL] missing required artifact file: $SRC_DIR/$f" >&2
        exit 1
    fi
done

for req in system.css manifest.json NOTICE; do
    if ! grep -Eq "^[0-9a-f]{64}  ${req}\$" "$SRC_DIR/checksums.sha256"; then
        echo "[FAIL] checksums.sha256 missing required entry: $req" >&2
        exit 1
    fi
done

if command -v sha256sum >/dev/null 2>&1; then
    (cd "$SRC_DIR" && sha256sum -c checksums.sha256 >/dev/null)
elif command -v shasum >/dev/null 2>&1; then
    (cd "$SRC_DIR" && shasum -a 256 -c checksums.sha256 >/dev/null)
else
    echo "[FAIL] neither sha256sum nor shasum found" >&2
    exit 1
fi

cp "$SRC_DIR/system.css" "$ROOT_DIR/styles/system.css"
cp "$SRC_DIR/manifest.json" "$ROOT_DIR/styles/JIRACHI_MANIFEST.json"
cp "$SRC_DIR/NOTICE" "$ROOT_DIR/styles/JIRACHI_NOTICE"

echo "[OK] Vendored Jirachi release from $SRC_DIR into $ROOT_DIR/styles/"
echo "     Next: run 'make lib test verify-baseline' to verify unchanged frames."

#!/usr/bin/env bash
# Build & package script for Forgram Desktop on Linux (x86_64) via Docker.
# Usage:
#   TDESKTOP_API_ID=12345 TDESKTOP_API_HASH=your_hash ./docs/forgram/build_linux.sh
set -euo pipefail

if [ -z "${TDESKTOP_API_ID:-}" ] || [ -z "${TDESKTOP_API_HASH:-}" ]; then
  echo "ERROR: Please set TDESKTOP_API_ID and TDESKTOP_API_HASH environment variables."
  echo "Get your own API credentials at https://my.telegram.org"
  exit 1
fi

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VERSION="${FORGRAM_VERSION:-0.2.0}"
OUT_STAGE="$REPO_ROOT/out/Forgram_Linux_Release"
ARCHIVE="$REPO_ROOT/out/Forgram-v${VERSION}-linux-x64.tar.gz"
cd "$REPO_ROOT"

echo "=== Building Forgram Linux (x86_64) via Docker ==="
docker build -t forgram:centos_env Telegram/build/docker/centos_env

docker run --rm \
  -v "$REPO_ROOT:/usr/src/tdesktop" \
  -e "TDESKTOP_API_ID=$TDESKTOP_API_ID" \
  -e "TDESKTOP_API_HASH=$TDESKTOP_API_HASH" \
  forgram:centos_env \
  bash -c "
    cd /usr/src/tdesktop &&
    ./Telegram/configure.sh -D TDESKTOP_API_ID=\$TDESKTOP_API_ID -D TDESKTOP_API_HASH=\$TDESKTOP_API_HASH &&
    cmake --build out --config Release --target Telegram -- -j\$(nproc)
  "

echo "=== Packaging Forgram Linux release ==="
rm -rf "$OUT_STAGE"
mkdir -p "$OUT_STAGE"
cp "$REPO_ROOT/out/Release/Telegram" "$OUT_STAGE/Forgram"
chmod +x "$OUT_STAGE/Forgram"
cp -r "$REPO_ROOT/Telegram/Resources/art/forgram_icons" "$OUT_STAGE/"
cp -r "$REPO_ROOT/Telegram/Resources/art/forgram_wallpapers" "$OUT_STAGE/"
cp -r "$REPO_ROOT/Telegram/Resources/art/forgram_themes" "$OUT_STAGE/"
cp "$REPO_ROOT/Telegram/Resources/art/forgram_icons/forest_256.png" "$OUT_STAGE/forgram.png"
cp "$REPO_ROOT/docs/forgram/forgram.desktop" "$OUT_STAGE/forgram.desktop"

tar -czf "$ARCHIVE" -C "$REPO_ROOT/out" "Forgram_Linux_Release"
echo "=== Done! Archive: $ARCHIVE ==="

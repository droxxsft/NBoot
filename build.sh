#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

echo "[NBoot] Building x86_64 UEFI application..."

if ! command -v make >/dev/null 2>&1; then
    echo "[NBoot] Error: make is not installed." >&2
    exit 1
fi

if ! command -v gcc >/dev/null 2>&1; then
    echo "[NBoot] Error: gcc is not installed." >&2
    exit 1
fi

if [[ ! -f /usr/include/efi/efi.h ]]; then
    echo "[NBoot] Error: GNU-EFI headers were not found." >&2
    echo "[NBoot] Install the GNU-EFI development package for your distribution." >&2
    exit 1
fi

make clean
make

APP="$PROJECT_DIR/build/nbootx64.efi"
FALLBACK="$PROJECT_DIR/build/EFI/BOOT/BOOTX64.EFI"

if [[ ! -s "$APP" || ! -s "$FALLBACK" ]]; then
    echo "[NBoot] Error: expected EFI output was not created." >&2
    exit 1
fi

if ! cmp -s "$APP" "$FALLBACK"; then
    echo "[NBoot] Error: BOOTX64.EFI does not match nbootx64.efi." >&2
    exit 1
fi

echo
echo "[NBoot] Build completed successfully."
echo "[NBoot] Application: $APP"
echo "[NBoot] Removable-media path: $FALLBACK"
echo "[NBoot] Place vmlinuz and initrd.img beside BOOTX64.EFI in EFI/BOOT."

#!/usr/bin/env bash
set -euo pipefail
# MSYS2's own POSIX make/tools plus native Windows ARM cross compiler.
# This runs in MSYS2 Bash, NOT WSL or Git Bash.
export PATH=/ucrt64/bin:/usr/bin
export PYTHONDONTWRITEBYTECODE=1
root="$(cd "$(dirname "$0")/.." && pwd -P)"
arm_bin=""
install=0
forward=()
while (($#)); do
    case "$1" in
        --arm-bin) arm_bin="$(cygpath -u "$2")"; shift 2 ;;
        --install-dependencies) install=1; shift ;;
        --jobs|--video-mode) forward+=("$1" "$2"); shift 2 ;;
        --check|--clean) forward+=("$1"); shift ;;
        *) printf 'Unknown build option: %s\n' "$1" >&2; exit 2 ;;
    esac
done
if [[ -n "$arm_bin" ]]; then
    export PATH="$arm_bin:$PATH"
fi
if ((install)); then
    packages=(make git python curl)
    if ! command -v arm-none-eabi-g++ >/dev/null; then
        packages+=(mingw-w64-ucrt-x86_64-arm-none-eabi-binutils
                   mingw-w64-ucrt-x86_64-arm-none-eabi-gcc
                   mingw-w64-ucrt-x86_64-arm-none-eabi-newlib)
    fi
    # No database-only refresh (-Sy), and never silently update the MSYS2 system.
    # The user must have completed the documented full pacman -Syu first.
    pacman -S --needed --noconfirm "${packages[@]}"
fi
for cmd in git make python3 curl arm-none-eabi-gcc arm-none-eabi-g++ arm-none-eabi-ar arm-none-eabi-objcopy arm-none-eabi-objdump arm-none-eabi-ld arm-none-eabi-as arm-none-eabi-nm arm-none-eabi-size; do
    if ! command -v "$cmd" >/dev/null; then
        printf 'Missing %s. Run Build-Pi.ps1 -InstallDependencies after updating MSYS2, or supply -ArmToolchainBin.\n' "$cmd" >&2
        exit 1
    fi
done
# Run the Python orchestration with MSYS2's Python, even if a Windows Python
# is present in the ARM toolchain directory.
exec /usr/bin/python3 "$root/tools/build_pi.py" "${forward[@]}"

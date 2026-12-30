#!/usr/bin/env bash
set -euo pipefail

TOP="${1:-$(pwd)}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
S2_PATCHES="${2:-/tmp/galaxys2-patches}"

if [ ! -d "${S2_PATCHES}/.git" ]; then
    git clone --depth 1 https://github.com/rINanDO/galaxys2-patches.git "${S2_PATCHES}"
fi

echo "==> Applying upstream legacy Linux 3.x/4.x Android 17 patches (rINanDO/galaxys2-patches)"
bash "${S2_PATCHES}/LOS-24.0/apply.sh" "${TOP}"

echo "==> Applying grandppltedx (MT6737T) source patches"
python3 "${SCRIPT_DIR}/apply_grandppltedx_patches.py" "${TOP}"

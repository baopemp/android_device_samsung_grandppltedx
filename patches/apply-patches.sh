#!/usr/bin/env bash
set -euo pipefail

TOP="${1:-$(pwd)}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
S2_PATCHES="${2:-/tmp/galaxys2-patches}"

if [ ! -d "${S2_PATCHES}/.git" ]; then
    git clone --depth 1 https://github.com/rINanDO/galaxys2-patches.git "${S2_PATCHES}"
fi

# Ensure cts/libs/json (host jsonlib for protologtool) exists when platform/cts is trimmed
if [ ! -f "${TOP}/cts/libs/json/Android.bp" ]; then
    echo "==> Fetching minimal cts/libs/json for host protologtool"
    rm -rf /tmp/cts_json_sparse
    git clone --depth=1 --filter=blob:none --sparse https://android.googlesource.com/platform/cts /tmp/cts_json_sparse
    git -C /tmp/cts_json_sparse sparse-checkout set libs/json
    mkdir -p "${TOP}/cts/libs/json"
    cp -a /tmp/cts_json_sparse/libs/json/Android.bp /tmp/cts_json_sparse/libs/json/src "${TOP}/cts/libs/json/"
    rm -rf /tmp/cts_json_sparse
fi

# Ensure Samsung RIL 1.4 sources (hardware/samsung/ril) exist for native rild + libril compilation
if [ ! -f "${TOP}/hardware/samsung/ril/libril/Android.bp" ]; then
    echo "==> Fetching Samsung RIL 1.4 sources into hardware/samsung/ril"
    rm -rf /tmp/hw_samsung_ril
    git clone --depth=1 -b lineage-24.0-exynos4 https://github.com/rINanDO/android_hardware_samsung.git /tmp/hw_samsung_ril
    mkdir -p "${TOP}/hardware/samsung"
    rm -rf "${TOP}/hardware/samsung/ril"
    cp -a /tmp/hw_samsung_ril/ril "${TOP}/hardware/samsung/ril"
    rm -rf /tmp/hw_samsung_ril
fi

# Stage Samsung RIL 1.4 header scoped strictly to hardware/samsung/ril (avoids global TARGET_SPECIFIC_HEADER_PATH cache invalidation)
if [ -f "${SCRIPT_DIR}/../include/telephony/ril.h" ] && [ -d "${TOP}/hardware/samsung/ril/include" ]; then
    mkdir -p "${TOP}/hardware/samsung/ril/include/telephony"
    cp -f "${SCRIPT_DIR}/../include/telephony/ril.h" "${TOP}/hardware/samsung/ril/include/telephony/ril.h"
fi

echo "==> Applying upstream legacy Linux 3.x/4.x Android 17 patches (rINanDO/galaxys2-patches)"
bash "${S2_PATCHES}/LOS-24.0/apply.sh" "${TOP}"

echo "==> Applying grandppltedx (MT6737T) source patches"
python3 "${SCRIPT_DIR}/apply_grandppltedx_patches.py" "${TOP}"

echo "==> Applying Android 17 Camera2 LEGACY framework patch"
python3 "${SCRIPT_DIR}/../tools/apply_framework_patches.py" "${TOP}"

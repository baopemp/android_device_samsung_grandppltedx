#!/usr/bin/env bash
set -euo pipefail

MY_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ANDROID_ROOT="$(cd "${MY_DIR}/../../.." && pwd)"
VENDOR_DIR="${ANDROID_ROOT}/vendor/samsung/grandppltedx"
PROP_DIR="${VENDOR_DIR}/proprietary"
SRC="${1:-adb}"

mkdir -p "${PROP_DIR}"

pull_file() {
    local rel="$1"
    local dst="${PROP_DIR}/${rel}"
    mkdir -p "$(dirname "${dst}")"
    if [ "${SRC}" = "adb" ]; then
        adb pull "/${rel}" "${dst}" >/dev/null
    else
        cp -a "${SRC}/${rel}" "${dst}"
    fi
}

COPY_ENTRIES=()
while IFS= read -r line; do
    line="${line%%#*}"
    line="$(echo "${line}" | xargs)"
    [ -z "${line}" ] && continue
    pull_file "${line}"
    case "${line}" in
        system/priv-app/PhhIms/PhhIms.apk|system/product/app/OpenCamera/OpenCamera.apk)
            ;;
        vendor/*)
            COPY_ENTRIES+=("    vendor/samsung/grandppltedx/proprietary/${line}:\$(TARGET_COPY_OUT_VENDOR)/${line#vendor/}")
            ;;
        system/*)
            COPY_ENTRIES+=("    vendor/samsung/grandppltedx/proprietary/${line}:\$(TARGET_COPY_OUT_SYSTEM)/${line#system/}")
            ;;
        *)
            COPY_ENTRIES+=("    vendor/samsung/grandppltedx/proprietary/${line}:${line}")
            ;;
    esac
done < "${MY_DIR}/proprietary-files.txt"

cat > "${VENDOR_DIR}/Android.bp" <<'EOF'
android_app_import {
    name: "PhhIms",
    apk: "proprietary/system/priv-app/PhhIms/PhhIms.apk",
    certificate: "platform",
    privileged: true,
    dex_preopt: {
        enabled: false,
    },
}

android_app_import {
    name: "OpenCamera",
    apk: "proprietary/system/product/app/OpenCamera/OpenCamera.apk",
    presigned: true,
    product_specific: true,
    dex_preopt: {
        enabled: false,
    },
}
EOF

{
    echo "PRODUCT_COPY_FILES += \\"
    for i in "${!COPY_ENTRIES[@]}"; do
        if [ "${i}" -lt "$((${#COPY_ENTRIES[@]} - 1))" ]; then
            echo "${COPY_ENTRIES[$i]} \\"
        else
            echo "${COPY_ENTRIES[$i]}"
        fi
    done
} > "${VENDOR_DIR}/grandppltedx-vendor.mk"

echo "Generated ${VENDOR_DIR}/grandppltedx-vendor.mk (${#COPY_ENTRIES[@]} blobs) and Android.bp"

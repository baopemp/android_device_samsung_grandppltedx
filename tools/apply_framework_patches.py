import os
import sys


def patch_capture_result_extras(root: str) -> str:
    path = os.path.join(
        root,
        "frameworks/base/core/java/android/hardware/camera2/impl/CaptureResultExtras.java",
    )
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()

    old_field = "    private MultiResConcurrentReadersStartInfo[] multiResConcurrentReadersStartInfo;"
    new_field = "    private MultiResConcurrentReadersStartInfo[] multiResConcurrentReadersStartInfo =\n            new MultiResConcurrentReadersStartInfo[0];"

    old_getter = (
        "    public MultiResConcurrentReadersStartInfo[] getMultiResConcurrentReadersStartInfo() {\n"
        "        return multiResConcurrentReadersStartInfo;\n"
        "    }"
    )
    new_getter = (
        "    public MultiResConcurrentReadersStartInfo[] getMultiResConcurrentReadersStartInfo() {\n"
        "        return multiResConcurrentReadersStartInfo != null\n"
        "                ? multiResConcurrentReadersStartInfo\n"
        "                : new MultiResConcurrentReadersStartInfo[0];\n"
        "    }"
    )

    changed = False
    if new_field not in src:
        if old_field not in src:
            raise RuntimeError(f"Expected field declaration not found in {path}")
        src = src.replace(old_field, new_field, 1)
        changed = True

    if new_getter not in src:
        if old_getter not in src:
            raise RuntimeError(f"Expected getter not found in {path}")
        src = src.replace(old_getter, new_getter, 1)
        changed = True

    if changed:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(src)
        return "PATCHED"
    return "ALREADY_PATCHED"


def patch_camera_device_impl(root: str) -> str:
    path = os.path.join(
        root,
        "frameworks/base/core/java/android/hardware/camera2/impl/CameraDeviceImpl.java",
    )
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()

    old_check = (
        "        private void sendOnMultiResolutionOutputStarted(CaptureRequest request, long frameNumber,\n"
        "                long timestamp, long readoutTimestamp,\n"
        "                MultiResConcurrentReadersStartInfo[] multiResConcurrentReadersInfo) {\n"
        "            if (!Flags.multiResolutionConcurrentReaders()) {\n"
        "                return;\n"
        "            }"
    )
    new_check = (
        "        private void sendOnMultiResolutionOutputStarted(CaptureRequest request, long frameNumber,\n"
        "                long timestamp, long readoutTimestamp,\n"
        "                MultiResConcurrentReadersStartInfo[] multiResConcurrentReadersInfo) {\n"
        "            if (!Flags.multiResolutionConcurrentReaders()\n"
        "                    || multiResConcurrentReadersInfo == null) {\n"
        "                return;\n"
        "            }"
    )

    if new_check in src:
        return "ALREADY_PATCHED"
    if old_check not in src:
        raise RuntimeError(f"Expected sendOnMultiResolutionOutputStarted block not found in {path}")
    src = src.replace(old_check, new_check, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    return "PATCHED"


def patch_advanced_protection_config_loader(root: str) -> str:
    path = os.path.join(
        root,
        "frameworks/base/services/core/java/com/android/server/security/advancedprotection/AdvancedProtectionConfigLoader.java",
    )
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()

    old_block = (
        "        Boolean featureFlagValue = AconfigFlags.getInstance().getFlagValue(featureFlag);\n"
        "        if (featureFlagValue == null) {\n"
        "            throw new IllegalArgumentException(\"Invalid feature flag: \" + featureFlag);\n"
        "        }"
    )
    new_block = (
        "        Boolean featureFlagValue = AconfigFlags.getInstance().getFlagValue(featureFlag);\n"
        "        if (featureFlagValue == null) {\n"
        "            return false;\n"
        "        }"
    )

    if new_block in src:
        return "ALREADY_PATCHED"
    if old_block not in src:
        raise RuntimeError(f"Expected isFeatureFlagEnabled block not found in {path}")
    src = src.replace(old_block, new_block, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    return "PATCHED"


if __name__ == "__main__":
    aosp_root = sys.argv[1] if len(sys.argv) > 1 else "/content/los24"
    r1 = patch_capture_result_extras(aosp_root)
    r2 = patch_camera_device_impl(aosp_root)
    r3 = patch_advanced_protection_config_loader(aosp_root)
    print(f"CaptureResultExtras.java={r1} CameraDeviceImpl.java={r2} AdvancedProtectionConfigLoader.java={r3}")

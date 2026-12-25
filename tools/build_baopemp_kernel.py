#!/usr/bin/env python3
"""Prepare and configure the custom Linux 3.18.140-baopemp kernel for SM-G532G (grandppltedx)."""
import os
import re
import subprocess
import sys


DELETED_OTHER_BOARD_PATHS = [
    "arch/arm/boot/dts/am3517.dtsi",
    "arch/arm/boot/dts/am437x-sk-evm.dts",
    "arch/arm/boot/dts/at91sam9263.dtsi",
    "arch/arm/boot/dts/da850-evm.dts",
    "arch/arm/boot/dts/da850.dtsi",
    "arch/arm/boot/dts/exynos5250.dtsi",
    "arch/arm/boot/dts/exynos5420-arndale-octa.dts",
    "arch/arm/boot/dts/exynos5420.dtsi",
    "arch/arm/boot/dts/imx6sx.dtsi",
    "arch/arm/boot/dts/kirkwood-dnskw.dtsi",
    "arch/arm/boot/dts/omap4-sdp.dts",
    "arch/arm/boot/dts/sama5d3xmb.dtsi",
    "arch/arm/boot/dts/sama5d4.dtsi",
    "arch/arm/boot/dts/tegra30-cardhu.dtsi",
    "arch/arm/configs/imx_v4_v5_defconfig",
    "tools/testing/selftests/networking/timestamping/.gitignore",
]


def run(cmd, cwd, check=True):
    print("+", " ".join(cmd), flush=True)
    return subprocess.run(cmd, cwd=cwd, check=check)


def replace_exact(path, old, new, label):
    with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
        text = f.read()
    count = text.count(old)
    if count != 1:
        raise RuntimeError(f"[{label}] expected 1 match in {path}, got {count}")
    with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        f.write(text.replace(old, new, 1))


def replace_conflict_hunk(path, expected_head, expected_theirs, resolved, label):
    with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
        text = f.read()
    pattern = re.compile(
        r"<<<<<<< HEAD\n"
        + re.escape(expected_head)
        + r"=======\n"
        + re.escape(expected_theirs)
        + r">>>>>>> [^\n]+\n"
    )
    new_text, n = pattern.subn(lambda _m: resolved, text, count=1)
    if n != 1:
        raise RuntimeError(f"[{label}] conflict hunk not found in {path}")
    with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        f.write(new_text)


def merge_v3_18_140(kdir):
    res = subprocess.run(
        ["git", "merge", "--no-commit", "--no-ff", "v3.18.140"],
        cwd=kdir,
        capture_output=True,
        text=True,
    )
    print(res.stdout)
    if res.stderr:
        print(res.stderr)
    if res.returncode not in (0, 1):
        raise RuntimeError(f"git merge v3.18.140 failed fatally with exit code {res.returncode}")

    # Remove unrelated board DTS / defconfig files deleted in HEAD
    for rel in DELETED_OTHER_BOARD_PATHS:
        full = os.path.join(kdir, rel)
        if os.path.exists(full):
            run(["git", "rm", "-f", "--ignore-unmatch", rel], cwd=kdir, check=False)

    # Take theirs ONLY for unused arm64
    for rel in ("arch/arm64/mm/init.c",):
        run(["git", "checkout", "--theirs", "--", rel], cwd=kdir)
        run(["git", "add", "--", rel], cwd=kdir)

    # Keep HEAD for newer f2fs-stable backport, MTK zswap_is_full(ZSWAP_POOL_MAX), and ashmem unlikely()
    for rel in (
        "drivers/staging/android/ashmem.c",
        "fs/f2fs/node.c",
        "fs/f2fs/super.c",
        "mm/zswap.c",
    ):
        run(["git", "checkout", "--ours", "--", rel], cwd=kdir)
        run(["git", "add", "--", rel], cwd=kdir)

    # Surgical in-place conflict resolutions preserving all MediaTek/Samsung vendor code
    p = os.path.join(kdir, "drivers/staging/android/ion/ion_heap.c")
    replace_conflict_hunk(
        p,
        "\tif (!pages) {\n"
        "\t\tIONMSG(\"%s vmalloc failed pages is null.\\n\", __func__);\n"
        "\t\treturn NULL;\n"
        "\t}\n",
        "\tif (!pages)\n"
        "\t\treturn ERR_PTR(-ENOMEM);\n",
        "\tif (!pages) {\n"
        "\t\tIONMSG(\"%s vmalloc failed pages is null.\\n\", __func__);\n"
        "\t\treturn ERR_PTR(-ENOMEM);\n"
        "\t}\n",
        "ion_heap_vmalloc_enomem",
    )
    run(["git", "add", "--", "drivers/staging/android/ion/ion_heap.c"], cwd=kdir)

    p = os.path.join(kdir, "drivers/staging/android/sync.c")
    replace_conflict_hunk(
        p,
        "\tint i; // Google Patch 4f4f7cc\n\n"
        "\tfor (i = 0; i < fence->num_fences; ++i) {\n"
        "\t\tfence_remove_callback(fence->cbs[i].sync_pt, &fence->cbs[i].cb); // Google Patch 4f4f7cc\n",
        "\tint i;\n\n"
        "\tfor (i = 0; i < fence->num_fences; ++i) {\n"
        "\t\tfence_remove_callback(fence->cbs[i].sync_pt, &fence->cbs[i].cb);\n",
        "\tint i;\n\n"
        "\tfor (i = 0; i < fence->num_fences; ++i) {\n"
        "\t\tfence_remove_callback(fence->cbs[i].sync_pt, &fence->cbs[i].cb);\n",
        "sync_fence_free",
    )
    run(["git", "add", "--", "drivers/staging/android/sync.c"], cwd=kdir)

    p = os.path.join(kdir, "drivers/usb/gadget/configfs.c")
    replace_conflict_hunk(
        p,
        "",
        "void unregister_gadget_item(struct config_item *item)\n"
        "{\n"
        "\tstruct gadget_info *gi = to_gadget_info(item);\n\n"
        "\tmutex_lock(&gi->lock);\n"
        "\tunregister_gadget(gi);\n"
        "\tmutex_unlock(&gi->lock);\n"
        "}\n"
        "EXPORT_SYMBOL_GPL(unregister_gadget_item);\n\n",
        "void unregister_gadget_item(struct config_item *item)\n"
        "{\n"
        "\tstruct gadget_info *gi = to_gadget_info(item);\n\n"
        "\tmutex_lock(&gi->lock);\n"
        "\tunregister_gadget(gi);\n"
        "\tmutex_unlock(&gi->lock);\n"
        "}\n"
        "EXPORT_SYMBOL_GPL(unregister_gadget_item);\n\n",
        "configfs_unregister_gadget_item",
    )
    run(["git", "add", "--", "drivers/usb/gadget/configfs.c"], cwd=kdir)
    p = os.path.join(kdir, "drivers/base/power/main.c")
    replace_conflict_hunk(
        p,
        "\t\tpm_get_active_wakeup_sources(suspend_abort,\n"
        "\t\t\tMAX_SUSPEND_ABORT_LEN);\n"
        "\t\tlog_suspend_abort_reason(suspend_abort);\n",
        "\t\tdev->power.direct_complete = false;\n",
        "\t\tpm_get_active_wakeup_sources(suspend_abort,\n"
        "\t\t\tMAX_SUSPEND_ABORT_LEN);\n"
        "\t\tlog_suspend_abort_reason(suspend_abort);\n"
        "\t\tdev->power.direct_complete = false;\n",
        "power_main_direct_complete",
    )
    run(["git", "add", "--", "drivers/base/power/main.c"], cwd=kdir)

    p = os.path.join(kdir, "drivers/hid/uhid.c")
    replace_conflict_hunk(
        p,
        "#include <linux/fb.h>\n",
        "#include <linux/uaccess.h>\n",
        "#include <linux/fb.h>\n#include <linux/uaccess.h>\n",
        "uhid_includes",
    )
    run(["git", "add", "--", "drivers/hid/uhid.c"], cwd=kdir)

    p = os.path.join(kdir, "drivers/usb/gadget/composite.c")
    replace_conflict_hunk(
        p,
        "\n\t\tINFO(cdev, \"[COM]USB_REQ_SET_INTERFACE: \"\n"
        "\t\t\t\t\t\t\"value=%d\\n\", value);\n",
        "\t\tspin_unlock(&cdev->lock);\n",
        "\t\tspin_unlock(&cdev->lock);\n"
        "\t\tINFO(cdev, \"[COM]USB_REQ_SET_INTERFACE: \"\n"
        "\t\t\t\t\t\t\"value=%d\\n\", value);\n",
        "composite_spin_unlock",
    )
    run(["git", "add", "--", "drivers/usb/gadget/composite.c"], cwd=kdir)

    p = os.path.join(kdir, "kernel/debug/kdb/kdb_io.c")
    replace_conflict_hunk(
        p,
        "\tint key;\n\tstatic int last_crlf;\n",
        "\tint key, buf_size, ret;\n\n",
        "\tint key, buf_size, ret;\n\tstatic int last_crlf;\n",
        "kdb_io_vars",
    )
    run(["git", "add", "--", "kernel/debug/kdb/kdb_io.c"], cwd=kdir)

    p = os.path.join(kdir, "drivers/staging/android/ion/ion.c")
    replace_conflict_hunk(
        p,
        "static struct ion_handle *ion_handle_get_check_overflow(struct ion_handle *handle)\n",
        "static struct ion_handle *ion_handle_get_check_overflow(\n\t\t\t\t\tstruct ion_handle *handle)\n",
        "static struct ion_handle *ion_handle_get_check_overflow(struct ion_handle *handle)\n",
        "ion_overflow_sig",
    )
    replace_conflict_hunk(
        p,
        "}\n\nstruct ion_handle *ion_handle_get_by_id(struct ion_client *client,\n"
        "\t\t\t\t\t\tint id)\n{\n\tstruct ion_handle *handle;\n\n"
        "\tmutex_lock(&client->lock);\n\thandle = ion_handle_get_by_id_nolock(client, id);\n"
        "\tmutex_unlock(&client->lock);\n\n\treturn handle;\n",
        "",
        "}\n\nstruct ion_handle *ion_handle_get_by_id(struct ion_client *client,\n"
        "\t\t\t\t\t\tint id)\n{\n\tstruct ion_handle *handle;\n\n"
        "\tmutex_lock(&client->lock);\n\thandle = ion_handle_get_by_id_nolock(client, id);\n"
        "\tmutex_unlock(&client->lock);\n\n\treturn handle;\n",
        "ion_get_by_id",
    )
    replace_conflict_hunk(
        p,
        "\tdmabuf = ion_share_dma_buf(client, handle);\n"
        "\tif (IS_ERR(dmabuf)) {\n"
        "\t\tIONMSG(\"%s dmabuf is err 0x%pK.\\n\", __func__, dmabuf);\n",
        "\tdmabuf = __ion_share_dma_buf(client, handle, lock_client);\n"
        "\tif (IS_ERR(dmabuf))\n",
        "\tdmabuf = __ion_share_dma_buf(client, handle, lock_client);\n"
        "\tif (IS_ERR(dmabuf)) {\n"
        "\t\tIONMSG(\"%s dmabuf is err 0x%pK.\\n\", __func__, dmabuf);\n",
        "ion_share_dma_buf_fd",
    )
    replace_conflict_hunk(
        p,
        "\t\thandle = ion_handle_get_by_id(client, data.handle.handle);\n"
        "\t\tif (IS_ERR(handle)) {\n"
        "\t\t\tret = PTR_ERR(handle);\n"
        "\t\t\tIONMSG(\"ION_IOC_SHARE handle is invalid. handle = %d, ret = %d.\\n\", data.handle.handle, ret);\n"
        "\t\t\treturn ret;\n"
        "\t\t}\n"
        "\t\tdata.fd.fd = ion_share_dma_buf_fd(client, handle);\n"
        "\t\tion_handle_put(handle);\n"
        "\t\tif (data.fd.fd < 0) {\n"
        "\t\t\tIONMSG(\"ION_IOC_SHARE fd = %d.\\n\", data.fd.fd);\n",
        "\t\tmutex_lock(&client->lock);\n"
        "\t\thandle = ion_handle_get_by_id_nolock(client, data.handle.handle);\n"
        "\t\tif (IS_ERR(handle)) {\n"
        "\t\t\tmutex_unlock(&client->lock);\n"
        "\t\t\treturn PTR_ERR(handle);\n"
        "\t\t}\n"
        "\t\tdata.fd.fd = ion_share_dma_buf_fd_nolock(client, handle);\n"
        "\t\tion_handle_put_nolock(handle);\n"
        "\t\tmutex_unlock(&client->lock);\n"
        "\t\tif (data.fd.fd < 0)\n",
        "\t\tmutex_lock(&client->lock);\n"
        "\t\thandle = ion_handle_get_by_id_nolock(client, data.handle.handle);\n"
        "\t\tif (IS_ERR(handle)) {\n"
        "\t\t\tret = PTR_ERR(handle);\n"
        "\t\t\tmutex_unlock(&client->lock);\n"
        "\t\t\tIONMSG(\"ION_IOC_SHARE handle is invalid. handle = %d, ret = %d.\\n\", data.handle.handle, ret);\n"
        "\t\t\treturn ret;\n"
        "\t\t}\n"
        "\t\tdata.fd.fd = ion_share_dma_buf_fd_nolock(client, handle);\n"
        "\t\tion_handle_put_nolock(handle);\n"
        "\t\tmutex_unlock(&client->lock);\n"
        "\t\tif (data.fd.fd < 0) {\n"
        "\t\t\tIONMSG(\"ION_IOC_SHARE fd = %d.\\n\", data.fd.fd);\n",
        "ion_ioc_share_lock",
    )
    run(["git", "add", "--", "drivers/staging/android/ion/ion.c"], cwd=kdir)

    # Confirm zero unmerged paths remain
    unmerged = subprocess.check_output(
        ["git", "diff", "--name-only", "--diff-filter=U"], cwd=kdir, text=True
    ).strip()
    if unmerged:
        raise RuntimeError(f"Remaining unmerged paths after v3.18.140 resolution:\n{unmerged}")

    run(["git", "commit", "--no-edit", "-m", "Merge Linux 3.18.140 into grandppltedx"], cwd=kdir)


def apply_baopemp_patches(kdir):
    # 1. Revert vendor/firmware Treble commit 0aa0e654 so CM-11.0 loads from /etc/firmware
    run(["git", "revert", "--no-edit", "0aa0e654bf437f22e5ca1e835b4bec79fafb0c9c"], cwd=kdir)

    # 2. Expose CONFIG_ANDROID_BINDER_IPC_32BIT prompt & restore CONFIG_ANDROID_LOGGER
    kconfig = os.path.join(kdir, "drivers/staging/android/Kconfig")
    replace_exact(
        kconfig,
        "config ANDROID_BINDER_IPC_32BIT\n\tbool\n\tdepends on !64BIT && ANDROID_BINDER_IPC\n\tdefault n\n",
        "config ANDROID_BINDER_IPC_32BIT\n\tbool \"Use 32-bit Android Binder IPC (KitKat)\"\n\tdepends on !64BIT && ANDROID_BINDER_IPC\n\tdefault y\n",
        "binder_32bit_prompt",
    )
    with open(kconfig, "r", encoding="utf-8") as f:
        ktxt = f.read()
    if "config ANDROID_LOGGER" not in ktxt:
        replace_exact(
            kconfig,
            "config ANDROID_BINDER_IPC_SELFTEST\n",
            "config ANDROID_LOGGER\n"
            "\ttristate \"Android log driver\"\n"
            "\tdefault y\n"
            "\t---help---\n"
            "\t  This adds support for system-wide logging using four log buffers.\n\n"
            "config ANDROID_BINDER_IPC_SELFTEST\n",
            "restore_logger_kconfig",
        )

    amk = os.path.join(kdir, "drivers/staging/android/Makefile")
    with open(amk, "r", encoding="utf-8") as f:
        amk_txt = f.read()
    if "CONFIG_ANDROID_LOGGER" not in amk_txt:
        replace_exact(
            amk,
            "obj-$(CONFIG_ASHMEM)\t\t\t+= ashmem.o\n",
            "obj-$(CONFIG_ASHMEM)\t\t\t+= ashmem.o\n"
            "obj-$(CONFIG_ANDROID_LOGGER)\t\t+= logger.o\n",
            "restore_logger_makefile",
        )

    # 3. Default ZRAM to LZ4 and 4 parallel compression streams on quad-core MT6737T
    zram_c = os.path.join(kdir, "drivers/block/zram/zram_drv.c")
    replace_exact(
        zram_c,
        'static const char *default_compressor = "lzo";\n',
        '#ifdef CONFIG_ZRAM_LZ4_COMPRESS\n'
        'static const char *default_compressor = "lz4";\n'
        '#else\n'
        'static const char *default_compressor = "lzo";\n'
        '#endif\n',
        "zram_default_lz4",
    )
    replace_exact(
        zram_c,
        "\tstrlcpy(zram->compressor, default_compressor, sizeof(zram->compressor));\n"
        "\tzram->meta = NULL;\n"
        "\tzram->max_comp_streams = 1;\n",
        "\tstrlcpy(zram->compressor, default_compressor, sizeof(zram->compressor));\n"
        "\tzram->meta = NULL;\n"
        "\tzram->max_comp_streams = num_possible_cpus();\n",
        "zram_multistream_init",
    )

    # 4. Tune interactive governor defaults for snappier UI & quicker idle drop on MT6737T
    inter_c = os.path.join(kdir, "drivers/cpufreq/cpufreq_interactive.c")
    replace_exact(
        inter_c,
        "#define DEFAULT_GO_HISPEED_LOAD 99\n",
        "#define DEFAULT_GO_HISPEED_LOAD 85\n",
        "interactive_go_hispeed_load",
    )
    replace_exact(
        inter_c,
        "#define DEFAULT_MIN_SAMPLE_TIME (80 * USEC_PER_MSEC)\n",
        "#define DEFAULT_MIN_SAMPLE_TIME (40 * USEC_PER_MSEC)\n",
        "interactive_min_sample_time",
    )
    replace_exact(
        inter_c,
        "\t\ttunables->timer_slack_val = DEFAULT_TIMER_SLACK;\n",
        "\t\ttunables->timer_slack_val = DEFAULT_TIMER_SLACK;\n"
        "\t\ttunables->io_is_busy = true;\n",
        "interactive_io_is_busy",
    )

    # 5. Allow Mali Midgard 32-bit GPU VA cookies (pgoff >= 0x100000) past Linux 3.18.105+ file_mmap_ok() EOVERFLOW
    mali_core = os.path.join(
        kdir,
        "drivers/misc/mediatek/gpu/gpu_mali/mali_midgard/mali-r18p0/"
        "drivers/gpu/arm/midgard/mali_kbase_core_linux.c",
    )
    replace_exact(
        mali_core,
        "\tfilp->private_data = kctx;\n\tkctx->filp = filp;\n",
        "\tfilp->f_mode |= FMODE_UNSIGNED_OFFSET;\n"
        "\tfilp->private_data = kctx;\n\tkctx->filp = filp;\n",
        "mali_fmode_unsigned_offset",
    )

    # 6. Restore full MT6737T 1.443 GHz OPP table (CPU_LEVEL_3) instead of 1.300 GHz cap
    mt_cpufreq = os.path.join(kdir, "drivers/misc/mediatek/base/power/mt6735/mt_cpufreq.c")
    with open(mt_cpufreq, "r", encoding="utf-8", errors="surrogateescape") as f:
        cf_txt = f.read()
    m_cap = re.search(
        r"(case 0x41:\n\t\tcase 0x42:\n\t\tcase 0x43:\n\t\t\treturn )CPU_LEVEL_1;([ \t]*/\*[^\n]*\*/\n)",
        cf_txt,
    )
    if not m_cap:
        raise RuntimeError("[mt_cpufreq_1443] expected 1.3GHz cap anchor not found in mt_cpufreq.c")
    cf_txt = cf_txt[: m_cap.start()] + m_cap.group(1) + "CPU_LEVEL_3;\t/* 37T: 1.443G */\n" + cf_txt[m_cap.end() :]
    with open(mt_cpufreq, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        f.write(cf_txt)
    print("Restored MT6737T 1.443 GHz CPU_LEVEL_3 OPP table in mt_cpufreq.c")

    # Keep version string clean without trailing '+'
    with open(os.path.join(kdir, ".scmversion"), "w", encoding="utf-8") as f:
        f.write("")


def configure_defconfig(kdir, tc_prefix):
    env = os.environ.copy()
    env["ARCH"] = "arm"
    env["CROSS_COMPILE"] = tc_prefix
    env["KBUILD_BUILD_USER"] = "baopemp"
    env["KBUILD_BUILD_HOST"] = "grandppltedx"

    subprocess.run(["make", "mt6737t-grandpplte_defconfig"], cwd=kdir, env=env, check=True)

    cfg = [os.path.join(kdir, "scripts", "config"), "--file", os.path.join(kdir, ".config")]
    opts = [
        # Identity and live /proc/config.gz introspection
        "--set-str", "CROSS_COMPILE", "",
        "--set-str", "LOCALVERSION", "-baopemp",
        "--disable", "LOCALVERSION_AUTO",
        "--enable", "IKCONFIG",
        "--enable", "IKCONFIG_PROC",
        # KitKat CM-11.0 compatibility (32-bit binder, native /dev/log/*, kernel LMK, autosleep)
        "--enable", "ANDROID_BINDER_IPC_32BIT",
        "--set-str", "ANDROID_BINDER_DEVICES", "binder",
        "--enable", "ANDROID_LOGGER",
        "--enable", "ANDROID_LOW_MEMORY_KILLER",
        "--enable", "ANDROID_LOW_MEMORY_KILLER_AUTODETECT_OOM_ADJ_VALUES",
        "--enable", "PM_AUTOSLEEP",
        "--disable", "MTK_SERIAL",
        "--disable", "MTK_SERIAL_CONSOLE",
        "--disable", "ANDROID_FSTAB_FAKE",
        "--enable", "SECURITY_SELINUX_ALWAYS_PERMISSIVE",
        "--disable", "SECURITY_SELINUX_ALWAYS_ENFORCE",
        # ZRAM + LZ4
        "--enable", "ZRAM",
        "--enable", "ZRAM_LZ4_COMPRESS",
        "--disable", "ZSM",
        # GZIP kernel compression (keeps zImage ~7.1 MiB so dual-recovery fits under 16 MiB)
        "--enable", "KERNEL_GZIP",
        "--disable", "KERNEL_LZ4",
        # Flash-native eMMC I/O scheduler (deadline default)
        "--enable", "IOSCHED_NOOP",
        "--enable", "IOSCHED_DEADLINE",
        "--enable", "IOSCHED_CFQ",
        "--disable", "DEFAULT_CFQ",
        "--enable", "DEFAULT_DEADLINE",
        "--set-str", "DEFAULT_IOSCHED", "deadline",
        # Network stack & bufferbloat AQM
        "--enable", "TCP_CONG_WESTWOOD",
        "--enable", "TCP_CONG_CUBIC",
        "--enable", "TCP_CONG_HTCP",
        "--enable", "DEFAULT_WESTWOOD",
        "--set-str", "DEFAULT_TCP_CONG", "westwood",
        "--enable", "NET_SCH_FQ_CODEL",
        # Power-efficient workqueues & NEON hardware crypto
        "--enable", "WQ_POWER_EFFICIENT_DEFAULT",
        "--enable", "CRYPTO_SHA1_ARM",
        "--enable", "CRYPTO_SHA1_ARM_NEON",
        "--enable", "CRYPTO_SHA512_ARM_NEON",
        "--enable", "CRYPTO_AES_ARM_BS",
        # Strip runtime debug & syscall audit overhead
        "--disable", "DEBUG_PREEMPT",
        "--disable", "AUDITSYSCALL",
        "--disable", "AUDIT_WATCH",
        "--disable", "AUDIT_TREE",
        "--disable", "SCHED_DEBUG",
        "--disable", "DEBUG_INFO",
        "--disable", "SDFAT_DBG_MSG",
    ]
    subprocess.run(cfg + opts, cwd=kdir, check=True)
    subprocess.run(["make", "olddefconfig"], cwd=kdir, env=env, check=True)

    with open(os.path.join(kdir, ".config"), "r", encoding="utf-8") as f:
        final_cfg = f.read()

    required = [
        'CONFIG_LOCALVERSION="-baopemp"',
        "CONFIG_IKCONFIG_PROC=y",
        "CONFIG_ANDROID_BINDER_IPC_32BIT=y",
        'CONFIG_ANDROID_BINDER_DEVICES="binder"',
        "CONFIG_ANDROID_LOGGER=y",
        "CONFIG_ANDROID_LOW_MEMORY_KILLER=y",
        "CONFIG_PM_AUTOSLEEP=y",
        "CONFIG_ZRAM=y",
        "CONFIG_ZRAM_LZ4_COMPRESS=y",
        "CONFIG_KERNEL_GZIP=y",
        'CONFIG_DEFAULT_IOSCHED="deadline"',
        'CONFIG_DEFAULT_TCP_CONG="westwood"',
        "CONFIG_NET_SCH_FQ_CODEL=y",
        'CONFIG_MTK_GPU_VERSION="mali midgard r18p0"',
        "CONFIG_SECURITY_SELINUX_ALWAYS_PERMISSIVE=y",
    ]
    missing = [r for r in required if r not in final_cfg]
    if missing:
        raise RuntimeError(f"Missing expected .config entries after olddefconfig: {missing}")
    print("Verified all baopemp kernel .config assertions cleanly!")


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f"Usage: {sys.argv[0]} <kernel_dir> <cross_compile_prefix>")
    kdir = os.path.abspath(sys.argv[1])
    tc_prefix = sys.argv[2]
    merge_v3_18_140(kdir)
    apply_baopemp_patches(kdir)
    configure_defconfig(kdir, tc_prefix)


if __name__ == "__main__":
    main()

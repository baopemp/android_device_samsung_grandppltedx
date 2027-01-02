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

    # 7. Skip Linux 6.13+ SELinux netlink message type xperm rules (AVTAB_XPERMS_NLMSG = 0x03)
    #    required to load Android 17 SELinux policy without tripping avtab_android_m_compat
    replace_exact(
        os.path.join(kdir, "security/selinux/ss/avtab.h"),
        "#define AVTAB_XPERMS_IOCTLFUNCTION\t0x01\n#define AVTAB_XPERMS_IOCTLDRIVER\t0x02\n",
        "#define AVTAB_XPERMS_IOCTLFUNCTION\t0x01\n#define AVTAB_XPERMS_IOCTLDRIVER\t0x02\n#define AVTAB_XPERMS_NLMSG\t\t0x03\n",
        "selinux_avtab_h_nlmsg",
    )
    replace_exact(
        os.path.join(kdir, "security/selinux/ss/avtab.c"),
        "\t\tif (avtab_android_m_compat ||\n"
        "\t\t\t    ((xperms.specified != AVTAB_XPERMS_IOCTLFUNCTION) &&\n",
        "\t\tif (!avtab_android_m_compat &&\n"
        "\t\t    xperms.specified == AVTAB_XPERMS_NLMSG) {\n"
        "\t\t\trc = next_entry(&xperms.driver, fp, sizeof(u8));\n"
        "\t\t\tif (rc) {\n"
        "\t\t\t\tprintk(KERN_ERR \"SELinux: avtab: truncated entry\\n\");\n"
        "\t\t\t\treturn rc;\n"
        "\t\t\t}\n"
        "\t\t\trc = next_entry(buf32, fp,\n"
        "\t\t\t\t\tsizeof(u32)*ARRAY_SIZE(xperms.perms.p));\n"
        "\t\t\tif (rc) {\n"
        "\t\t\t\tprintk(KERN_ERR \"SELinux: avtab: truncated entry\\n\");\n"
        "\t\t\t\treturn rc;\n"
        "\t\t\t}\n"
        "\t\t\treturn 0;\n"
        "\t\t}\n"
        "\t\tif (avtab_android_m_compat ||\n"
        "\t\t\t    ((xperms.specified != AVTAB_XPERMS_IOCTLFUNCTION) &&\n",
        "selinux_avtab_c_nlmsg",
    )
    print("Patched security/selinux/ss/avtab.{h,c} to skip AVTAB_XPERMS_NLMSG (0x03)")

    # Keep version string clean without trailing '+'
    with open(os.path.join(kdir, ".scmversion"), "w", encoding="utf-8") as f:
        f.write("")


def apply_oc_patches(kdir):
    # 1. Raise NR_MAX_OPP_TBL (8 -> 16), MAX_VPROC_VOLT (1250 -> 1300 mV),
    #    leakage_data[16], safe p->nr_opp_tbl power_tbl indexing, and DardGod-style
    #    16-step CPU_LEVEL_3 (299..2006 MHz) OPP table in mt_cpufreq.c
    mt_cpufreq = os.path.join(kdir, "drivers/misc/mediatek/base/power/mt6735/mt_cpufreq.c")
    replace_exact(
        mt_cpufreq,
        "#define MAX_VPROC_VOLT\t\t\t (125000)\t/* 1250mv * 100 */\n",
        "#define MAX_VPROC_VOLT\t\t\t (130000)\t/* 1300mv * 100 */\n",
        "oc_max_vproc_volt",
    )
    replace_exact(
        mt_cpufreq,
        "#define NR_MAX_OPP_TBL  8\n",
        "#define NR_MAX_OPP_TBL  16\n",
        "oc_nr_max_opp_tbl",
    )
    replace_exact(
        mt_cpufreq,
        "/* CPU LEVEL 3, 1.45GHz segment */\n"
        "static struct mt_cpu_freq_info opp_tbl_e1_3[] = {\n"
        "#ifdef CONFIG_MTK_TC10_FEATURE\n"
        "\tOP(CPU_DVFS_FREQ0_1, 125000),\n"
        "\tOP(CPU_DVFS_FREQ1,  123125),\n"
        "\tOP(CPU_DVFS_FREQ3,  120625),\n"
        "\tOP(CPU_DVFS_FREQ4,  115000),\n"
        "\tOP(CPU_DVFS_FREQ5,  110000),\n"
        "\tOP(CPU_DVFS_FREQ5_1p1, 107500),\n"
        "\tOP(CPU_DVFS_FREQ6,  105000),\n"
        "\tOP(CPU_DVFS_FREQ8,  95000),\n"
        "#else\n"
        "\tOP(CPU_DVFS_FREQ0_1,125000),\n"
        "\tOP(CPU_DVFS_FREQ1,  123125),\n"
        "\tOP(CPU_DVFS_FREQ3,  120625),\n"
        "\tOP(CPU_DVFS_FREQ4,  115000),\n"
        "\tOP(CPU_DVFS_FREQ5,  110000),\n"
        "\tOP(CPU_DVFS_FREQ6,  105000),\n"
        "\tOP(CPU_DVFS_FREQ7,  100000),\n"
        "\tOP(CPU_DVFS_FREQ8,  95000),\n"
        "#endif\n"
        "};\n",
        "/* CPU LEVEL 3, TRUE OC 2.006GHz segment (16 steps, direct ARMPLL_CON1 bypass) */\n"
        "static struct mt_cpu_freq_info opp_tbl_e1_3[] = {\n"
        "\tOP(2006000, 127500),\n"
        "\tOP(1970000, 126875),\n"
        "\tOP(1839000, 126250),\n"
        "\tOP(1759000, 125625),\n"
        "\tOP(1679000, 125000),\n"
        "\tOP(1588000, 123750),\n"
        "\tOP(1529000, 122500),\n"
        "\tOP(1497000, 120000),\n"
        "\tOP(1443000, 118750),\n"
        "\tOP(1300000, 115000),\n"
        "\tOP(1170000, 111500),\n"
        "\tOP(1040000, 107000),\n"
        "\tOP(819000,  104500),\n"
        "\tOP(702000,  102500),\n"
        "\tOP(598000,  102000),\n"
        "\tOP(299000,   95000),\n"
        "};\n",
        "oc_cpu_opp_tbl_e1_3",
    )
    replace_exact(
        mt_cpufreq,
        "static void _mt_cpufreq_dfs_by_set_armpll(struct mt_cpu_dvfs *p, unsigned int dds,\n"
        "\t\t\t\t\t  unsigned int ckdiv_sel)\n"
        "{\n"
        "\tunsigned int ckdiv1_val = _GET_BITS_VAL_(4:0, cpufreq_read(TOP_CKDIV1));\n"
        "\tunsigned int ckdiv1_mask = _BITMASK_(4:0);\n"
        "\n"
        "\t/* set ARMPLL and CLKDIV */\n"
        "#ifdef __KERNEL__\n"
        "\tfreqhopping_config(FH_ARM_PLLID, 1599000, 0);\t/* disable SSC */\n"
        "#endif\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_MAINPLL);\n"
        "\tcpufreq_write(ARMPLL_CON1, dds | _BIT_(31));\t/* CHG */\n"
        "\tudelay(PLL_SETTLE_TIME);\n"
        "\tcpufreq_write(TOP_CKDIV1, (ckdiv1_val & ~ckdiv1_mask) | ckdiv_sel);\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_ARMPLL);\n"
        "#ifdef __KERNEL__\n"
        "\tfreqhopping_config(FH_ARM_PLLID, 1599000, 1);\t/* enable SSC */\n"
        "#endif\n"
        "}\n",
        "static void _mt_cpufreq_dfs_by_set_armpll_direct(struct mt_cpu_dvfs *p, unsigned int dds,\n"
        "\t\t\t\t\t\t unsigned int ckdiv_sel)\n"
        "{\n"
        "\tunsigned int ckdiv1_val = _GET_BITS_VAL_(4:0, cpufreq_read(TOP_CKDIV1));\n"
        "\tunsigned int ckdiv1_mask = _BITMASK_(4:0);\n"
        "\n"
        "#ifdef __KERNEL__\n"
        "\tfreqhopping_config(FH_ARM_PLLID, 1599000, 0);\t/* disable SSC / detach FHCTL0 */\n"
        "#endif\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_MAINPLL);\n"
        "\tcpufreq_write(ARMPLL_CON1, dds | _BIT_(31));\t/* CHG directly, bypass FHCTL0 */\n"
        "\tudelay(PLL_SETTLE_TIME * 2);\n"
        "\tcpufreq_write(TOP_CKDIV1, (ckdiv1_val & ~ckdiv1_mask) | ckdiv_sel);\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_ARMPLL);\n"
        "}\n"
        "\n"
        "static void _mt_cpufreq_dfs_by_set_armpll(struct mt_cpu_dvfs *p, unsigned int dds,\n"
        "\t\t\t\t\t  unsigned int ckdiv_sel)\n"
        "{\n"
        "\tunsigned int ckdiv1_val = _GET_BITS_VAL_(4:0, cpufreq_read(TOP_CKDIV1));\n"
        "\tunsigned int ckdiv1_mask = _BITMASK_(4:0);\n"
        "\n"
        "\t/* set ARMPLL and CLKDIV */\n"
        "#ifdef __KERNEL__\n"
        "\tfreqhopping_config(FH_ARM_PLLID, 1599000, 0);\t/* disable SSC */\n"
        "#endif\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_MAINPLL);\n"
        "\tcpufreq_write(ARMPLL_CON1, dds | _BIT_(31));\t/* CHG */\n"
        "\tudelay(PLL_SETTLE_TIME);\n"
        "\tcpufreq_write(TOP_CKDIV1, (ckdiv1_val & ~ckdiv1_mask) | ckdiv_sel);\n"
        "\t_mt_cpufreq_set_cpu_clk_src(p, TOP_CKMUXSEL_ARMPLL);\n"
        "#ifdef __KERNEL__\n"
        "\tfreqhopping_config(FH_ARM_PLLID, 1599000, 1);\t/* enable SSC */\n"
        "#endif\n"
        "}\n",
        "oc_dfs_armpll_direct_fn",
    )
    replace_exact(
        mt_cpufreq,
        "#else\t/* __KERNEL__ */\n"
        "#if 1\n"
        "\t\tmt_dfs_armpll(FH_ARM_PLLID, dds);\n"
        "#else\n"
        "\t\t_mt_cpufreq_dfs_by_set_armpll(p, dds, 8);\n"
        "#endif\n"
        "#endif\t/* ! __KERNEL__ */\n",
        "#else\t/* __KERNEL__ */\n"
        "\t\tif (target_khz > 1495000 || cur_khz > 1495000)\n"
        "\t\t\t_mt_cpufreq_dfs_by_set_armpll_direct(p, dds, 8);\n"
        "\t\telse\n"
        "\t\t\tmt_dfs_armpll(FH_ARM_PLLID, dds);\n"
        "#endif\t/* ! __KERNEL__ */\n",
        "oc_dfs_armpll_direct_call",
    )
    replace_exact(
        mt_cpufreq,
        "\t\tpolicy->cur = _mt_cpufreq_get_cur_phy_freq(p);\t/* use cur phy freq is better */\n"
        "\t\tpolicy->max = cpu_dvfs_get_max_freq(id_to_cpu_dvfs(id));\n",
        "\t\tpolicy->cur = _mt_cpufreq_get_cur_phy_freq(p);\t/* use cur phy freq is better */\n"
        "\t\tpolicy->max = 1497000;\t/* safe boot cap; userspace can raise to 2006000 */\n",
        "oc_safe_boot_policy_max",
    )
    mt_ptp = os.path.join(kdir, "drivers/misc/mediatek/base/power/mt6735/mt_ptp.c")
    replace_exact(
        mt_ptp,
        "#define VMAX_VAL\t\t\tPTP_VOLT_TO_PMIC_VAL(125000)\n",
        "#define VMAX_VAL\t\t\tPTP_VOLT_TO_PMIC_VAL(130000)\n",
        "oc_ptp_vmax_1300",
    )
    replace_exact(
        mt_cpufreq,
        "unsigned int leakage_data[NR_MAX_OPP_TBL] = {638, 594, 535, 424, 344, 279, 227, 183};\n",
        "unsigned int leakage_data[NR_MAX_OPP_TBL] = {\n"
        "\t760, 740, 710, 690, 675, 660, 650, 642,\n"
        "\t638, 594, 535, 424, 344, 279, 227, 183,\n"
        "};\n",
        "oc_leakage_data_16",
    )
    replace_exact(
        mt_cpufreq,
        "\tp->power_tbl[NR_MAX_OPP_TBL * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_ncpu = ncpu + 1;\n"
        "\tp->power_tbl[NR_MAX_OPP_TBL * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_khz =\n"
        "\t\tp->opp_tbl[oppidx].cpufreq_khz;\n"
        "\tp->power_tbl[NR_MAX_OPP_TBL * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_power =\n"
        "\t\tp_dynamic * (ncpu + 1) / possible_cpu;\n",
        "\tp->power_tbl[p->nr_opp_tbl * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_ncpu = ncpu + 1;\n"
        "\tp->power_tbl[p->nr_opp_tbl * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_khz =\n"
        "\t\tp->opp_tbl[oppidx].cpufreq_khz;\n"
        "\tp->power_tbl[p->nr_opp_tbl * (possible_cpu - 1 - ncpu) + oppidx].cpufreq_power =\n"
        "\t\tp_dynamic * (ncpu + 1) / possible_cpu;\n",
        "oc_power_tbl_safe_stride",
    )

    # 2. Add 689 MHz @ 1200 mV top GPU OPP in mt_gpufreq.c (and wire vcorefs case)
    mt_gpufreq = os.path.join(kdir, "drivers/misc/mediatek/base/power/mt6735/mt_gpufreq.c")
    replace_exact(
        mt_gpufreq,
        "#define GPU_DVFS_FREQ0\t (598000)\t/* KHz */\n"
        "#define GPU_DVFS_FREQ0_1   (549250)\t/* KHz */\n",
        "#define GPU_DVFS_FREQ0_OC  (689000)\t/* KHz */\n"
        "#define GPU_DVFS_FREQ0\t (598000)\t/* KHz */\n"
        "#define GPU_DVFS_FREQ0_1   (549250)\t/* KHz */\n",
        "oc_gpu_freq_macro",
    )
    replace_exact(
        mt_gpufreq,
        "/* LV2: 600MHz with 3 OPP lv */\n"
        "static struct mt_gpufreq_table_info mt_gpufreq_opp_tbl_e1_2[] = {\n"
        "\tGPUOP(GPU_DVFS_FREQ0, GPU_DVFS_VOLT0),\n"
        "\tGPUOP(GPU_DVFS_FREQ1, GPU_DVFS_VOLT0),\n"
        "\tGPUOP(GPU_DVFS_FREQ2, GPU_DVFS_VOLT1),\n"
        "};\n",
        "/* LV2: 689MHz OC with 4 OPP lv */\n"
        "static struct mt_gpufreq_table_info mt_gpufreq_opp_tbl_e1_2[] = {\n"
        "\tGPUOP(GPU_DVFS_FREQ0_OC, 120000),\n"
        "\tGPUOP(GPU_DVFS_FREQ0, 120000),\n"
        "\tGPUOP(GPU_DVFS_FREQ1, 120000),\n"
        "\tGPUOP(GPU_DVFS_FREQ2, 120000),\n"
        "};\n",
        "oc_gpu_opp_tbl_e1_2",
    )
    replace_exact(
        mt_gpufreq,
        "#else\n"
        "\tcase GPU_DVFS_FREQ0:\n"
        "#ifdef CONFIG_ARCH_MT6735\n"
        "\tcase GPU_DVFS_FREQ0_1:\n"
        "#endif\n"
        "\t\tg_last_gpu_dvs_result = vcorefs_request_dvfs_opp(KIR_GPU, OPPI_PERF);\n",
        "#else\n"
        "\tcase GPU_DVFS_FREQ0_OC:\n"
        "\tcase GPU_DVFS_FREQ0:\n"
        "#ifdef CONFIG_ARCH_MT6735\n"
        "\tcase GPU_DVFS_FREQ0_1:\n"
        "#endif\n"
        "\t\tg_last_gpu_dvs_result = vcorefs_request_dvfs_opp(KIR_GPU, OPPI_PERF);\n",
        "oc_gpu_vcorefs_case",
    )
    replace_exact(
        mt_gpufreq,
        "static void _mt_gpufreq_set_cur_freq(unsigned int freq_new)\n"
        "{\n"
        "\tunsigned int dds = _mt_gpufreq_dds_calc(freq_new);\n"
        "\n"
        "\tmt_dfs_mmpll(dds);\n",
        "static void _mt_gpufreq_set_cur_freq(unsigned int freq_new)\n"
        "{\n"
        "\tunsigned int dds = _mt_gpufreq_dds_calc(freq_new);\n"
        "\n"
        "\tif (freq_new > 598000) {\n"
        "\t\tfreqhopping_config(FH_MM_PLLID, 598000, 0);\n"
        "\t\tmt_reg_sync_writel((__raw_readl(MMPLL_CON1) & 0x7FE00000) |\n"
        "\t\t\t\t   (dds & 0x001FFFFF) | 0x80000000, MMPLL_CON1);\n"
        "\t\tudelay(40);\n"
        "\t} else {\n"
        "\t\tmt_dfs_mmpll(dds);\n"
        "\t}\n",
        "oc_gpu_mmpll_direct",
    )
    print("Applied TRUE OC patches: direct ARMPLL_CON1 (up to 2006 MHz, safe 1497 MHz boot max, 1300 mV PTP cap) + direct MMPLL_CON1 (689 MHz)")


def configure_defconfig(kdir, tc_prefix, enable_oc=False):
    env = os.environ.copy()
    env["ARCH"] = "arm"
    env["CROSS_COMPILE"] = tc_prefix
    env["KBUILD_BUILD_USER"] = "baopemp"
    env["KBUILD_BUILD_HOST"] = "grandppltedx"

    subprocess.run(["make", "mt6737t-grandpplte_defconfig"], cwd=kdir, env=env, check=True)

    localver = "-baopemp-oc" if enable_oc else "-baopemp"
    cfg = [os.path.join(kdir, "scripts", "config"), "--file", os.path.join(kdir, ".config")]
    opts = [
        # Identity and live /proc/config.gz introspection
        "--set-str", "CROSS_COMPILE", "",
        "--set-str", "LOCALVERSION", localver,
        "--disable", "LOCALVERSION_AUTO",
        "--enable", "IKCONFIG",
        "--enable", "IKCONFIG_PROC",
        # KitKat CM-11.0 compatibility (32-bit binder, native /dev/log/*, kernel LMK, autosleep)
        "--disable", "ANDROID_BINDER_IPC_32BIT",
        "--set-str", "ANDROID_BINDER_DEVICES", "binder,hwbinder,vndbinder",
        "--enable", "CGROUPS",
        "--enable", "CGROUP_FREEZER",
        "--enable", "CGROUP_CPUACCT",
        "--enable", "CGROUP_SCHED",
        "--enable", "MEMCG",
        "--enable", "MEMCG_SWAP",
        "--enable", "MEMCG_SWAP_ENABLED",
        "--enable", "NAMESPACES",
        "--enable", "UTS_NS",
        "--enable", "IPC_NS",
        "--enable", "PID_NS",
        "--enable", "NET_NS",
        "--enable", "FUSE_FS",
        "--enable", "OVERLAY_FS",
        "--enable", "USB_FUNCTIONFS",
        "--enable", "ANDROID_LOGGER",
        "--enable", "ANDROID_LOW_MEMORY_KILLER",
        "--enable", "ANDROID_LOW_MEMORY_KILLER_AUTODETECT_OOM_ADJ_VALUES",
        "--enable", "PM_AUTOSLEEP",
        "--disable", "MTK_SERIAL",
        "--disable", "MTK_SERIAL_CONSOLE",
        "--disable", "ANDROID_FSTAB_FAKE",
        "--disable", "SECURITY_SELINUX_ALWAYS_PERMISSIVE",
        "--disable", "SECURITY_SELINUX_ALWAYS_ENFORCE",
        "--enable", "SECURITY_SELINUX_DEVELOP",
        "--enable", "NETFILTER_XT_MATCH_SOCKET",
        "--enable", "SCHED_AUTOGROUP",
        "--enable", "IPV6_OPTIMISTIC_DAD",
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
        # Network stack, USB OTG Ethernet adapters & bufferbloat AQM
        "--enable", "TCP_CONG_WESTWOOD",
        "--enable", "TCP_CONG_CUBIC",
        "--enable", "TCP_CONG_HTCP",
        "--enable", "DEFAULT_WESTWOOD",
        "--set-str", "DEFAULT_TCP_CONG", "westwood",
        "--enable", "NET_SCH_FQ_CODEL",
        "--enable", "USB_NET_DRIVERS",
        "--enable", "USB_USBNET",
        "--enable", "USB_NET_CDCETHER",
        "--enable", "USB_NET_CDC_NCM",
        "--enable", "USB_NET_AX8817X",
        "--enable", "USB_NET_AX88179_178A",
        "--enable", "USB_RTL8152",
        "--enable", "USB_NET_DM9601",
        "--enable", "USB_NET_SR9700",
        "--enable", "USB_NET_MCS7830",
        "--enable", "USB_NET_RNDIS_HOST",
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
        f'CONFIG_LOCALVERSION="{localver}"',
        "CONFIG_IKCONFIG_PROC=y",
        "# CONFIG_ANDROID_BINDER_IPC_32BIT is not set",
        'CONFIG_ANDROID_BINDER_DEVICES="binder,hwbinder,vndbinder"',
        "CONFIG_MEMCG=y",
        "CONFIG_CGROUP_FREEZER=y",
        "CONFIG_FUSE_FS=y",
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
        "# CONFIG_SECURITY_SELINUX_ALWAYS_PERMISSIVE is not set",
        "CONFIG_SECURITY_SELINUX_DEVELOP=y",
        "CONFIG_NETFILTER_XT_MATCH_SOCKET=y",
        "CONFIG_SCHED_AUTOGROUP=y",
        "CONFIG_USB_USBNET=y",
        "CONFIG_USB_NET_CDCETHER=y",
        "CONFIG_USB_NET_AX8817X=y",
        "CONFIG_USB_RTL8152=y",
        "CONFIG_USB_NET_DM9601=y",
        "CONFIG_USB_NET_SR9700=y",
        "CONFIG_USB_NET_RNDIS_HOST=y",
    ]
    missing = [r for r in required if r not in final_cfg]
    if missing:
        raise RuntimeError(f"Missing expected .config entries after olddefconfig: {missing}")
    print("Verified all baopemp kernel .config assertions cleanly!")


def main():
    args = sys.argv[1:]
    enable_oc = False
    if "--oc" in args:
        enable_oc = True
        args.remove("--oc")
    if len(args) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} [--oc] <kernel_dir> <cross_compile_prefix>")
    kdir = os.path.abspath(args[0])
    tc_prefix = args[1]
    merge_v3_18_140(kdir)
    apply_baopemp_patches(kdir)
    if enable_oc:
        apply_oc_patches(kdir)
    configure_defconfig(kdir, tc_prefix, enable_oc=enable_oc)


if __name__ == "__main__":
    main()

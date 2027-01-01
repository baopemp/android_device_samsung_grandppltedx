#!/usr/bin/env python3
import os
import sys

ROOT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.getcwd()


def apply_once(rel_path, old, new, label):
    path = os.path.join(ROOT, rel_path)
    if not os.path.exists(path):
        print(f"[WARN] {label}: {rel_path} not found, skipping")
        return
    txt = open(path, "r", encoding="utf-8").read()
    if new in txt:
        print(f"[SKIP] {label} already applied in {rel_path}")
        return
    c = txt.count(old)
    assert c == 1, f"[{label}] expected 1 match in {rel_path}, got {c}"
    open(path, "w", encoding="utf-8", newline="\n").write(txt.replace(old, new, 1))
    print(f"[OK]   {label} -> {rel_path}")


# 1. system/vold/Utils.cpp: ignore EOPNOTSUPP/ENOTSUP on POSIX default ACL setxattr (Linux 3.18)
apply_once(
    "system/vold/Utils.cpp",
    '    int ret = setxattr(path.c_str(), XATTR_NAME_POSIX_ACL_DEFAULT, acl_header, size, 0);\n\n'
    '    if (ret != 0) {\n'
    '        PLOG(ERROR) << "Failed to set default ACL on " << path;\n'
    '    }\n\n'
    '    return ret;\n',
    '    int ret = setxattr(path.c_str(), XATTR_NAME_POSIX_ACL_DEFAULT, acl_header, size, 0);\n\n'
    '    if (ret != 0) {\n'
    '        if (errno == EOPNOTSUPP || errno == ENOTSUP) {\n'
    '            return 0;\n'
    '        }\n'
    '        PLOG(ERROR) << "Failed to set default ACL on " << path;\n'
    '    }\n\n'
    '    return ret;\n',
    "vold_acl_eopnotsupp",
)

# 2. Bluetooth hci_layer.cc: warn and return on unsolicited/mismatched COMMAND_COMPLETE/COMMAND_STATUS (MT6735 BT 4.0)
apply_once(
    "packages/modules/Bluetooth/system/gd/hci/hci_layer.cc",
    '        log::assert_that(op_code == OpCode::NONE,\n'
    '                         "Received {} event with OpCode {} without a waiting command(is the HAL "\n'
    '                         "sending commands, but not handling the events?)",\n'
    '                         EventCodeText(event_code), OpCodeText(op_code));\n'
    '      }\n'
    '      if (event_code == EventCode::COMMAND_STATUS) {\n'
    '        auto view = CommandStatusView::Create(event);\n'
    '        log::assert_that(view.IsValid(), "assert failed: view.IsValid()");\n'
    '        auto op_code = view.GetCommandOpCode();\n'
    '        log::assert_that(op_code == OpCode::NONE,\n'
    '                         "Received {} event with OpCode {} without a waiting command(is the HAL "\n'
    '                         "sending commands, but not handling the events?)",\n'
    '                         EventCodeText(event_code), OpCodeText(op_code));\n',
    '        if (op_code != OpCode::NONE) {\n'
    '          log::warn("Ignoring unsolicited {} event with OpCode {} without a waiting command",\n'
    '                    EventCodeText(event_code), OpCodeText(op_code));\n'
    '          return;\n'
    '        }\n'
    '      }\n'
    '      if (event_code == EventCode::COMMAND_STATUS) {\n'
    '        auto view = CommandStatusView::Create(event);\n'
    '        log::assert_that(view.IsValid(), "assert failed: view.IsValid()");\n'
    '        auto op_code = view.GetCommandOpCode();\n'
    '        if (op_code != OpCode::NONE) {\n'
    '          log::warn("Ignoring unsolicited {} event with OpCode {} without a waiting command",\n'
    '                    EventCodeText(event_code), OpCodeText(op_code));\n'
    '          return;\n'
    '        }\n',
    "bt_hci_on_hci_event_unsolicited_return",
)

apply_once(
    "packages/modules/Bluetooth/system/gd/hci/hci_layer.cc",
    '    log::assert_that(!command_queue_.empty(), "Unexpected {} event with OpCode {}", logging_id,\n'
    '                     OpCodeText(op_code));\n'
    '    if (waiting_command_ == OpCode::CONTROLLER_DEBUG_INFO &&\n'
    '        op_code != OpCode::CONTROLLER_DEBUG_INFO) {\n'
    '      log::error("Discarding event that came after timeout {}", OpCodeText(op_code));\n'
    '      common::StopWatch::DumpStopWatchLog();\n'
    '      return;\n'
    '    }\n'
    '    log::assert_that(waiting_command_ == op_code, "Waiting for {}, got {}",\n'
    '                     OpCodeText(waiting_command_), OpCodeText(op_code));\n',
    '    if (command_queue_.empty()) {\n'
    '      log::warn("Ignoring unexpected {} event with OpCode {}", logging_id, OpCodeText(op_code));\n'
    '      return;\n'
    '    }\n'
    '    if (waiting_command_ == OpCode::CONTROLLER_DEBUG_INFO &&\n'
    '        op_code != OpCode::CONTROLLER_DEBUG_INFO) {\n'
    '      log::error("Discarding event that came after timeout {}", OpCodeText(op_code));\n'
    '      common::StopWatch::DumpStopWatchLog();\n'
    '      return;\n'
    '    }\n'
    '    if (waiting_command_ != op_code) {\n'
    '      log::warn("Ignoring mismatched {} event: waiting for {}, got {}", logging_id,\n'
    '                OpCodeText(waiting_command_), OpCodeText(op_code));\n'
    '      return;\n'
    '    }\n',
    "bt_hci_unsolicited_warn",
)

# 2b. Bluetooth hci_layer.cc: treat COMMAND_STATUS(UNKNOWN_HCI_COMMAND) as CommandComplete even for non-vendor BT 4.1+ opcodes (e.g. 0x0c5a on MT6735 BT 4.0)
apply_once(
    "packages/modules/Bluetooth/system/gd/hci/hci_layer.cc",
    "    bool is_vendor_specific = (static_cast<int>(op_code) & (0x3f << 10)) == (0x3f << 10);\n"
    "    using WaitingFor = CommandQueueEntry::WaitingFor;\n"
    "    WaitingFor waiting_for = command_queue_.front().waiting_for_;\n"
    "    CommandStatusView status_view = CommandStatusView::Create(event);\n"
    "    if (is_vendor_specific && (is_status && waiting_for == WaitingFor::COMPLETE) &&\n"
    "        (status_view.IsValid() && status_view.GetStatus() == ErrorCode::UNKNOWN_HCI_COMMAND)) {\n",
    "    using WaitingFor = CommandQueueEntry::WaitingFor;\n"
    "    WaitingFor waiting_for = command_queue_.front().waiting_for_;\n"
    "    CommandStatusView status_view = CommandStatusView::Create(event);\n"
    "    if ((is_status && waiting_for == WaitingFor::COMPLETE) &&\n"
    "        (status_view.IsValid() && status_view.GetStatus() == ErrorCode::UNKNOWN_HCI_COMMAND)) {\n",
    "bt_hci_unknown_cmd_status_compat",
)

# 3. Bluetooth controller_impl.cc: gracefully finish extended features query when MT6735 returns 0x30 on page > 0
apply_once(
    "packages/modules/Bluetooth/system/gd/hci/controller_impl.cc",
    "    auto complete_view = ReadLocalExtendedFeaturesCompleteView::Create(view);\n"
    '    log::assert_that(complete_view.IsValid(), "Complete view is invalid");\n'
    "    ErrorCode status = complete_view.GetStatus();\n"
    '    log::assert_that(status == ErrorCode::SUCCESS, "Status {}", ErrorCodeText(status));\n',
    "    auto complete_view = ReadLocalExtendedFeaturesCompleteView::Create(view);\n"
    '    log::assert_that(complete_view.IsValid(), "Complete view is invalid");\n'
    "    ErrorCode status = complete_view.GetStatus();\n"
    "    if (status != ErrorCode::SUCCESS) {\n"
    '      log::warn("Ignoring extended features status {}", ErrorCodeText(status));\n'
    "      promise.set_value();\n"
    "      return;\n"
    "    }\n",
    "bt_controller_ext_features",
)

# 4. Codec2 C2AllocatorIon.cpp + C2Store.cpp: route DEFAULT_LINEAR/ION cleanly to C2AllocatorBlob (ashmem) and keep mTraits non-null
apply_once(
    "frameworks/av/media/codec2/vndk/C2AllocatorIon.cpp",
    "C2AllocatorIon::C2AllocatorIon(id_t id)\n"
    "    : mInit(C2_OK),\n"
    "      mIonFd(ion_open()) {\n",
    "C2AllocatorIon::C2AllocatorIon(id_t id)\n"
    "    : mInit(C2_OMITTED),\n"
    "      mIonFd(-1) {\n"
    "    C2MemoryUsage minUsage = { 0, 0 };\n"
    "    C2MemoryUsage maxUsage = { C2MemoryUsage::CPU_READ, C2MemoryUsage::CPU_WRITE };\n"
    "    Traits traits = { \"android.allocator.ion\", id, LINEAR, minUsage, maxUsage };\n"
    "    mTraits = std::make_shared<Traits>(traits);\n"
    "    mBlockSize = ::getpagesize();\n"
    "    return;\n",
    "codec2_ion_ashmem_fallback",
)

apply_once(
    "frameworks/av/media/codec2/vndk/C2Store.cpp",
    "    case C2PlatformAllocatorStore::ION: /* also ::DMABUFHEAP */\n"
    "        if (using_ion())\n"
    "            *allocator = fetchIonAllocator();\n"
    "        else\n"
    "            *allocator = fetchDmaBufAllocator();\n"
    "        break;\n",
    "    case C2PlatformAllocatorStore::ION: /* also ::DMABUFHEAP */\n"
    "        *allocator = fetchBlobAllocator();\n"
    "        break;\n",
    "codec2_store_use_blob_ashmem",
)

# 6. GNSS 1.0 HIDL Gnss.cpp: run legacy mGnssIface->init() asynchronously so MTK gps.mt6735.so callbacks never deadlock system_server
gnss_cpp = os.path.join(ROOT, "hardware/interfaces/gnss/1.0/default/Gnss.cpp")
if os.path.exists(gnss_cpp):
    gtxt = open(gnss_cpp, "r", encoding="utf-8").read()
    if "#include <thread>" not in gtxt:
        open(gnss_cpp, "w", encoding="utf-8", newline="\n").write("#include <thread>\n" + gtxt)
        print("[OK]   gnss_include_thread -> hardware/interfaces/gnss/1.0/default/Gnss.cpp")
    else:
        print("[SKIP] gnss_include_thread already applied in hardware/interfaces/gnss/1.0/default/Gnss.cpp")

apply_once(
    "hardware/interfaces/gnss/1.0/default/Gnss.cpp",
    "    return (mGnssIface->init(&sGnssCb) == 0);\n",
    "    const GpsInterface* iface = mGnssIface;\n"
    "    std::thread([iface]() {\n"
    "        iface->init(&sGnssCb);\n"
    "    }).detach();\n"
    "    return true;\n",
    "gnss_async_init_no_deadlock",
)

# 5. Samsung libril ril_service.cpp: assign physicalSlotId=1 when running as vendor.ril-daemon2 ("slot2")
apply_once(
    "hardware/samsung/ril/libril/ril_service.cpp",
    "V1_4::CardStatus convertCardStatusTo1_4(const CardStatus& in) {\n"
    "    V1_4::CardStatus out = {};\n"
    "    out.base.base = in;\n"
    "    out.base.physicalSlotId = 0;\n",
    "V1_4::CardStatus convertCardStatusTo1_4(const CardStatus& in) {\n"
    "    V1_4::CardStatus out = {};\n"
    "    out.base.base = in;\n"
    "    const char *svc = android::RIL_getServiceName();\n"
    '    out.base.physicalSlotId = (svc && strcmp(svc, "slot2") == 0) ? 1 : 0;\n',
    "samsung_libril_dsds_slot2_id",
)

# 7. Wi-Fi fallback HAL: populate minimal lifecycle + wlan0 handle table so android.hardware.wifi-service starts cleanly without /vendor/etc/wifi/vendor_hals
apply_once(
    "frameworks/opt/net/wifi/libwifi_hal/wifi_hal_fallback.cpp",
    "wifi_error init_wifi_vendor_hal_func_table(wifi_hal_fn *fn) {\n"
    "  return WIFI_ERROR_NOT_SUPPORTED;\n"
    "}\n",
    "#include <atomic>\n"
    "#include <cstdint>\n"
    "#include <cstring>\n"
    "#include <unistd.h>\n"
    "\n"
    "namespace {\n"
    "std::atomic<bool> g_loop_running{false};\n"
    "uint8_t g_wifi_handle_obj = 0;\n"
    "uint8_t g_wlan0_iface_obj = 0;\n"
    "wifi_interface_handle g_ifaces[1] = {\n"
    "    reinterpret_cast<wifi_interface_handle>(&g_wlan0_iface_obj),\n"
    "};\n"
    "\n"
    "wifi_error fallback_wait_for_driver_ready() {\n"
    "  return WIFI_SUCCESS;\n"
    "}\n"
    "\n"
    "wifi_error fallback_initialize(wifi_handle *handle) {\n"
    "  if (!handle) {\n"
    "    return WIFI_ERROR_INVALID_ARGS;\n"
    "  }\n"
    "  g_loop_running.store(true);\n"
    "  *handle = reinterpret_cast<wifi_handle>(&g_wifi_handle_obj);\n"
    "  return WIFI_SUCCESS;\n"
    "}\n"
    "\n"
    "void fallback_event_loop(wifi_handle) {\n"
    "  while (g_loop_running.load()) {\n"
    "    usleep(50000);\n"
    "  }\n"
    "}\n"
    "\n"
    "void fallback_cleanup(wifi_handle handle, wifi_cleaned_up_handler handler) {\n"
    "  g_loop_running.store(false);\n"
    "  if (handler) {\n"
    "    handler(handle);\n"
    "  }\n"
    "}\n"
    "\n"
    "wifi_error fallback_get_ifaces(wifi_handle, int *num_ifaces,\n"
    "                               wifi_interface_handle **ifaces) {\n"
    "  if (!num_ifaces || !ifaces) {\n"
    "    return WIFI_ERROR_INVALID_ARGS;\n"
    "  }\n"
    "  *num_ifaces = 1;\n"
    "  *ifaces = g_ifaces;\n"
    "  return WIFI_SUCCESS;\n"
    "}\n"
    "\n"
    "wifi_error fallback_get_iface_name(wifi_interface_handle, char *name,\n"
    "                                   size_t size) {\n"
    "  if (!name || size == 0) {\n"
    "    return WIFI_ERROR_INVALID_ARGS;\n"
    "  }\n"
    "  strncpy(name, \"wlan0\", size);\n"
    "  name[size - 1] = '\\0';\n"
    "  return WIFI_SUCCESS;\n"
    "}\n"
    "}  // namespace\n"
    "\n"
    "wifi_error init_wifi_vendor_hal_func_table(wifi_hal_fn *fn) {\n"
    "  if (!fn) {\n"
    "    return WIFI_ERROR_INVALID_ARGS;\n"
    "  }\n"
    "  fn->wifi_wait_for_driver_ready = fallback_wait_for_driver_ready;\n"
    "  fn->wifi_initialize = fallback_initialize;\n"
    "  fn->wifi_event_loop = fallback_event_loop;\n"
    "  fn->wifi_cleanup = fallback_cleanup;\n"
    "  fn->wifi_get_ifaces = fallback_get_ifaces;\n"
    "  fn->wifi_get_iface_name = fallback_get_iface_name;\n"
    "  return WIFI_SUCCESS;\n"
    "}\n",
    "wifi_hal_fallback_success",
)

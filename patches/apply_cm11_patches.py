#!/usr/bin/env python3
import os
import shutil
import subprocess
import sys


def replace_exact(path, old, new, label):
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()
    count = text.count(old)
    if count != 1:
        raise RuntimeError(f"[{label}] expected 1 match in {path}, got {count}")
    updated = text.replace(old, new, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(updated)


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} <cm11_root>")
    cm11_root = sys.argv[1]
    vdec_dir = os.path.join(
        cm11_root,
        "external",
        "stagefright-plugins",
        "libstagefright",
        "codecs",
        "ffmpegdec",
        "vdec",
    )
    hdr = os.path.join(vdec_dir, "SoftFFmpegVideo.h")
    cpp = os.path.join(vdec_dir, "SoftFFmpegVideo.cpp")

    with open(hdr, "r", encoding="utf-8") as f:
        hdr_txt = f.read()
    if "kNumOutputBuffers = 4," not in hdr_txt:
        replace_exact(
            hdr,
            "        kNumOutputBuffers = 2,",
            "        kNumOutputBuffers = 4,",
            "kNumOutputBuffers",
        )

    with open(cpp, "r", encoding="utf-8") as f:
        cpp_txt = f.read()
    if "mDoDeinterlace(false)," not in cpp_txt:
        replace_exact(
            cpp,
            "      mDoDeinterlace(true),",
            "      mDoDeinterlace(false),",
            "disable_deinterlace",
        )
    if "def.nBufferSize = 1920 * 1088 * 3 / 2;" not in cpp_txt:
        replace_exact(
            cpp,
            "    def.nBufferSize = 1280 * 720 * 3 / 2; // 256 * 1024?",
            "    def.nBufferSize = 1920 * 1088 * 3 / 2;",
            "init_input_buffer_size",
        )
    if "avctx->thread_count      = 4;" not in cpp_txt:
        replace_exact(
            cpp,
            "    avctx->workaround_bugs   = 1;",
            "    avctx->thread_count      = 4;\n"
            "    avctx->thread_type       = FF_THREAD_FRAME | FF_THREAD_SLICE;\n"
            "    avctx->workaround_bugs   = 1;",
            "enable_multithread_decode",
        )
    if "if (defParams->nPortIndex == kInputPortIndex)" not in cpp_txt:
        replace_exact(
            cpp,
            """            //only care about input port
            if (defParams->nPortIndex == kOutputPortIndex) {
                OMX_VIDEO_PORTDEFINITIONTYPE *video_def = &defParams->format.video;
                mCtx->width = video_def->nFrameWidth;
                mCtx->height = video_def->nFrameHeight;
                ALOGV("got OMX_IndexParamPortDefinition, width: %lu, height: %lu",
                        video_def->nFrameWidth, video_def->nFrameHeight);
                return OMX_ErrorNone;
            }""",
            """            if (defParams->nPortIndex == kInputPortIndex) {
                OMX_PARAM_PORTDEFINITIONTYPE *def = &editPortInfo(kInputPortIndex)->mDef;
                OMX_VIDEO_PORTDEFINITIONTYPE *video_def = &defParams->format.video;
                if (video_def->nFrameWidth > 0 && video_def->nFrameHeight > 0) {
                    def->format.video.nFrameWidth = video_def->nFrameWidth;
                    def->format.video.nFrameHeight = video_def->nFrameHeight;
                }
                if (defParams->nBufferSize > def->nBufferSize) {
                    def->nBufferSize = defParams->nBufferSize;
                }
                if (defParams->nBufferCountActual >= def->nBufferCountMin) {
                    def->nBufferCountActual = defParams->nBufferCountActual;
                }
                return OMX_ErrorNone;
            }
            if (defParams->nPortIndex == kOutputPortIndex) {
                OMX_VIDEO_PORTDEFINITIONTYPE *video_def = &defParams->format.video;
                mCtx->width = video_def->nFrameWidth;
                mCtx->height = video_def->nFrameHeight;
                ALOGV("got OMX_IndexParamPortDefinition, width: %lu, height: %lu",
                        video_def->nFrameWidth, video_def->nFrameHeight);
                return OMX_ErrorNone;
            }""",
            "input_port_buffer_size",
        )
    if "if ((AVPixelFormat)mFrame->format == PIX_FMT_YUV420P)" not in cpp_txt:
        replace_exact(
            cpp,
            """    int sws_flags = SWS_BICUBIC;
    mImgConvertCtx = sws_getCachedContext(mImgConvertCtx,
           mWidth, mHeight, (AVPixelFormat)mFrame->format, mWidth, mHeight,
           PIX_FMT_YUV420P, sws_flags, NULL, NULL, NULL);
    if (mImgConvertCtx == NULL) {
        ALOGE("Cannot initialize the conversion context");
        av_free(buffer_to_free);
        return ERR_SWS_FAILED;
    }
    sws_scale(mImgConvertCtx, mFrame->data, mFrame->linesize,
            0, mHeight, pict.data, pict.linesize);""",
            """    if ((AVPixelFormat)mFrame->format == PIX_FMT_YUV420P) {
        av_picture_copy(&pict, (const AVPicture *)mFrame,
                (AVPixelFormat)PIX_FMT_YUV420P, mWidth, mHeight);
    } else {
        int sws_flags = SWS_FAST_BILINEAR;
        mImgConvertCtx = sws_getCachedContext(mImgConvertCtx,
               mWidth, mHeight, (AVPixelFormat)mFrame->format, mWidth, mHeight,
               PIX_FMT_YUV420P, sws_flags, NULL, NULL, NULL);
        if (mImgConvertCtx == NULL) {
            ALOGE("Cannot initialize the conversion context");
            av_free(buffer_to_free);
            return ERR_SWS_FAILED;
        }
        sws_scale(mImgConvertCtx, mFrame->data, mFrame->linesize,
                0, mHeight, pict.data, pict.linesize);
    }""",
            "yuv420p_fast_copy",
        )

    print(f"Applied SoftFFmpegVideo patches cleanly in {vdec_dir}")
    if shutil.which("git"):
        subprocess.run(["git", "-C", vdec_dir, "diff"], check=False)

    wifi_dir = os.path.join(cm11_root, "hardware", "libhardware_legacy", "wifi")
    wifi_mk = os.path.join(wifi_dir, "Android.mk")
    if not os.path.isfile(wifi_mk):
        wifi_mk = os.path.join(cm11_root, "hardware", "libhardware_legacy", "Android.mk")
    wifi_c = os.path.join(wifi_dir, "wifi.c")

    with open(wifi_mk, "r", encoding="utf-8") as f:
        mk_txt = f.read()
    if "WIFI_DRIVER_STATE_CTRL_PARAM" not in mk_txt:
        state_mk = (
            "\nifdef WIFI_DRIVER_STATE_CTRL_PARAM\n"
            "LOCAL_CFLAGS += -DWIFI_DRIVER_STATE_CTRL_PARAM=\\\"$(WIFI_DRIVER_STATE_CTRL_PARAM)\\\"\n"
            "endif\n"
            "ifdef WIFI_DRIVER_STATE_ON\n"
            "LOCAL_CFLAGS += -DWIFI_DRIVER_STATE_ON=\\\"$(WIFI_DRIVER_STATE_ON)\\\"\n"
            "endif\n"
            "ifdef WIFI_DRIVER_STATE_OFF\n"
            "LOCAL_CFLAGS += -DWIFI_DRIVER_STATE_OFF=\\\"$(WIFI_DRIVER_STATE_OFF)\\\"\n"
            "endif\n"
        )
        for anchor in ("LOCAL_SRC_FILES += wifi/wifi.c", "wifi/wifi.c"):
            if anchor in mk_txt:
                mk_txt = mk_txt.replace(anchor, state_mk + "\n" + anchor, 1)
                break
        else:
            mk_txt = mk_txt + state_mk
        with open(wifi_mk, "w", encoding="utf-8", newline="\n") as f:
            f.write(mk_txt)

    with open(wifi_c, "r", encoding="utf-8") as f:
        wc_txt = f.read()
    if "WIFI_DRIVER_STATE_CTRL_PARAM" not in wc_txt:
        replace_exact(
            wifi_c,
            """#else
    property_set(DRIVER_PROP_NAME, "ok");
    return 0;
#endif""",
            """#else
#ifdef WIFI_DRIVER_STATE_CTRL_PARAM
    if (wifi_change_fw_path(WIFI_DRIVER_STATE_ON) == 0) {
        int retry = 20;
        while (retry-- > 0) {
            if (access("/sys/class/net/wlan0", F_OK) == 0) {
                break;
            }
            usleep(100000);
        }
    } else {
        ALOGE("Failed to write WIFI_DRIVER_STATE_ON to %s", WIFI_DRIVER_STATE_CTRL_PARAM);
        return -1;
    }
#endif
    property_set(DRIVER_PROP_NAME, "ok");
    return 0;
#endif""",
            "wifi_load_driver_state_ctrl",
        )
        replace_exact(
            wifi_c,
            """#else
    property_set(DRIVER_PROP_NAME, "unloaded");
    return 0;
#endif""",
            """#else
#ifdef WIFI_DRIVER_STATE_CTRL_PARAM
    wifi_change_fw_path(WIFI_DRIVER_STATE_OFF);
#endif
    property_set(DRIVER_PROP_NAME, "unloaded");
    return 0;
#endif""",
            "wifi_unload_driver_state_ctrl",
        )

    print(f"Applied libhardware_legacy Wi-Fi patches cleanly in {wifi_dir}")
    if shutil.which("git"):
        subprocess.run(["git", "-C", wifi_dir, "diff"], check=False)

    prop_svc = os.path.join(cm11_root, "system", "core", "init", "property_service.c")
    with open(prop_svc, "r", encoding="utf-8") as f:
        ps_txt = f.read()
    if '{ "gps.",' not in ps_txt or "#ifdef MTK_HARDWARE" in ps_txt:
        anchor = '    { "service.bootanim.exit", AID_GRAPHICS, 0 },'
        gps_line = '    { "gps.",             AID_GPS,      AID_SYSTEM },'
        if gps_line not in ps_txt:
            replace_exact(prop_svc, anchor, anchor + "\n" + gps_line, "init_gps_property_perms")
    print(f"Applied init property_service.c GPS perms cleanly in {prop_svc}")

    # Disable source RIL modules that are replaced by patched stock Samsung RIL v3.0 blobs
    for ril_sub in ("rild", "libril", "librilutils", "reference-ril"):
        mk = os.path.join(cm11_root, "hardware", "ril", ril_sub, "Android.mk")
        if os.path.isfile(mk):
            os.rename(mk, mk + ".disabled")
            print(f"Disabled source module {mk}")

    # Add 4-arg DSDS constructor and MSIM subscription stubs to SamsungQualcommRIL
    # so MSimPhoneFactory and SubscriptionManager activate both Samsung RIL v3.0 slots
    sq_ril = os.path.join(
        cm11_root,
        "frameworks", "opt", "telephony", "src", "java",
        "com", "android", "internal", "telephony", "SamsungQualcommRIL.java",
    )
    if os.path.isfile(sq_ril):
        with open(sq_ril, "r", encoding="utf-8") as f:
            sq_txt = f.read()
        if "setUiccSubscription" not in sq_txt:
            old_ctor = """    public SamsungQualcommRIL(Context context, int networkMode,
            int cdmaSubscription) {
        super(context, networkMode, cdmaSubscription);
        mAudioManager = (AudioManager)mContext.getSystemService(Context.AUDIO_SERVICE);
        mQANElements = SystemProperties.getInt("ro.ril.telephony.mqanelements", 4);
    }"""
            new_ctor = old_ctor + """

    public SamsungQualcommRIL(Context context, int networkMode,
            int cdmaSubscription, Integer instanceId) {
        super(context, networkMode, cdmaSubscription, instanceId);
        mAudioManager = (AudioManager)mContext.getSystemService(Context.AUDIO_SERVICE);
        mQANElements = SystemProperties.getInt("ro.ril.telephony.mqanelements", 4);
    }

    @Override
    public void setUiccSubscription(int slotId, int appIndex, int subId,
            int subStatus, Message result) {
        if (result != null) {
            AsyncResult.forMessage(result, null, null);
            result.sendToTarget();
        }
        if (mSubscriptionStatusRegistrants != null) {
            mSubscriptionStatusRegistrants.notifyRegistrants(
                    new AsyncResult(null, new int[] { subStatus }, null));
        }
    }

    @Override
    public void setDataSubscription(Message result) {
        RILRequest rr = RILRequest.obtain(123, result);
        rr.mParcel.writeInt(1);
        rr.mParcel.writeInt(1);
        send(rr);
    }

    @Override
    public void setPrioritySub(int subIndex, Message response) {
        if (response != null) {
            AsyncResult.forMessage(response, null, null);
            response.sendToTarget();
        }
    }

    @Override
    public void setDefaultVoiceSub(int subIndex, Message response) {
        if (response != null) {
            AsyncResult.forMessage(response, null, null);
            response.sendToTarget();
        }
    }"""
            replace_exact(sq_ril, old_ctor, new_ctor, "samsung_qualcomm_ril_dsds_ctor")
            print(f"Added 4-arg DSDS constructor and MSIM subscription stubs to {sq_ril}")

        with open(sq_ril, "r", encoding="utf-8") as f:
            sq_txt = f.read()
        if "// Samsung RIL callDetails.extras" not in sq_txt:
            old_dial = """        if(!dialCode){
            super.dial(address, clirMode, uusInfo, result);
            return;
        }"""
            new_dial = """        // Stock grandppltedx libril.so dispatchDial always expects Samsung callDetails"""
            replace_exact(sq_ril, old_dial, new_dial, "samsung_qualcomm_ril_dial_calldetails")

            old_cl = """            if(driverCallU || (driverCall && !isGSM) || mRilVersion < 7 ? false : true)
                 p.readInt();"""
            new_cl = """            p.readInt(); // Samsung RIL callDetails.call_type
            p.readInt(); // Samsung RIL callDetails.call_domain
            p.readString(); // Samsung RIL callDetails.extras"""
            replace_exact(sq_ril, old_cl, new_cl, "samsung_qualcomm_ril_calllist_calldetails")
            old_ps = "            case RIL_REQUEST_IMS_SEND_SMS: ret =  responseSMS(p); break;"
            new_ps = (
                "            case RIL_REQUEST_IMS_SEND_SMS: ret =  responseSMS(p); break;\n"
                "            case 123: ret =  responseVoid(p); break;"
            )
            replace_exact(sq_ril, old_ps, new_ps, "samsung_qualcomm_ril_allow_data_resp")
            print(f"Patched dial(), responseCallList(), and ALLOW_DATA (123) in {sq_ril}")

    # Replace libtinyalsa shared build with patched stock MTK libtinyalsa.so while keeping headers
    tiny_mk = os.path.join(cm11_root, "external", "tinyalsa", "Android.mk")
    if os.path.isfile(tiny_mk):
        with open(tiny_mk, "r", encoding="utf-8") as f:
            t_txt = f.read()
        if "BUILD_PREBUILT" not in t_txt:
            prebuilt_tiny = """LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := libtinyalsa
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := ../../device/samsung/grandppltedx/proprietary/lib/libtinyalsa.so
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)/include
include $(BUILD_PREBUILT)
"""
            with open(tiny_mk, "w", encoding="utf-8", newline="\n") as f:
                f.write(prebuilt_tiny)
            print(f"Replaced {tiny_mk} with stock MTK libtinyalsa.so BUILD_PREBUILT")

    # Replace libxml2 shared build with patched stock libxml2.so (avoids CM11 external/libxml2 xmlHaltParser link error)
    xml2_mk = os.path.join(cm11_root, "external", "libxml2", "Android.mk")
    if os.path.isfile(xml2_mk):
        with open(xml2_mk, "r", encoding="utf-8") as f:
            x_txt = f.read()
        if "BUILD_PREBUILT" not in x_txt:
            prebuilt_xml2 = """LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := libxml2
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := ../../device/samsung/grandppltedx/proprietary/lib/libxml2.so
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)/include
include $(BUILD_PREBUILT)
"""
            with open(xml2_mk, "w", encoding="utf-8", newline="\n") as f:
                f.write(prebuilt_xml2)
            print(f"Replaced {xml2_mk} with stock libxml2.so BUILD_PREBUILT")

    init_c = os.path.join(cm11_root, "system", "core", "init", "init.c")
    if os.path.isfile(init_c):
        with open(init_c, "r", encoding="utf-8") as f:
            init_txt = f.read()
        if "/.charger_mode" not in init_txt:
            old_bootmode = """    /* save a copy for init's usage during boot */
    property_get("ro.bootmode", tmp);
    strlcpy(bootmode, tmp, sizeof(bootmode));"""
            new_bootmode = """    /* save a copy for init's usage during boot */
    property_get("ro.bootmode", tmp);
    strlcpy(bootmode, tmp, sizeof(bootmode));
    if (access("/.charger_mode", F_OK) == 0) {
        strlcpy(bootmode, "charger", sizeof(bootmode));
        unlink("/.charger_mode");
    }"""
            replace_exact(init_c, old_bootmode, new_bootmode, "init_charger_mode_marker")
            print(f"Patched /.charger_mode trampoline passthrough in {init_c}")

    root_init_rc = os.path.join(cm11_root, "system", "core", "rootdir", "init.rc")
    if os.path.isfile(root_init_rc):
        with open(root_init_rc, "r", encoding="utf-8") as f:
            rc_txt = f.read()
        old_chg_rc = "on charger\n    class_start charger\n"
        new_chg_rc = "on charger\n    mkdir /dev/charger_ready 0755\n"
        if old_chg_rc in rc_txt:
            replace_exact(root_init_rc, old_chg_rc, new_chg_rc, "init_rc_disable_healthd_charger_class")
            print(f"Patched on charger class_start in {root_init_rc}")

    mkbootimg_c = os.path.join(cm11_root, "system", "core", "mkbootimg", "mkbootimg.c")
    if os.path.isfile(mkbootimg_c):
        with open(mkbootimg_c, "r", encoding="utf-8") as f:
            mk_txt = f.read()
        if "SEANDROIDENFORCE" not in mk_txt:
            old_close = """    if(dt_data) {
        if(write(fd, dt_data, hdr.dt_size) != hdr.dt_size) goto fail;
        if(write_padding(fd, pagesize, hdr.dt_size)) goto fail;
    }
    return 0;"""
            new_close = """    if(dt_data) {
        if(write(fd, dt_data, hdr.dt_size) != hdr.dt_size) goto fail;
        if(write_padding(fd, pagesize, hdr.dt_size)) goto fail;
    }

    if(write(fd, "SEANDROIDENFORCE", 16) != 16) goto fail;
    close(fd);

    return 0;"""
            replace_exact(mkbootimg_c, old_close, new_close, "mkbootimg_seandroidenforce")
            print(f"Patched SEANDROIDENFORCE trailer in {mkbootimg_c}")

    omx_node_cpp = os.path.join(
        cm11_root,
        "frameworks", "av", "media", "libstagefright", "omx", "OMXNodeInstance.cpp",
    )
    if os.path.isfile(omx_node_cpp):
        with open(omx_node_cpp, "r", encoding="utf-8") as f:
            omx_txt = f.read()
        old_freenode = """#ifndef SKIP_CVE_2017_13154
    Mutex::Autolock _l(mLock);
#endif

    ALOGV("calling destroyComponentInstance");
    OMX_ERRORTYPE err = master->destroyComponentInstance(
            static_cast<OMX_COMPONENTTYPE *>(mHandle));
    ALOGV("destroyComponentInstance returned err %d", err);

    mHandle = NULL;

    if (err != OMX_ErrorNone) {
        ALOGE("FreeHandle FAILED with error 0x%08x.", err);
    }

    mOwner->invalidateNodeID(mNodeID);
    mNodeID = NULL;

    ALOGV("OMXNodeInstance going away.");
    delete this;"""
        new_freenode = """    OMX_ERRORTYPE err;
    {
#ifndef SKIP_CVE_2017_13154
        Mutex::Autolock _l(mLock);
#endif

        ALOGV("calling destroyComponentInstance");
        err = master->destroyComponentInstance(
                static_cast<OMX_COMPONENTTYPE *>(mHandle));
        ALOGV("destroyComponentInstance returned err %d", err);

        mHandle = NULL;

        if (err != OMX_ErrorNone) {
            ALOGE("FreeHandle FAILED with error 0x%08x.", err);
        }

        mOwner->invalidateNodeID(mNodeID);
        mNodeID = NULL;
    }

    ALOGV("OMXNodeInstance going away.");
    delete this;"""
        if "OMX_ERRORTYPE err;\n    {" not in omx_txt:
            replace_exact(omx_node_cpp, old_freenode, new_freenode, "omx_freenode_unlock_before_delete")
            print(f"Patched OMXNodeInstance::freeNode unlock-before-delete in {omx_node_cpp}")

    patch_torch(cm11_root)
    patch_modern_tls(cm11_root)


def patch_modern_tls(cm11_root):
    runtime_init = os.path.join(
        cm11_root,
        "frameworks", "base", "core", "java",
        "com", "android", "internal", "os", "RuntimeInit.java",
    )
    if os.path.isfile(runtime_init):
        with open(runtime_init, "r", encoding="utf-8") as f:
            ri_txt = f.read()
        if "installModernConscrypt" not in ri_txt:
            old_anchor = """        /*
         * Wire socket tagging to traffic stats.
         */
        NetworkManagementSocketTagger.install();"""
            new_block = """        /*
         * Wire socket tagging to traffic stats.
         */
        NetworkManagementSocketTagger.install();

        installModernConscrypt();"""
            replace_exact(runtime_init, old_anchor, new_block, "runtime_init_call_conscrypt")

            old_tail = """        initialized = true;
    }"""
            new_tail = """        initialized = true;
    }

    private static void installModernConscrypt() {
        if (!SystemProperties.getBoolean("persist.kktls.conscrypt", true)) {
            return;
        }
        try {
            Class<?> conscryptCls = Class.forName("org.conscrypt.Conscrypt");
            Method newProvider = conscryptCls.getMethod("newProvider");
            java.security.Provider provider = (java.security.Provider) newProvider.invoke(null);
            java.security.Security.insertProviderAt(provider, 1);
            java.security.Security.setProperty("ssl.SocketFactory.provider", "");
            java.security.Security.setProperty("ssl.ServerSocketFactory.provider", "");
        } catch (Throwable t) {
            Slog.w(TAG, "Failed to install modern Conscrypt TLS provider", t);
        }
    }"""
            replace_exact(runtime_init, old_tail, new_tail, "runtime_init_install_conscrypt")
            print(f"Patched post-fork Conscrypt TLS 1.3 registration in {runtime_init}")

    scsf_java = os.path.join(
        cm11_root,
        "frameworks", "base", "core", "java",
        "android", "net", "SSLCertificateSocketFactory.java",
    )
    if os.path.isfile(scsf_java):
        with open(scsf_java, "r", encoding="utf-8") as f:
            sc_txt = f.read()
        if "javax.net.ssl.SSLContext.getInstance" not in sc_txt:
            old_make = """    private SSLSocketFactory makeSocketFactory(
            KeyManager[] keyManagers, TrustManager[] trustManagers) {
        try {
            OpenSSLContextImpl sslContext = new OpenSSLContextImpl();
            sslContext.engineInit(keyManagers, trustManagers, null);
            sslContext.engineGetClientSessionContext().setPersistentCache(mSessionCache);
            return sslContext.engineGetSocketFactory();
        } catch (KeyManagementException e) {
            Log.wtf(TAG, e);
            return (SSLSocketFactory) SSLSocketFactory.getDefault();  // Fallback
        }
    }"""
            new_make = """    private SSLSocketFactory makeSocketFactory(
            KeyManager[] keyManagers, TrustManager[] trustManagers) {
        try {
            javax.net.ssl.SSLContext sslContext = javax.net.ssl.SSLContext.getInstance("TLS");
            sslContext.init(keyManagers, trustManagers, null);
            javax.net.ssl.SSLSessionContext sessionCtx = sslContext.getClientSessionContext();
            if (sessionCtx instanceof com.android.org.conscrypt.ClientSessionContext) {
                ((com.android.org.conscrypt.ClientSessionContext) sessionCtx)
                        .setPersistentCache(mSessionCache);
            }
            return sslContext.getSocketFactory();
        } catch (Exception e) {
            Log.wtf(TAG, e);
            return (SSLSocketFactory) SSLSocketFactory.getDefault();  // Fallback
        }
    }"""
            replace_exact(scsf_java, old_make, new_make, "scsf_use_default_tls_context")
            print(f"Patched SSLCertificateSocketFactory to use active TLS provider in {scsf_java}")

    native_crypto = os.path.join(
        cm11_root,
        "libcore", "crypto", "src", "main", "java",
        "org", "conscrypt", "NativeCrypto.java",
    )
    if os.path.isfile(native_crypto):
        with open(native_crypto, "r", encoding="utf-8") as f:
            nc_txt = f.read()
        old_protos = """    public static String[] getDefaultProtocols() {
        return new String[] { SUPPORTED_PROTOCOL_SSLV3,
                              SUPPORTED_PROTOCOL_TLSV1,
        };
    }"""
        new_protos = """    public static String[] getDefaultProtocols() {
        return new String[] { SUPPORTED_PROTOCOL_TLSV1,
                              SUPPORTED_PROTOCOL_TLSV1_1,
                              SUPPORTED_PROTOCOL_TLSV1_2,
        };
    }"""
        if old_protos in nc_txt:
            replace_exact(native_crypto, old_protos, new_protos, "libcore_default_tls12")
            print(f"Patched libcore NativeCrypto.getDefaultProtocols() to TLS 1.2 in {native_crypto}")


def patch_torch(cm11_root):
    torch_dir = os.path.join(cm11_root, "packages", "apps", "Torch")
    if not os.path.isdir(torch_dir):
        return

    cfg_xml = os.path.join(torch_dir, "res", "values", "config.xml")
    with open(cfg_xml, "r", encoding="utf-8") as f:
        cfg_txt = f.read()
    if "flashDevice2" not in cfg_txt:
        replace_exact(
            cfg_xml,
            """    <!-- Full path to the sysfs toggle -->
    <string name="flashDevice">/sys/class/leds/flashlight/brightness</string>
    <!-- Full path to the sysfs luminosity -->
    <string name="flashDeviceLuminosity"></string>""",
            """    <!-- Full path to the sysfs toggle -->
    <string name="flashDevice">/sys/class/leds/flashlight/brightness</string>
    <!-- Full path to the optional second sysfs flash -->
    <string name="flashDevice2"></string>
    <!-- Full path to the sysfs luminosity -->
    <string name="flashDeviceLuminosity"></string>""",
            "torch_config_flashDevice2",
        )
        replace_exact(
            cfg_xml,
            """    <!-- Highest setting, leave -1 if it doesn't exist -->
    <integer name="valueDeathRay">3</integer>""",
            """    <!-- Highest setting, leave -1 if it doesn't exist -->
    <integer name="valueDeathRay">3</integer>
    <!-- Optional second flash settings -->
    <integer name="valueSecondOn">1</integer>
    <integer name="valueSecondHigh">100</integer>""",
            "torch_config_second_values",
        )

    str_xml = os.path.join(torch_dir, "res", "values", "strings.xml")
    with open(str_xml, "r", encoding="utf-8") as f:
        str_txt = f.read()
    if "label_second_flash" not in str_txt:
        replace_exact(
            str_xml,
            '    <string name="label_high">High brightness</string>',
            '    <string name="label_high">High brightness</string>\n'
            '    <string name="label_second_flash">Second flash</string>',
            "torch_strings_second_flash",
        )

    menu_xml = os.path.join(torch_dir, "res", "menu", "main.xml")
    with open(menu_xml, "r", encoding="utf-8") as f:
        menu_txt = f.read()
    if "action_second_flash" not in menu_txt:
        replace_exact(
            menu_xml,
            """    <item
        android:id="@+id/action_high_brightness"
        android:title="@string/label_high"
        android:showAsAction="never"
        android:checkable="true" />
</menu>""",
            """    <item
        android:id="@+id/action_high_brightness"
        android:title="@string/label_high"
        android:showAsAction="never"
        android:checkable="true" />
    <item
        android:id="@+id/action_second_flash"
        android:title="@string/label_second_flash"
        android:showAsAction="never"
        android:checkable="true" />
</menu>""",
            "torch_menu_second_flash",
        )

    manifest_xml = os.path.join(torch_dir, "AndroidManifest.xml")
    with open(manifest_xml, "r", encoding="utf-8") as f:
        manifest_txt = f.read()
    if "configChanges" not in manifest_txt:
        replace_exact(
            manifest_xml,
            """        <activity android:name=".MainActivity"
                  android:label="@string/app_name"
                  android:launchMode="singleTask"
                  android:theme="@style/AppTheme.Translucent">""",
            """        <activity android:name=".MainActivity"
                  android:label="@string/app_name"
                  android:launchMode="singleTask"
                  android:configChanges="orientation|screenSize|screenLayout|smallestScreenSize|keyboardHidden"
                  android:theme="@style/AppTheme.Translucent">""",
            "torch_manifest_config_changes",
        )

    fd_java = os.path.join(torch_dir, "src", "net", "cactii", "flash2", "FlashDevice.java")
    with open(fd_java, "r", encoding="utf-8") as f:
        fd_txt = f.read()
    if "mFlashDevice2" not in fd_txt:
        replace_exact(
            fd_java,
            "import java.io.FileWriter;",
            "import java.io.File;\nimport java.io.FileWriter;",
            "torch_fd_import_file",
        )
        replace_exact(
            fd_java,
            """    private static String mFlashDevice;
    private static String mFlashDeviceLuminosity;
    private static String mFlashDeviceLuminosity2;""",
            """    private static String mFlashDevice;
    private static String mFlashDevice2;
    private static String mFlashDeviceLuminosity;
    private static String mFlashDeviceLuminosity2;
    private static int mValueSecondOn;
    private static int mValueSecondHigh;""",
            "torch_fd_fields",
        )
        replace_exact(
            fd_java,
            "    private int mFlashMode = OFF;",
            "    private int mFlashMode = OFF;\n    private int mSecondFlashMode = OFF;",
            "torch_fd_second_mode_field",
        )
        replace_exact(
            fd_java,
            """        mFlashDevice = context.getResources().getString(R.string.flashDevice);
        mFlashDeviceLuminosity = context.getResources().getString(R.string.flashDeviceLuminosity);
        mFlashDeviceLuminosity2 = context.getResources().getString(R.string.flashDeviceLuminosity2);""",
            """        mFlashDevice = context.getResources().getString(R.string.flashDevice);
        mFlashDevice2 = context.getResources().getString(R.string.flashDevice2);
        mFlashDeviceLuminosity = context.getResources().getString(R.string.flashDeviceLuminosity);
        mFlashDeviceLuminosity2 = context.getResources().getString(R.string.flashDeviceLuminosity2);
        mValueSecondOn = context.getResources().getInteger(R.integer.valueSecondOn);
        mValueSecondHigh = context.getResources().getInteger(R.integer.valueSecondHigh);""",
            "torch_fd_ctor_second",
        )
        old_setflash_head = """    public synchronized void setFlashMode(int mode) {
        Log.d(MSG_TAG, "setFlashMode " + mode);

        if (mFlashMode == mode) return;

        try {
            int value = mode;
            switch (mode) {
                case DEATH_RAY:
                    if (mValueDeathRay >= 0) {
                        value = mValueDeathRay;
                    } else if (mValueHigh >= 0) {
                        value = mValueHigh;
                    } else {
                        value = 0;
                        Log.d(MSG_TAG,"Broken device configuration");
                    }
                    break;
                case ON:
                    if (mValueOn >= 0) {
                        value = mValueOn;
                    } else {
                        value = 0;
                        Log.d(MSG_TAG,"Broken device configuration");
                    }
                    break;
            }
            if (mUseCameraInterface) {
                if (mCamera == null) {
                    mCamera = initializeCamera();
                }
                if (value == OFF) {"""
        new_setflash_head = """    public boolean hasSecondFlash() {
        return !mUseCameraInterface && mFlashDevice2 != null && mFlashDevice2.length() > 0
                && new File(mFlashDevice2).exists();
    }

    private static void writeSysfs(String path, int val) throws IOException {
        FileWriter writer = null;
        try {
            writer = new FileWriter(path);
            writer.write(String.valueOf(val));
            writer.flush();
        } finally {
            if (writer != null) {
                try {
                    writer.close();
                } catch (IOException ignored) {
                }
            }
        }
    }

    public synchronized void setFlashMode(int mode) {
        if (mode == OFF) {
            setFlashModes(OFF, OFF);
        } else {
            setFlashModes(mode, OFF);
        }
    }

    public synchronized void setFlashModes(int mode, int secondMode) {
        if (!hasSecondFlash()) {
            secondMode = OFF;
        }
        if (mode != OFF && secondMode != OFF) {
            if (mSecondFlashMode == OFF) {
                mode = OFF;
            } else {
                secondMode = OFF;
            }
        }
        Log.d(MSG_TAG, "setFlashModes rear=" + mode + " second=" + secondMode);

        if (mFlashMode == mode && mSecondFlashMode == secondMode) return;

        try {
            int value = mode;
            switch (mode) {
                case DEATH_RAY:
                    if (mValueDeathRay >= 0) {
                        value = mValueDeathRay;
                    } else if (mValueHigh >= 0) {
                        value = mValueHigh;
                    } else {
                        value = 0;
                        Log.d(MSG_TAG,"Broken device configuration");
                    }
                    break;
                case HIGH:
                    if (mValueHigh >= 0) {
                        value = mValueHigh;
                    } else {
                        value = 0;
                        Log.d(MSG_TAG,"Broken device configuration");
                    }
                    break;
                case ON:
                    if (mValueOn >= 0) {
                        value = mValueOn;
                    } else {
                        value = 0;
                        Log.d(MSG_TAG,"Broken device configuration");
                    }
                    break;
                case OFF:
                    value = mValueOff;
                    break;
            }
            if (mUseCameraInterface) {
                if (mCamera == null) {
                    mCamera = initializeCamera();
                }
                if (mode == OFF) {"""
        replace_exact(fd_java, old_setflash_head, new_setflash_head, "torch_fd_setflashmodes_head")
        replace_exact(
            fd_java,
            """                    if (mode != OFF) {
                        onStartTorch(-1);
                    }

                    // Devices with just a sysfs toggle
                    if (mFlashDeviceWriter == null) {
                        mFlashDeviceWriter = new FileWriter(mFlashDevice);
                    }
                    // Write to sysfs only if not already on
                    if (mode != mFlashMode) {
                        mFlashDeviceWriter.write(String.valueOf(value));
                        mFlashDeviceWriter.flush();
                        if (mode != OFF && !mWakeLock.isHeld()) {
                            mWakeLock.acquire();
                        }
                    }
                    if (mode == OFF) {
                        mFlashDeviceWriter.close();
                        mFlashDeviceWriter = null;
                        if (mWakeLock.isHeld()) {
                            mWakeLock.release();
                        }
                    }
                }
            }
            mFlashMode = mode;
        } catch (IOException e) {
            if (mWakeLock.isHeld()) {
                mWakeLock.release();
            }
            throw new InitializationException("Can't open flash device", e);
        } finally {
            if (mode == OFF) {
                onStopTorch();
            }
        }""",
            """                    if (mode != OFF || secondMode != OFF) {
                        onStartTorch(-1);
                    }

                    if (mode == OFF && secondMode == OFF) {
                        if (mFlashMode != OFF) {
                            writeSysfs(mFlashDevice, mValueOff);
                        } else if (mSecondFlashMode != OFF && hasSecondFlash()) {
                            writeSysfs(mFlashDevice2, mValueOff);
                        }
                    } else if (secondMode != OFF) {
                        if (secondMode != mSecondFlashMode && hasSecondFlash()) {
                            int secondValue = (secondMode == DEATH_RAY || secondMode == HIGH)
                                    ? mValueSecondHigh : mValueSecondOn;
                            writeSysfs(mFlashDevice2, secondValue);
                        }
                    } else {
                        if (mode != mFlashMode) {
                            writeSysfs(mFlashDevice, value);
                        }
                    }
                    if (mode != OFF || secondMode != OFF) {
                        if (!mWakeLock.isHeld()) {
                            mWakeLock.acquire();
                        }
                    } else {
                        if (mWakeLock.isHeld()) {
                            mWakeLock.release();
                        }
                    }
                }
            }
            mFlashMode = mode;
            mSecondFlashMode = secondMode;
        } catch (IOException e) {
            if (mWakeLock.isHeld()) {
                mWakeLock.release();
            }
            throw new InitializationException("Can't open flash device", e);
        } finally {
            if (mode == OFF && secondMode == OFF) {
                onStopTorch();
            }
        }""",
            "torch_fd_setflashmodes_tail",
        )

    ts_java = os.path.join(torch_dir, "src", "net", "cactii", "flash2", "TorchService.java")
    with open(ts_java, "r", encoding="utf-8") as f:
        ts_txt = f.read()
    if "mSecondMode" not in ts_txt:
        replace_exact(
            ts_java,
            """    private int mFlashMode;
    private FlashDevice mFlashDevice;""",
            """    private int mFlashMode;
    private int mSecondMode;
    private FlashDevice mFlashDevice;""",
            "torch_ts_field",
        )
        replace_exact(
            ts_java,
            """        mFlashMode = intent.getBooleanExtra("bright", false)
                ? FlashDevice.DEATH_RAY : FlashDevice.ON;
        if (mUseCameraInterface) {
            // Devices with camera interface don't need constant refresh, so don't do
            // it in order to avoid the refresh from interfering with the synchronous
            // torch shutdown when starting the camera app
            setFlashModeOrStop();
        } else {
            mHandler.sendEmptyMessage(MSG_UPDATE_FLASH);
        }

        startForeground(getString(R.string.app_name).hashCode(), getNotification());
        updateState(true);""",
            """        boolean rearOn = intent.getBooleanExtra("rear", true);
        boolean secondOn = intent.getBooleanExtra("second", false);
        if (secondOn) {
            rearOn = false;
        }
        if (!rearOn && !secondOn) {
            stopSelf();
            return START_NOT_STICKY;
        }

        int activeMode = intent.getBooleanExtra("bright", false)
                ? FlashDevice.DEATH_RAY : FlashDevice.ON;
        mFlashMode = rearOn ? activeMode : FlashDevice.OFF;
        mSecondMode = secondOn ? activeMode : FlashDevice.OFF;
        if (mUseCameraInterface) {
            // Devices with camera interface don't need constant refresh, so don't do
            // it in order to avoid the refresh from interfering with the synchronous
            // torch shutdown when starting the camera app
            if (!setFlashModeOrStop()) {
                return START_NOT_STICKY;
            }
        } else {
            mHandler.removeMessages(MSG_UPDATE_FLASH);
            if (!setFlashModeOrStop()) {
                return START_NOT_STICKY;
            }
            mHandler.sendEmptyMessageDelayed(MSG_UPDATE_FLASH, 100);
        }

        startForeground(getString(R.string.app_name).hashCode(), getNotification());
        updateState(rearOn, secondOn);""",
            "torch_ts_onstart",
        )
        replace_exact(
            ts_java,
            """        FlashDevice.instance(this).setFlashMode(FlashDevice.OFF);
        updateState(false);""",
            """        FlashDevice.instance(this).setFlashModes(FlashDevice.OFF, FlashDevice.OFF);
        updateState(false, false);""",
            "torch_ts_ondestroy",
        )
        replace_exact(
            ts_java,
            """    private void setFlashModeOrStop() {
        try {
            mFlashDevice.setFlashMode(mFlashMode);
        } catch (FlashDevice.InitializationException e) {
            Log.w(MSG_TAG, "Could not set flash mode " + mFlashMode, e);
            stopSelf();
        }
    }

    private void updateState(boolean on) {
        Intent intent = new Intent(TorchSwitch.TORCH_STATE_CHANGED);
        intent.putExtra("state", on ? 1 : 0);
        sendStickyBroadcast(intent);
    }""",
            """    private boolean setFlashModeOrStop() {
        try {
            mFlashDevice.setFlashModes(mFlashMode, mSecondMode);
            return true;
        } catch (FlashDevice.InitializationException e) {
            Log.w(MSG_TAG, "Could not set flash mode " + mFlashMode + "/" + mSecondMode, e);
            stopSelf();
            return false;
        }
    }

    private void updateState(boolean rearOn, boolean secondOn) {
        Intent intent = new Intent(TorchSwitch.TORCH_STATE_CHANGED);
        intent.putExtra("state", (rearOn || secondOn) ? 1 : 0);
        intent.putExtra("rear_state", rearOn ? 1 : 0);
        intent.putExtra("second_state", secondOn ? 1 : 0);
        sendStickyBroadcast(intent);
    }""",
            "torch_ts_helpers",
        )

    ma_java = os.path.join(torch_dir, "src", "net", "cactii", "flash2", "MainActivity.java")
    with open(ma_java, "r", encoding="utf-8") as f:
        ma_txt = f.read()
    if "mSecondOn" not in ma_txt:
        replace_exact(
            ma_java,
            """import android.app.Activity;
import android.app.AlertDialog;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.os.Bundle;""",
            """import android.app.ActionBar;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.ActivityManager.RunningServiceInfo;
import android.app.AlertDialog;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Bundle;""",
            "torch_ma_imports",
        )
        replace_exact(
            ma_java,
            "import android.widget.ImageView;",
            "import android.widget.ImageView;\n\nimport java.util.List;",
            "torch_ma_import_list",
        )
        replace_exact(
            ma_java,
            """    private boolean mBright;
    private boolean mTorchOn;

    // Preferences
    private SharedPreferences mPrefs;

    private boolean mHasBrightSetting = false;

    private float mFullScreenScale;

    private ImageView mLightbulb, mLightbulbOn;
    private ImageView mBackgroundShape;

    private final BroadcastReceiver mStateReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (intent.getAction().equals(TorchSwitch.TORCH_STATE_CHANGED)) {
                mTorchOn = intent.getIntExtra("state", 0) != 0;
                if (mTorchOn) {
                    onFlashOn();
                } else {
                    onFlashOff();
                }
            }
        }
    };

    private void onFlashOn() {
        if (mBackgroundShape == null) {
            return;
        }
        if (mFullScreenScale <= 0.0f) {
            mFullScreenScale = getMeasureScale();
        }
        getActionBar().hide();
        mBackgroundShape.animate()
                .scaleX(mFullScreenScale)
                .scaleY(mFullScreenScale)
                .setInterpolator(new AccelerateDecelerateInterpolator())
                .setDuration(ANIMATION_DURATION);
        mLightbulbOn.animate()
                .alpha(1f)
                .setDuration(ANIMATION_DURATION);
    }

    private void onFlashOff() {
        if (mBackgroundShape == null) {
            return;
        }
        getActionBar().show();
        mBackgroundShape.animate()
                .scaleX(1)
                .scaleY(1)
                .setInterpolator(new OvershootInterpolator())
                .setDuration(ANIMATION_DURATION);
        mLightbulbOn.animate()
                .alpha(0f)
                .setDuration(ANIMATION_DURATION);
    }""",
            """    private boolean mBright;
    private boolean mTorchOn;
    private boolean mSecondOn;

    // Preferences
    private SharedPreferences mPrefs;

    private boolean mHasBrightSetting = false;
    private boolean mHasSecondFlash = false;
    private boolean mReceiverRegistered = false;
    private boolean mVisualReady = false;

    private float mFullScreenScale;

    private ImageView mLightbulb, mLightbulbOn;
    private ImageView mBackgroundShape;

    private final BroadcastReceiver mStateReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (intent.getAction().equals(TorchSwitch.TORCH_STATE_CHANGED)) {
                boolean prevAny = mTorchOn || mSecondOn;
                boolean prevSecond = mSecondOn;
                boolean anyOn = intent.getIntExtra("state", 0) != 0;
                if (anyOn && !isTorchServiceRunning()) {
                    mTorchOn = false;
                    mSecondOn = false;
                    syncFlashUi(prevAny, prevSecond, false);
                    return;
                }
                boolean rearOn = intent.getIntExtra("rear_state", anyOn ? 1 : 0) != 0;
                boolean secondOn = intent.getIntExtra("second_state", 0) != 0;
                if (secondOn) {
                    rearOn = false;
                }
                mTorchOn = rearOn;
                mSecondOn = secondOn;
                syncFlashUi(prevAny, prevSecond, mVisualReady);
            }
        }
    };

    private void updateActionBarState() {
        ActionBar ab = getActionBar();
        if (ab != null) {
            ab.show();
            ab.setSubtitle(mSecondOn ? getString(R.string.label_second_flash) : null);
        }
    }

    private void syncFlashUi(boolean prevAny, boolean prevSecond, boolean animate) {
        boolean nowAny = mTorchOn || mSecondOn;
        updateActionBarState();
        invalidateOptionsMenu();
        if (!mVisualReady || prevAny != nowAny) {
            updateFlashVisual(animate);
            mVisualReady = true;
        } else if (prevSecond != mSecondOn) {
            updateActionBarState();
        }
    }

    private void updateFlashVisual(final boolean animate) {
        if (mBackgroundShape == null || mLightbulbOn == null) {
            return;
        }
        final Runnable apply = new Runnable() {
            @Override
            public void run() {
                int w = mBackgroundShape.getWidth();
                int h = mBackgroundShape.getHeight();
                if (w <= 0 || h <= 0) {
                    return;
                }
                boolean flashOn = mTorchOn || mSecondOn;
                mFullScreenScale = getMeasureScale();
                float targetScale = flashOn ? mFullScreenScale : 1f;
                float targetAlpha = flashOn ? 1f : 0f;
                mBackgroundShape.animate().cancel();
                mLightbulbOn.animate().cancel();
                mBackgroundShape.setPivotX(w * 0.5f);
                mBackgroundShape.setPivotY(h * 0.5f);
                if (animate) {
                    mBackgroundShape.animate()
                            .scaleX(targetScale)
                            .scaleY(targetScale)
                            .setInterpolator(flashOn
                                    ? new AccelerateDecelerateInterpolator()
                                    : new OvershootInterpolator())
                            .setDuration(ANIMATION_DURATION);
                    mLightbulbOn.animate()
                            .alpha(targetAlpha)
                            .setDuration(ANIMATION_DURATION);
                } else {
                    mBackgroundShape.setScaleX(targetScale);
                    mBackgroundShape.setScaleY(targetScale);
                    mLightbulbOn.setAlpha(targetAlpha);
                }
            }
        };
        if (mBackgroundShape.getWidth() > 0 && mBackgroundShape.getHeight() > 0) {
            apply.run();
        } else {
            mBackgroundShape.post(apply);
        }
    }""",
            "torch_ma_fields",
        )
        replace_exact(
            ma_java,
            """        mTorchOn = false;

        mWidgetProvider = TorchWidgetProvider.getInstance();

        // Preferences
        mPrefs = PreferenceManager.getDefaultSharedPreferences(this);
        mBright = mPrefs.getBoolean("bright", false);

        mHasBrightSetting = getResources().getBoolean(R.bool.hasHighBrightness) &&
                !getResources().getBoolean(R.bool.useCameraInterface);

        mLightbulb.setOnClickListener(new OnClickListener() {
            @Override
            public void onClick(View v) {
                Intent intent = new Intent(TorchSwitch.TOGGLE_FLASHLIGHT);
                intent.putExtra("bright", mBright);
                intent.addFlags(Intent.FLAG_RECEIVER_FOREGROUND);
                sendBroadcast(intent);
            }
        });
    }""",
            """        mTorchOn = false;
        mSecondOn = false;

        mWidgetProvider = TorchWidgetProvider.getInstance();

        // Preferences
        mPrefs = PreferenceManager.getDefaultSharedPreferences(this);
        mBright = mPrefs.getBoolean("bright", false);

        mHasBrightSetting = getResources().getBoolean(R.bool.hasHighBrightness) &&
                !getResources().getBoolean(R.bool.useCameraInterface);
        mHasSecondFlash = FlashDevice.instance(this).hasSecondFlash();

        mLightbulb.setOnClickListener(new OnClickListener() {
            @Override
            public void onClick(View v) {
                if (mTorchOn || mSecondOn) {
                    applyFlashState(false, false, mBright);
                } else {
                    applyFlashState(true, false, mBright);
                }
            }
        });
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        if (mBackgroundShape != null) {
            mBackgroundShape.post(new Runnable() {
                @Override
                public void run() {
                    updateFlashVisual(false);
                }
            });
        }
    }

    private boolean isTorchServiceRunning() {
        ActivityManager am = (ActivityManager) getSystemService(Context.ACTIVITY_SERVICE);
        if (am == null) {
            return false;
        }
        List<RunningServiceInfo> svcList = am.getRunningServices(100);
        if (svcList == null) {
            return false;
        }
        for (RunningServiceInfo serviceInfo : svcList) {
            ComponentName serviceName = serviceInfo.service;
            if (serviceName != null && (serviceName.getClassName().endsWith(".TorchService")
                    || serviceName.getClassName().endsWith(".RootTorchService"))) {
                return true;
            }
        }
        return false;
    }

    private void applyFlashState(boolean rearOn, boolean secondOn, boolean bright) {
        if (!mHasSecondFlash) {
            secondOn = false;
        }
        if (secondOn) {
            rearOn = false;
        }
        boolean prevAny = mTorchOn || mSecondOn;
        boolean prevSecond = mSecondOn;
        Intent serviceIntent = new Intent(this, TorchService.class);
        if (!rearOn && !secondOn) {
            stopService(serviceIntent);
        } else {
            serviceIntent.putExtra("rear", rearOn);
            serviceIntent.putExtra("second", secondOn);
            serviceIntent.putExtra("bright", bright);
            startService(serviceIntent);
        }
        mTorchOn = rearOn;
        mSecondOn = secondOn;
        syncFlashUi(prevAny, prevSecond, true);
    }

    private void setHighBrightness(boolean enable) {
        if (enable && !mPrefs.contains("bright")) {
            mBright = false;
            invalidateOptionsMenu();
            openBrightDialog();
            return;
        }
        mBright = enable;
        mPrefs.edit().putBoolean("bright", enable).commit();
        invalidateOptionsMenu();
        if (mTorchOn || mSecondOn) {
            applyFlashState(mTorchOn, mSecondOn, mBright);
        }
    }""",
            "torch_ma_oncreate_helpers",
        )
        replace_exact(
            ma_java,
            """    @Override
    public void onPause() {
        updateWidget();
        unregisterReceiver(mStateReceiver);
        super.onPause();
    }""",
            """    @Override
    public void onPause() {
        updateWidget();
        if (mReceiverRegistered) {
            unregisterReceiver(mStateReceiver);
            mReceiverRegistered = false;
        }
        super.onPause();
    }""",
            "torch_ma_onpause",
        )
        replace_exact(
            ma_java,
            """    @Override
    public void onResume() {
        updateWidget();
        registerReceiver(mStateReceiver, new IntentFilter(TorchSwitch.TORCH_STATE_CHANGED));
        super.onResume();
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        getMenuInflater().inflate(R.menu.main, menu);

        MenuItem brightness = menu.findItem(R.id.action_high_brightness);
        if (mHasBrightSetting) {
            brightness.setChecked(mBright);
        } else {
            brightness.setVisible(false);
        }
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem menuItem) {
        if (menuItem.getItemId() == R.id.action_about) {
            openAboutDialog();
            return true;
        } else if (menuItem.getItemId() == R.id.action_high_brightness) {
            boolean isChecked = false;
            menuItem.setChecked(isChecked = !menuItem.isChecked());
            if (isChecked && !mPrefs.contains("bright")) {
                // reverse reverse!
                menuItem.setChecked(!isChecked);
                openBrightDialog();
            } else if (isChecked) {
                mBright = true;
                mPrefs.edit().putBoolean("bright", true).commit();
            } else {
                mBright = false;
                mPrefs.edit().putBoolean("bright", false).commit();
            }
            return true;
        }
        return false;
    }""",
            """    @Override
    public void onResume() {
        super.onResume();
        updateWidget();
        boolean running = isTorchServiceRunning();
        Intent sticky = registerReceiver(mStateReceiver,
                new IntentFilter(TorchSwitch.TORCH_STATE_CHANGED));
        mReceiverRegistered = true;
        boolean prevAny = mTorchOn || mSecondOn;
        boolean prevSecond = mSecondOn;
        if (!running) {
            if (sticky != null && sticky.getIntExtra("state", 0) != 0) {
                Intent clearIntent = new Intent(TorchSwitch.TORCH_STATE_CHANGED);
                clearIntent.putExtra("state", 0);
                clearIntent.putExtra("rear_state", 0);
                clearIntent.putExtra("second_state", 0);
                sendStickyBroadcast(clearIntent);
            }
            mTorchOn = false;
            mSecondOn = false;
            syncFlashUi(prevAny, prevSecond, false);
        } else if (sticky != null) {
            boolean anyOn = sticky.getIntExtra("state", 0) != 0;
            boolean rearOn = sticky.getIntExtra("rear_state", anyOn ? 1 : 0) != 0;
            boolean secondOn = sticky.getIntExtra("second_state", 0) != 0;
            if (secondOn) {
                rearOn = false;
            }
            mTorchOn = rearOn;
            mSecondOn = secondOn;
            syncFlashUi(prevAny, prevSecond, false);
        } else {
            mTorchOn = true;
            mSecondOn = false;
            syncFlashUi(prevAny, prevSecond, false);
        }
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        getMenuInflater().inflate(R.menu.main, menu);
        return true;
    }

    @Override
    public boolean onPrepareOptionsMenu(Menu menu) {
        MenuItem brightness = menu.findItem(R.id.action_high_brightness);
        if (brightness != null) {
            if (mHasBrightSetting) {
                brightness.setVisible(true);
                brightness.setChecked(mBright);
            } else {
                brightness.setVisible(false);
            }
        }
        MenuItem secondItem = menu.findItem(R.id.action_second_flash);
        if (secondItem != null) {
            if (mHasSecondFlash) {
                secondItem.setVisible(true);
                secondItem.setChecked(mSecondOn);
            } else {
                secondItem.setVisible(false);
            }
        }
        return super.onPrepareOptionsMenu(menu);
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem menuItem) {
        if (menuItem.getItemId() == R.id.action_about) {
            openAboutDialog();
            return true;
        } else if (menuItem.getItemId() == R.id.action_high_brightness) {
            setHighBrightness(!mBright);
            return true;
        } else if (menuItem.getItemId() == R.id.action_second_flash) {
            applyFlashState(false, !mSecondOn, mBright);
            return true;
        }
        return false;
    }""",
            "torch_ma_menu",
        )
        replace_exact(
            ma_java,
            """                .setNegativeButton(R.string.brightwarn_negative, new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int whichButton) {
                    }
                })
                .setPositiveButton(R.string.brightwarn_accept, new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int whichButton) {
                        mBright = true;
                        mPrefs.edit().putBoolean("bright", true).commit();
                    }
                })""",
            """                .setNegativeButton(R.string.brightwarn_negative, new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int whichButton) {
                        mBright = false;
                        invalidateOptionsMenu();
                    }
                })
                .setPositiveButton(R.string.brightwarn_accept, new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int whichButton) {
                        mBright = true;
                        mPrefs.edit().putBoolean("bright", true).commit();
                        invalidateOptionsMenu();
                        if (mTorchOn || mSecondOn) {
                            applyFlashState(mTorchOn, mSecondOn, true);
                        }
                    }
                })""",
            "torch_ma_bright_dialog",
        )
    print(f"Applied Torch high-brightness & second-flash patches cleanly in {torch_dir}")


if __name__ == "__main__":
    main()

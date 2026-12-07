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

    replace_exact(
        hdr,
        "        kNumOutputBuffers = 2,",
        "        kNumOutputBuffers = 4,",
        "kNumOutputBuffers",
    )

    replace_exact(
        cpp,
        "      mDoDeinterlace(true),",
        "      mDoDeinterlace(false),",
        "disable_deinterlace",
    )

    replace_exact(
        cpp,
        "    def.nBufferSize = 1280 * 720 * 3 / 2; // 256 * 1024?",
        "    def.nBufferSize = 1920 * 1088 * 3 / 2;",
        "init_input_buffer_size",
    )

    replace_exact(
        cpp,
        "    avctx->workaround_bugs   = 1;",
        "    avctx->thread_count      = 4;\n"
        "    avctx->thread_type       = FF_THREAD_FRAME | FF_THREAD_SLICE;\n"
        "    avctx->workaround_bugs   = 1;",
        "enable_multithread_decode",
    )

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

    mkbootimg_c = os.path.join(cm11_root, "system", "core", "mkbootimg", "mkbootimg.c")
    if os.path.isfile(mkbootimg_c):
        with open(mkbootimg_c, "r", encoding="utf-8") as f:
            mk_txt = f.read()
        if "SEANDROIDENFORCE" not in mk_txt:
            old_close = """    if(write_padding(fd, pagesize, hdr.dt_size)) goto fail;

    return 0;"""
            new_close = """    if(write_padding(fd, pagesize, hdr.dt_size)) goto fail;

    if(write(fd, "SEANDROIDENFORCE", 16) != 16) goto fail;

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
        if old_freenode in omx_txt:
            replace_exact(omx_node_cpp, old_freenode, new_freenode, "omx_freenode_unlock_before_delete")
            print(f"Patched OMXNodeInstance::freeNode unlock-before-delete in {omx_node_cpp}")


if __name__ == "__main__":
    main()

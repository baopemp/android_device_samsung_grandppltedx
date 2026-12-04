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


if __name__ == "__main__":
    main()

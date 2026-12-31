#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>

#define DP_COLOR_I420 0x03140848
#define DP_COLOR_YV12 0x03140868
#define OMX_ErrorNone 0x00000000U
#define OMX_ErrorNoMore 0x8000100EU

typedef int (*fn_setDstBuffer_va_mva)(void *self, void **va, void **mva, unsigned int *size, unsigned int num);
typedef int (*fn_setDstBuffer_va)(void *self, void **va, unsigned int *size, unsigned int num);
typedef int (*fn_setDstConfig_full)(void *self, int width, int height, int yPitch, int uvPitch,
                                    int format, int profile, int field, void *roi, int secure, int doFlush);
typedef uint32_t (*fn_query_profile_level)(void *self, uint32_t codec, void *param,
                                           void *prof_tbl, uint32_t prof_cnt,
                                           void *lvl_tbl, uint32_t lvl_cnt);

struct omx_profile_level_param {
    uint32_t nSize;
    uint32_t nVersion;
    uint32_t nPortIndex;
    uint32_t eProfile;
    uint32_t eLevel;
    uint32_t nProfileIndex;
};

static __thread int g_has_dst = 0;
static __thread int g_dst_has_mva = 0;
static __thread void *g_dst_va0 = NULL;
static __thread void *g_dst_mva0 = NULL;

static void *resolve_in(const char *lib, const char *sym) {
    void *h = dlopen(lib, RTLD_NOW | RTLD_NOLOAD);
    void *p = h ? dlsym(h, sym) : NULL;
    return p ? p : dlsym(RTLD_NEXT, sym);
}

int _ZN10MtkOmxVdec9WaitFenceEP20OMX_BUFFERHEADERTYPE8OMX_BOOL(void *self, void *hdr, int wait) {
    (void)self;
    (void)hdr;
    (void)wait;
    return 1;
}

uint32_t _ZN10MtkOmxVdec22QureyVideoProfileLevelEjP32OMX_VIDEO_PARAM_PROFILELEVELTYPEP26MTK_VDEC_PROFILE_MAP_ENTRYjP24MTK_VDEC_LEVEL_MAP_ENTRYj(
        void *self, uint32_t codec, void *param,
        void *prof_tbl, uint32_t prof_cnt,
        void *lvl_tbl, uint32_t lvl_cnt) {
    static fn_query_profile_level real_fn = NULL;
    if (param && prof_cnt == 7 && lvl_cnt == 16) {
        struct omx_profile_level_param *p = (struct omx_profile_level_param *)param;
        static const uint32_t kAvcProfiles[3] = { 0x01U, 0x02U, 0x08U };
        if (p->nProfileIndex < 3U) {
            p->eProfile = kAvcProfiles[p->nProfileIndex];
            p->eLevel = 0x4000U;
            return OMX_ErrorNone;
        }
        return OMX_ErrorNoMore;
    }
    if (!real_fn) {
        real_fn = (fn_query_profile_level)resolve_in("libMtkOmxVdecEx.so",
            "_ZN10MtkOmxVdec22QureyVideoProfileLevelEjP32OMX_VIDEO_PARAM_PROFILELEVELTYPEP26MTK_VDEC_PROFILE_MAP_ENTRYjP24MTK_VDEC_LEVEL_MAP_ENTRYj");
    }
    return real_fn ? real_fn(self, codec, param, prof_tbl, prof_cnt, lvl_tbl, lvl_cnt) : OMX_ErrorNoMore;
}

int _ZN12DpBlitStream12setDstBufferEPPvS1_Pjj(void *self, void **va, void **mva, unsigned int *size, unsigned int num) {
    static fn_setDstBuffer_va_mva real_fn = NULL;
    if (!real_fn) real_fn = (fn_setDstBuffer_va_mva)resolve_in("libdpframework.so", "_ZN12DpBlitStream12setDstBufferEPPvS1_Pjj");
    if (num == 3 && va && size && va[0]) {
        g_has_dst = 1;
        g_dst_has_mva = (mva != NULL && mva[0] != NULL);
        g_dst_va0 = va[0];
        g_dst_mva0 = mva ? mva[0] : NULL;
    } else {
        g_has_dst = 0;
    }
    return real_fn ? real_fn(self, va, mva, size, num) : -1;
}

int _ZN12DpBlitStream12setDstBufferEPPvPjj(void *self, void **va, unsigned int *size, unsigned int num) {
    static fn_setDstBuffer_va real_fn = NULL;
    if (!real_fn) real_fn = (fn_setDstBuffer_va)resolve_in("libdpframework.so", "_ZN12DpBlitStream12setDstBufferEPPvPjj");
    if (num == 3 && va && size && va[0]) {
        g_has_dst = 1;
        g_dst_has_mva = 0;
        g_dst_va0 = va[0];
        g_dst_mva0 = NULL;
    } else {
        g_has_dst = 0;
    }
    return real_fn ? real_fn(self, va, size, num) : -1;
}

int _ZN12DpBlitStream12setDstConfigEiiii13DP_COLOR_ENUM15DP_PROFILE_ENUM17DpInterlaceFormatP6DpRect8DpSecureb(
        void *self, int width, int height, int yPitch, int uvPitch,
        int format, int profile, int field, void *roi, int secure, int doFlush) {
    static fn_setDstConfig_full real_cfg = NULL;
    static fn_setDstBuffer_va_mva real_buf_mva = NULL;
    static fn_setDstBuffer_va real_buf = NULL;
    if (!real_cfg) real_cfg = (fn_setDstConfig_full)resolve_in("libdpframework.so", "_ZN12DpBlitStream12setDstConfigEiiii13DP_COLOR_ENUM15DP_PROFILE_ENUM17DpInterlaceFormatP6DpRect8DpSecureb");
    if (!real_buf_mva) real_buf_mva = (fn_setDstBuffer_va_mva)resolve_in("libdpframework.so", "_ZN12DpBlitStream12setDstBufferEPPvS1_Pjj");
    if (!real_buf) real_buf = (fn_setDstBuffer_va)resolve_in("libdpframework.so", "_ZN12DpBlitStream12setDstBufferEPPvPjj");

    if ((format == DP_COLOR_YV12 || format == DP_COLOR_I420) && width > 0 && height > 0) {
        int y_stride = (yPitch > 0) ? ((yPitch + 15) & ~15) : ((width + 15) & ~15);
        int c_stride = ((y_stride / 2) + 15) & ~15;
        format = DP_COLOR_YV12;
        if (c_stride != uvPitch && g_has_dst && g_dst_va0) {
            unsigned int y_sz = (unsigned int)y_stride * (unsigned int)height;
            unsigned int c_sz = (unsigned int)c_stride * (unsigned int)(height / 2);
            void *va_arr[3] = {
                g_dst_va0,
                (uint8_t *)g_dst_va0 + y_sz,
                (uint8_t *)g_dst_va0 + y_sz + c_sz
            };
            unsigned int sz_arr[3] = { y_sz, c_sz, c_sz };
            if (g_dst_has_mva && g_dst_mva0 && real_buf_mva) {
                void *mva_arr[3] = {
                    g_dst_mva0,
                    (uint8_t *)g_dst_mva0 + y_sz,
                    (uint8_t *)g_dst_mva0 + y_sz + c_sz
                };
                real_buf_mva(self, va_arr, mva_arr, sz_arr, 3);
            } else if (real_buf) {
                real_buf(self, va_arr, sz_arr, 3);
            }
            yPitch = y_stride;
            uvPitch = c_stride;
        }
    }
    g_has_dst = 0;
    return real_cfg ? real_cfg(self, width, height, yPitch, uvPitch, format, profile, field, roi, secure, doFlush) : -1;
}

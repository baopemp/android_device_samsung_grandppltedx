#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/system_properties.h>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "mtk_ril_shim", __VA_ARGS__)

static int is_rild2(void) {
    static int cached = -1;
    if (cached < 0) {
        const char *slot = getenv("GRANDPPLTEDX_RIL_SLOT");
        if (slot && strcmp(slot, "2") == 0) {
            cached = 1;
        } else {
            const char *lp = getenv("LD_LIBRARY_PATH");
            cached = (lp && strstr(lp, "rild2") != NULL) ? 1 : 0;
        }
    }
    return cached;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type) {
    static int (*real_init)(pthread_mutexattr_t *) = NULL;
    static int (*real_settype)(pthread_mutexattr_t *, int) = NULL;
    if (!real_init) real_init = dlsym(RTLD_NEXT, "pthread_mutexattr_init");
    if (!real_settype) real_settype = dlsym(RTLD_NEXT, "pthread_mutexattr_settype");
    if (attr && real_init) real_init(attr);
    return real_settype ? real_settype(attr, type) : 0;
}

uint16_t *strdup8to16(const char *s, size_t *out_len) {
    if (!s) { if (out_len) *out_len = 0; return NULL; }
    size_t n = strlen(s);
    uint16_t *dst = (uint16_t *)malloc((n + 1) * sizeof(uint16_t));
    if (!dst) return NULL;
    for (size_t i = 0; i < n; i++) dst[i] = (uint8_t)s[i];
    dst[n] = 0;
    if (out_len) *out_len = n;
    return dst;
}

char *strndup16to8(const uint16_t *s, size_t n) {
    if (!s) return NULL;
    char *dst = (char *)malloc(n + 1);
    if (!dst) return NULL;
    size_t i = 0;
    for (; i < n && s[i]; i++) dst[i] = (char)(s[i] & 0x7f);
    dst[i] = 0;
    return dst;
}

char *strdup16to8(const uint16_t *s) {
    if (!s) return NULL;
    size_t n = 0;
    while (s[n]) n++;
    return strndup16to8(s, n);
}

typedef int (*ril_resp_fn)(int slotId, int responseType, int serial, int e, void *response, size_t responseLen);

int _ZN5radio24getIccCardStatusResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio24getIccCardStatusResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    if (response && responseLen == 440) {
        uint8_t fixed[280];
        const uint8_t *src = (const uint8_t *)response;
        memcpy(fixed, src, 24);
        for (int i = 0; i < 8; i++) {
            memcpy(fixed + 24 + i * 32, src + 24 + i * 52, 32);
        }
        const int32_t *hdr = (const int32_t *)fixed;
        LOGI("getIccCardStatusResponse slot=%d 440->280 state=%d pin=%d gsm=%d apps=%d",
             slotId, hdr[0], hdr[1], hdr[2], hdr[5]);
        return real_fn(slotId, responseType, serial, e, fixed, 280);
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

int _ZN5radio32getDataRegistrationStateResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio32getDataRegistrationStateResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    if (e == 0 && response && responseLen > 44 && (responseLen % 4) == 0) {
        responseLen = 44;
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

typedef struct {
    int32_t version;
    int32_t session;
    int32_t phase;
    int32_t rat;
    char logicalModemUuid[64];
    int32_t status;
} ril_radio_cap_t;

int _ZN5radio26getRadioCapabilityResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio26getRadioCapabilityResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    if (e != 0 || !response || responseLen != sizeof(ril_radio_cap_t)) {
        ril_radio_cap_t cap;
        memset(&cap, 0, sizeof(cap));
        cap.version = 1;
        cap.session = 0;
        cap.phase = 0;
        cap.rat = 0x0009CE0E;
        strncpy(cap.logicalModemUuid, is_rild2() ? "com.samsung.mtk.md1" : "com.samsung.mtk.md0", sizeof(cap.logicalModemUuid) - 1);
        cap.status = 1;
        LOGI("getRadioCapabilityResponse rild2=%d -> synthetic LTE cap rat=0x%x uuid=%s",
             is_rild2(), cap.rat, cap.logicalModemUuid);
        return real_fn(slotId, responseType, serial, 0, &cap, sizeof(cap));
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

static int s_applied_net_type = -1;
static int s_pending_net_type = -1;
static int s_last_allow_data = -1;

typedef void (*set_pref_fn)(void *sret, void *self, int32_t serial, int32_t netType);
typedef void (*set_allow_fn)(void *sret, void *self, int32_t serial, int32_t allow);

void _ZN9RadioImpl14setDataAllowedEib(void *sret, void *self, int32_t serial, int32_t allow) {
    static set_allow_fn real_allow = NULL;
    static set_pref_fn real_set_pref = NULL;
    if (!real_allow) real_allow = (set_allow_fn)dlsym(RTLD_NEXT, "_ZN9RadioImpl14setDataAllowedEib");
    if (!real_set_pref) {
        real_set_pref = (set_pref_fn)dlsym(RTLD_NEXT,
            "_ZN9RadioImpl23setPreferredNetworkTypeEiN7android8hardware5radio4V1_020PreferredNetworkTypeE");
    }
    int a = allow ? 1 : 0;
    if (real_allow) {
        real_allow(sret, self, serial, allow);
    } else if (sret) {
        memset(sret, 0, 24);
    }
    if (!a) {
        s_applied_net_type = -1;
    } else if (s_last_allow_data == 0 && s_applied_net_type != 9 && real_set_pref) {
        uint8_t dummy[24];
        s_pending_net_type = 9;
        LOGI("setDataAllowed rild2=%d allow 0->1 -> migrating 4G/3G baseband (netType=9)", is_rild2());
        real_set_pref(dummy, self, 0x70000000 | (serial & 0xffff), 9);
    }
    s_last_allow_data = a;
}

int _ZN5radio31setPreferredNetworkTypeResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio31setPreferredNetworkTypeResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    if (e == 0 && s_pending_net_type >= 0) {
        s_applied_net_type = s_pending_net_type;
        LOGI("setPreferredNetworkTypeResponse rild2=%d committed netType=%d", is_rild2(), s_applied_net_type);
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

static void dispatch_set_pref(void *sret, void *self, int32_t serial, int32_t netType) {
    static set_pref_fn real_set_pref = NULL;
    static ril_resp_fn real_set_resp = NULL;
    if (!real_set_pref) {
        real_set_pref = (set_pref_fn)dlsym(RTLD_NEXT,
            "_ZN9RadioImpl23setPreferredNetworkTypeEiN7android8hardware5radio4V1_020PreferredNetworkTypeE");
    }
    if (!real_set_resp) {
        real_set_resp = (ril_resp_fn)dlsym(RTLD_NEXT,
            "_ZN5radio31setPreferredNetworkTypeResponseEiii9RIL_ErrnoPvj");
    }
    if (netType == 9 || netType == 11 || netType == 12) {
        char dds[16] = {0};
        __system_property_get("ril.dds.command_slot", dds);
        int want_slot2 = (dds[0] == '1');
        if ((is_rild2() != want_slot2) && real_set_resp) {
            int32_t slotId = *(int32_t *)((char *)self + 4);
            LOGI("setPreferredNetworkType rild2=%d serial=%d netType=%d skipped (dds=%s) -> fast OK",
                 is_rild2(), serial, netType, dds);
            real_set_resp(slotId, 0, serial, 0, NULL, 0);
            if (sret) memset(sret, 0, 24);
            return;
        }
    }
    if (netType == s_applied_net_type && real_set_resp) {
        int32_t slotId = *(int32_t *)((char *)self + 4);
        LOGI("setPreferredNetworkType rild2=%d serial=%d netType=%d already applied -> fast OK",
             is_rild2(), serial, netType);
        real_set_resp(slotId, 0, serial, 0, NULL, 0);
        if (sret) memset(sret, 0, 24);
        return;
    }
    s_pending_net_type = netType;
    LOGI("setPreferredNetworkType rild2=%d serial=%d netType=%d -> forwarding", is_rild2(), serial, netType);
    if (real_set_pref) {
        real_set_pref(sret, self, serial, netType);
    } else if (sret) {
        memset(sret, 0, 24);
    }
}

void _ZN9RadioImpl23setPreferredNetworkTypeEiN7android8hardware5radio4V1_020PreferredNetworkTypeE(
    void *sret, void *self, int32_t serial, int32_t netType) {
    dispatch_set_pref(sret, self, serial, netType);
}

void _ZN9RadioImpl29setPreferredNetworkTypeBitmapEii(
    void *sret, void *self, int32_t serial, int32_t bitmap) {
    int has_lte = (bitmap & (0x04000 | 0x80000)) != 0;
    int has_wcdma = (bitmap & 0x08E08) != 0;
    int has_gsm = (bitmap & 0x10006) != 0;
    int32_t netType = 9;
    if (has_lte && has_wcdma && has_gsm) netType = 9;
    else if (has_lte && has_wcdma) netType = 12;
    else if (has_lte) netType = 11;
    else if (has_wcdma && has_gsm) netType = 0;
    else if (has_wcdma) netType = 2;
    else if (has_gsm) netType = 1;
    LOGI("setPreferredNetworkTypeBitmap rild2=%d bitmap=0x%x -> netType=%d", is_rild2(), bitmap, netType);
    dispatch_set_pref(sret, self, serial, netType);
}

int _ZN5radio28getAvailableNetworksResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio28getAvailableNetworksResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    if (e == 0 && response && responseLen >= 24 && (responseLen % 24) == 0) {
        size_t count = responseLen / 24;
        char **src = (char **)response;
        char **dst = (char **)malloc(count * 5 * sizeof(char *));
        if (dst) {
            for (size_t i = 0; i < count; i++) {
                dst[i * 5 + 0] = src[i * 6 + 0];
                dst[i * 5 + 1] = src[i * 6 + 1];
                dst[i * 5 + 2] = src[i * 6 + 2];
                dst[i * 5 + 3] = src[i * 6 + 3];
                dst[i * 5 + 4] = src[i * 6 + 4];
            }
            LOGI("getAvailableNetworksResponse rild2=%d %zu ops (6->5)", is_rild2(), count);
            int rc = real_fn(slotId, responseType, serial, e, dst, count * 20);
            free(dst);
            return rc;
        }
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

typedef void (*setup_data_call_fn)(
    void *sret, void *self, int32_t serial, int32_t radioTech,
    const void *profile, int32_t modemCognitive, int32_t roamingAllowed, int32_t isRoaming);

void _ZN9RadioImpl13setupDataCallEiN7android8hardware5radio4V1_015RadioTechnologyERKNS3_15DataProfileInfoEbbb(
    void *sret, void *self, int32_t serial, int32_t radioTech,
    const void *profile, int32_t modemCognitive, int32_t roamingAllowed, int32_t isRoaming) {
    static setup_data_call_fn real_fn = NULL;
    if (!real_fn) {
        real_fn = (setup_data_call_fn)dlsym(RTLD_NEXT,
            "_ZN9RadioImpl13setupDataCallEiN7android8hardware5radio4V1_015RadioTechnologyERKNS3_15DataProfileInfoEbbb");
    }
    if (!real_fn) {
        if (sret) memset(sret, 0, 24);
        return;
    }
    uint8_t copy[0x98];
    const void *use_profile = profile;
    if (profile) {
        int32_t pid = *(const int32_t *)((const uint8_t *)profile + 0x00);
        const char *apn = *(const char * const *)((const uint8_t *)profile + 0x08);
        if (apn && strcasecmp(apn, "ims") == 0 && pid != 2) {
            memcpy(copy, profile, sizeof(copy));
            *(int32_t *)(copy + 0x00) = 2;
            use_profile = copy;
            LOGI("setupDataCall rild2=%d apn=%s profileId %d->2 (IMS)", is_rild2(), apn, pid);
        }
    }
    real_fn(sret, self, serial, radioTech, use_profile, modemCognitive, roamingAllowed, isRoaming);
}

typedef struct {
    int32_t status;
    int32_t suggestedRetryTime;
    int32_t cid;
    int32_t active;
    char *type;
    char *ifname;
    char *addresses;
    char *dnses;
    char *gateways;
    char *pcscf;
    int32_t mtu;
} ril_data_call_v11_t;

static int is_valid_pcscf(const char *val) {
    if (!val || !val[0]) return 0;
    if (strcmp(val, "0.0.0.0") == 0) return 0;
    if (strcmp(val, "::") == 0) return 0;
    if (strcmp(val, "0:0:0:0:0:0:0:0") == 0) return 0;
    return 1;
}

static int dispatch_data_call_resp(
    ril_resp_fn real_fn, const char *tag,
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    if (e != 0 || !response || responseLen < 36) {
        return real_fn(slotId, responseType, serial, e, response, responseLen);
    }
    size_t elem_sz = 0;
    if ((responseLen % 44) == 0) elem_sz = 44;
    else if ((responseLen % 40) == 0) elem_sz = 40;
    else if ((responseLen % 36) == 0) elem_sz = 36;
    else {
        LOGI("%s unexpected responseLen=%zu", tag, responseLen);
        return real_fn(slotId, responseType, serial, e, response, responseLen);
    }

    size_t count = responseLen / elem_sz;
    ril_data_call_v11_t *out = (ril_data_call_v11_t *)calloc(count, sizeof(ril_data_call_v11_t));
    if (!out) return real_fn(slotId, responseType, serial, e, response, responseLen);

    char **allocs = (char **)calloc(count * 2, sizeof(char *));
    size_t n_alloc = 0;

    for (size_t i = 0; i < count; i++) {
        const uint8_t *src = (const uint8_t *)response + i * elem_sz;
        ril_data_call_v11_t *c = &out[i];
        memcpy(c, src, 36);
        if (elem_sz == 44) {
            c->pcscf = *(char * const *)(src + 36);
            c->mtu = *(const int32_t *)(src + 40);
        } else if (elem_sz == 40) {
            c->pcscf = NULL;
            c->mtu = *(const int32_t *)(src + 36);
        } else {
            c->pcscf = NULL;
            c->mtu = 0;
        }

        if (!c->ifname || !c->ifname[0]) continue;
        if (!c->pcscf || !c->pcscf[0]) {
            char pbuf[256];
            pbuf[0] = '\0';
            size_t plen = 0;
            int gsm_idx = (c->cid > 0) ? (c->cid - 1) : 0;
            const char *v_prefixes[2] = { "ril.pcscfv6", "ril.pcscfv4" };
            for (int f = 0; f < 2; f++) {
                for (int k = 0; k < 3; k++) {
                    char key[64], val[128];
                    snprintf(key, sizeof(key), "%s.gsm%d.%d", v_prefixes[f], gsm_idx, k);
                    val[0] = '\0';
                    __system_property_get(key, val);
                    if (!is_valid_pcscf(val)) {
                        snprintf(key, sizeof(key), "%s.%s.%d", v_prefixes[f], c->ifname, k);
                        val[0] = '\0';
                        __system_property_get(key, val);
                    }
                    if (is_valid_pcscf(val)) {
                        int n = snprintf(pbuf + plen, sizeof(pbuf) - plen, "%s%s", plen ? " " : "", val);
                        if (n > 0 && plen + (size_t)n < sizeof(pbuf)) plen += (size_t)n;
                    }
                }
            }
            if (plen > 0) {
                char *dup = strdup(pbuf);
                if (dup) {
                    c->pcscf = dup;
                    allocs[n_alloc++] = dup;
                }
            }
        }
        int is_v6 = (c->addresses && strchr(c->addresses, ':') != NULL);
        if (is_v6) {
            if (!c->gateways || !c->gateways[0] || strchr(c->gateways, '/') != NULL) {
                char *gw = strdup("fe80::2");
                if (gw) {
                    c->gateways = gw;
                    allocs[n_alloc++] = gw;
                }
            }
        }
        if (c->pcscf && c->pcscf[0]) {
            LOGI("%s len=%zu(sz=%zu) cid=%d if=%s gw=%s pcscf=[%s]",
                 tag, responseLen, elem_sz, c->cid, c->ifname,
                 c->gateways ? c->gateways : "", c->pcscf);
        }
    }

    int rc = real_fn(slotId, responseType, serial, e, out, count * sizeof(ril_data_call_v11_t));
    for (size_t i = 0; i < n_alloc; i++) free(allocs[i]);
    free(allocs);
    free(out);
    return rc;
}

int _ZN5radio21setupDataCallResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio21setupDataCallResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    return dispatch_data_call_resp(real_fn, "setupDataCallResponse", slotId, responseType, serial, e, response, responseLen);
}

int _ZN5radio23getDataCallListResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio23getDataCallListResponseEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    return dispatch_data_call_resp(real_fn, "getDataCallListResponse", slotId, responseType, serial, e, response, responseLen);
}

int _ZN5radio22dataCallListChangedIndEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio22dataCallListChangedIndEiii9RIL_ErrnoPvj");
    if (!real_fn) return 0;
    return dispatch_data_call_resp(real_fn, "dataCallListChangedInd", slotId, responseType, serial, e, response, responseLen);
}

typedef struct {
    const char *mBuffer;
    uint32_t mBufferPad;
    uint32_t mSize;
    uint32_t mOwnsBuffer;
} hidl_string_t;

static int b64_val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static size_t b64_decode(const char *in, size_t in_len, uint8_t *out, size_t out_cap) {
    uint32_t buf = 0;
    int bits = 0;
    size_t n = 0;
    for (size_t i = 0; i < in_len; i++) {
        int c = (unsigned char)in[i];
        if (c == '=' || c == '\r' || c == '\n' || c == ' ') continue;
        int v = b64_val(c);
        if (v < 0) return 0;
        buf = (buf << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (n < out_cap) out[n++] = (uint8_t)((buf >> bits) & 0xff);
        }
    }
    return n;
}

static size_t b64_encode(const uint8_t *in, size_t in_len, char *out, size_t out_cap) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;
    for (size_t i = 0; i < in_len; i += 3) {
        uint32_t v = ((uint32_t)in[i]) << 16;
        if (i + 1 < in_len) v |= ((uint32_t)in[i + 1]) << 8;
        if (i + 2 < in_len) v |= (uint32_t)in[i + 2];
        if (o + 4 >= out_cap) break;
        out[o++] = tbl[(v >> 18) & 63];
        out[o++] = tbl[(v >> 12) & 63];
        out[o++] = (i + 1 < in_len) ? tbl[(v >> 6) & 63] : '=';
        out[o++] = (i + 2 < in_len) ? tbl[v & 63] : '=';
    }
    out[o] = '\0';
    return o;
}

static int hex_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

typedef void (*req_sim_auth_fn)(
    void *sret, void *self, int32_t serial, int32_t authContext,
    const hidl_string_t *authData, const hidl_string_t *aid);

void _ZN9RadioImpl27requestIccSimAuthenticationEiiRKN7android8hardware11hidl_stringES4_(
    void *sret, void *self, int32_t serial, int32_t authContext,
    const hidl_string_t *authData, const hidl_string_t *aid) {
    static req_sim_auth_fn real_fn = NULL;
    if (!real_fn) {
        real_fn = (req_sim_auth_fn)dlsym(RTLD_NEXT,
            "_ZN9RadioImpl27requestIccSimAuthenticationEiiRKN7android8hardware11hidl_stringES4_");
    }
    if (!real_fn) {
        if (sret) memset(sret, 0, 24);
        return;
    }
    hidl_string_t hex_hs;
    char hex_buf[512];
    const hidl_string_t *use_data = authData;
    if (authData && authData->mBuffer && authData->mSize > 0 && authData->mSize < 300) {
        uint8_t raw[256];
        size_t raw_len = b64_decode(authData->mBuffer, authData->mSize, raw, sizeof(raw));
        if (raw_len > 0 && raw_len * 2 < sizeof(hex_buf)) {
            static const char hx[] = "0123456789ABCDEF";
            for (size_t i = 0; i < raw_len; i++) {
                hex_buf[i * 2] = hx[(raw[i] >> 4) & 0xf];
                hex_buf[i * 2 + 1] = hx[raw[i] & 0xf];
            }
            hex_buf[raw_len * 2] = '\0';
            hex_hs.mBuffer = hex_buf;
            hex_hs.mBufferPad = 0;
            hex_hs.mSize = (uint32_t)(raw_len * 2);
            hex_hs.mOwnsBuffer = 0;
            use_data = &hex_hs;
            LOGI("requestIccSimAuthentication ctx=%d b64(%u)->hex(%u)", authContext, authData->mSize, hex_hs.mSize);
        }
    }
    real_fn(sret, self, serial, authContext, use_data, aid);
}

typedef struct {
    int32_t sw1;
    int32_t sw2;
    char *simResponse;
} ril_sim_io_resp_t;

int _ZN5radio35requestIccSimAuthenticationResponseEiii9RIL_ErrnoPvj(
    int slotId, int responseType, int serial, int e, void *response, size_t responseLen) {
    static ril_resp_fn real_fn = NULL;
    if (!real_fn) {
        real_fn = (ril_resp_fn)dlsym(RTLD_NEXT, "_ZN5radio35requestIccSimAuthenticationResponseEiii9RIL_ErrnoPvj");
    }
    if (!real_fn) return 0;
    if (e == 0 && response && responseLen == sizeof(ril_sim_io_resp_t)) {
        ril_sim_io_resp_t *src = (ril_sim_io_resp_t *)response;
        if (src->simResponse && src->simResponse[0]) {
            size_t slen = strlen(src->simResponse);
            int all_hex = (slen >= 4 && (slen % 2) == 0 && slen <= 512);
            for (size_t i = 0; all_hex && i < slen; i++) {
                if (hex_val((unsigned char)src->simResponse[i]) < 0) all_hex = 0;
            }
            if (all_hex) {
                uint8_t raw[256];
                size_t rlen = slen / 2;
                for (size_t i = 0; i < rlen; i++) {
                    raw[i] = (uint8_t)((hex_val((unsigned char)src->simResponse[i * 2]) << 4) |
                                        hex_val((unsigned char)src->simResponse[i * 2 + 1]));
                }
                char b64[512];
                size_t blen = b64_encode(raw, rlen, b64, sizeof(b64));
                ril_sim_io_resp_t fixed = *src;
                fixed.simResponse = b64;
                LOGI("requestIccSimAuthenticationResponse sw=%02x%02x hex(%zu)->b64(%zu) tag=0x%02x",
                     src->sw1, src->sw2, slen, blen, raw[0]);
                return real_fn(slotId, responseType, serial, e, &fixed, sizeof(fixed));
            }
        }
    }
    return real_fn(slotId, responseType, serial, e, response, responseLen);
}

#include <stdint.h>
#include <stddef.h>
#include <string.h>

int _ZN7android11AudioSystem24getDeviceConnectionStateEjPKc(uint32_t device, const char *addr) {
    (void)device; (void)addr;
    return 0;
}

int _ZN7android11AudioSystem13setParametersEiRKNS_7String8E(int ioHandle, const void *keyValuePairs) {
    (void)ioHandle; (void)keyValuePairs;
    return 0;
}

void *_ZN7android11AudioSystem13getParametersEiRKNS_7String8E(void *ret_str8, int ioHandle, const void *keys) {
    (void)ioHandle; (void)keys;
    static const char empty[] = "";
    if (ret_str8) *(const char **)ret_str8 = empty;
    return ret_str8;
}

void _ZN7android9CallStackC1Ev(void *self) { (void)self; }
void _ZN7android9CallStackD1Ev(void *self) { (void)self; }
void _ZN7android9CallStack6updateEii(void *self, int ignoreDepth, int maxDepth) {
    (void)self; (void)ignoreDepth; (void)maxDepth;
}
void *_ZNK7android9CallStack8toStringEPKc(void *ret_str8, const void *self, const char *prefix) {
    (void)self; (void)prefix;
    static const char empty[] = "";
    if (ret_str8) *(const char **)ret_str8 = empty;
    return ret_str8;
}

void UCNV_FROM_U_CALLBACK_STOP_55(const void *context, void *args, const void *codeUnits,
                                  int32_t length, int32_t codePoint, int32_t reason, int32_t *err) {
    (void)context; (void)args; (void)codeUnits; (void)length; (void)codePoint; (void)reason; (void)err;
}
void UCNV_TO_U_CALLBACK_STOP_55(const void *context, void *args, const void *codeUnits,
                                int32_t length, int32_t reason, int32_t *err) {
    (void)context; (void)args; (void)codeUnits; (void)length; (void)reason; (void)err;
}
void *ucnv_open_55(const char *converterName, int32_t *err) {
    (void)converterName;
    if (err) *err = 0;
    return (void *)1;
}
void ucnv_close_55(void *cnv) { (void)cnv; }
void ucnv_setFromUCallBack_55(void *cnv, const void *newAction, const void *newContext,
                              const void **oldAction, const void **oldContext, int32_t *err) {
    (void)cnv; (void)newAction; (void)newContext;
    if (oldAction) *oldAction = 0;
    if (oldContext) *oldContext = 0;
    if (err) *err = 0;
}
void ucnv_setToUCallBack_55(void *cnv, const void *newAction, const void *newContext,
                            const void **oldAction, const void **oldContext, int32_t *err) {
    (void)cnv; (void)newAction; (void)newContext;
    if (oldAction) *oldAction = 0;
    if (oldContext) *oldContext = 0;
    if (err) *err = 0;
}
void ucnv_convertEx_55(void *targetCnv, void *sourceCnv, char **target, const char *targetLimit,
                       const char **source, const char *sourceLimit, void *pivotStart,
                       void **pivotSource, void **pivotTarget, const void *pivotLimit,
                       int8_t reset, int8_t flush, int32_t *err) {
    (void)targetCnv; (void)sourceCnv; (void)pivotStart; (void)pivotSource;
    (void)pivotTarget; (void)pivotLimit; (void)reset; (void)flush;
    if (target && *target && source && *source) {
        size_t slen = (size_t)(sourceLimit - *source);
        size_t tlen = (size_t)(targetLimit - *target);
        size_t n = slen < tlen ? slen : tlen;
        memcpy(*target, *source, n);
        *target += n;
        *source += n;
    }
    if (err) *err = 0;
}
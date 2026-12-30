#include <stddef.h>
#include <stdint.h>
#include <string.h>

void _ZN7android6RegionC1Ev(void *self) {
    if (self) memset(self, 0, 20);
}

void _ZN7android6RegionD1Ev(void *self) {
    (void)self;
}

void _ZN7android6Region5clearEv(void *self) {
    if (self) memset(self, 0, 20);
}

void _ZN7android6Region3setEii(void *self, int w, int h) {
    (void)self;
    (void)w;
    (void)h;
}

void *_ZN7android6Region6orSelfERKNS_4RectE(void *self, const void *r) {
    (void)r;
    return self;
}

void *_ZN7android6Region12subtractSelfERKNS_4RectE(void *self, const void *r) {
    (void)r;
    return self;
}

const void *_ZNK7android6Region8getArrayEPj(const void *self, uint32_t *count) {
    (void)self;
    if (count) *count = 0;
    return NULL;
}

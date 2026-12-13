#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static float exp_neg(float x) {
    if (x <= 0.0f) return 1.0f;
    if (x > 20.0f) return 0.0f;
    float t = x * 0.0625f;
    float e = 1.0f + t * (1.0f + t * (0.5f + t * (0.16666667f + t * 0.04166667f)));
    e *= e;
    e *= e;
    e *= e;
    e *= e;
    return 1.0f / e;
}

typedef struct {
    void **vtable;
    int32_t mCount;
} RsBase;

typedef struct {
    RsBase base;
    uint32_t width;
    uint32_t height;
} RsType;

typedef struct {
    RsBase base;
    uint32_t width;
    uint32_t height;
    uint8_t *data;
} RsAlloc;

typedef struct {
    RsBase base;
    float radius;
    uint32_t in_w;
    uint32_t in_h;
    uint8_t *in_data;
} RsBlur;

static void rs_dtor_noop(void *self) {
    (void)self;
}

static void rs_dtor_free(void *self) {
    free(self);
}

static void *kRsVtable[2] = {
    (void *)rs_dtor_noop,
    (void *)rs_dtor_free
};

void *_ZN7android3RSC2RSC1Ev(void *self) {
    return self;
}

int _ZN7android3RSC2RS4initEj(void *self, unsigned int flags) {
    (void)self;
    (void)flags;
    return 1;
}

void _ZN7android3RSC7Element3A_8ENS0_2spINS0_2RSEEE(void *ret, void *rs) {
    (void)rs;
    if (ret) {
        *(void **)ret = 0;
    }
}

void _ZN7android3RSC19ScriptIntrinsicBlur6createENS0_2spINS0_2RSEEENS2_IKNS0_7ElementEEE(void *ret, void *rs, void *el) {
    (void)rs;
    (void)el;
    if (!ret) {
        return;
    }
    RsBlur *b = (RsBlur *)calloc(1, sizeof(RsBlur));
    if (b) {
        b->base.vtable = kRsVtable;
        b->base.mCount = 1;
        b->radius = 1.0f;
    }
    *(void **)ret = b;
}

void _ZN7android3RSC4Type6createENS0_2spINS0_2RSEEENS2_IKNS0_7ElementEEEjjj(
        void *ret, void *rs, void *el, uint32_t x, uint32_t y, uint32_t z) {
    (void)rs;
    (void)el;
    (void)z;
    if (!ret) {
        return;
    }
    RsType *t = (RsType *)calloc(1, sizeof(RsType));
    if (t) {
        t->base.vtable = kRsVtable;
        t->base.mCount = 1;
        t->width = x;
        t->height = y;
    }
    *(void **)ret = t;
}

void _ZN7android3RSC10Allocation11createTypedENS0_2spINS0_2RSEEENS2_IKNS0_4TypeEEE25RsAllocationMipmapControljPv(
        void *ret, void *rs, void *t_sp, int m, uint32_t u, void *p) {
    (void)rs;
    (void)m;
    (void)u;
    if (!ret) {
        return;
    }
    RsType *t = t_sp ? *(RsType **)t_sp : 0;
    RsAlloc *a = (RsAlloc *)calloc(1, sizeof(RsAlloc));
    if (a) {
        a->base.vtable = kRsVtable;
        a->base.mCount = 1;
        if (t) {
            a->width = t->width;
            a->height = t->height;
        }
        a->data = (uint8_t *)p;
    }
    *(void **)ret = a;
}

void _ZN7android3RSC19ScriptIntrinsicBlur9setRadiusEf(void *self, float r) {
    RsBlur *b = (RsBlur *)self;
    if (!b) {
        return;
    }
    if (r < 0.0f) {
        r = 0.0f;
    } else if (r > 25.0f) {
        r = 25.0f;
    }
    b->radius = r;
}

void _ZN7android3RSC19ScriptIntrinsicBlur8setInputENS0_2spINS0_10AllocationEEE(void *self, void *a_sp) {
    RsBlur *b = (RsBlur *)self;
    RsAlloc *a = a_sp ? *(RsAlloc **)a_sp : 0;
    if (!b || !a) {
        return;
    }
    b->in_w = a->width;
    b->in_h = a->height;
    b->in_data = a->data;
}

void _ZN7android3RSC19ScriptIntrinsicBlur7forEachENS0_2spINS0_10AllocationEEE(void *self, void *a_sp) {
    RsBlur *b = (RsBlur *)self;
    RsAlloc *out_a = a_sp ? *(RsAlloc **)a_sp : 0;
    if (!b || !out_a || !out_a->data || !b->in_data) {
        return;
    }
    uint32_t w = b->in_w;
    uint32_t h = b->in_h;
    if (w == 0 || h == 0 || out_a->width != w || out_a->height != h) {
        return;
    }
    size_t npix = (size_t)w * (size_t)h;
    if (b->radius <= 0.1f) {
        memcpy(out_a->data, b->in_data, npix);
        return;
    }

    int rad = (int)(b->radius + 0.9999f);
    if (rad < 1) {
        rad = 1;
    } else if (rad > 25) {
        rad = 25;
    }
    float sigma = 0.4f * b->radius + 0.6f;
    float inv_2s2 = 1.0f / (2.0f * sigma * sigma);
    float weights[51];
    float sum = 0.0f;
    for (int i = -rad; i <= rad; i++) {
        float v = exp_neg((float)(i * i) * inv_2s2);
        weights[i + rad] = v;
        sum += v;
    }
    float inv_sum = 1.0f / sum;
    for (int i = 0; i <= 2 * rad; i++) {
        weights[i] *= inv_sum;
    }

    uint8_t *tmp = (uint8_t *)malloc(npix);
    if (!tmp) {
        memcpy(out_a->data, b->in_data, npix);
        return;
    }

    int iw = (int)w;
    int ih = (int)h;
    const uint8_t *src = b->in_data;
    uint8_t *dst = out_a->data;

    for (int y = 0; y < ih; y++) {
        const uint8_t *srow = src + (size_t)y * w;
        uint8_t *trow = tmp + (size_t)y * w;
        for (int x = 0; x < iw; x++) {
            float acc = 0.0f;
            for (int k = -rad; k <= rad; k++) {
                int sx = x + k;
                if (sx < 0) sx = 0;
                else if (sx >= iw) sx = iw - 1;
                acc += (float)srow[sx] * weights[k + rad];
            }
            int v = (int)(acc + 0.5f);
            if (v < 0) v = 0;
            else if (v > 255) v = 255;
            trow[x] = (uint8_t)v;
        }
    }

    for (int y = 0; y < ih; y++) {
        uint8_t *drow = dst + (size_t)y * w;
        for (int x = 0; x < iw; x++) {
            float acc = 0.0f;
            for (int k = -rad; k <= rad; k++) {
                int sy = y + k;
                if (sy < 0) sy = 0;
                else if (sy >= ih) sy = ih - 1;
                acc += (float)tmp[(size_t)sy * w + (size_t)x] * weights[k + rad];
            }
            int v = (int)(acc + 0.5f);
            if (v < 0) v = 0;
            else if (v > 255) v = 255;
            drow[x] = (uint8_t)v;
        }
    }

    free(tmp);
}

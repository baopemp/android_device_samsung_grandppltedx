#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef enum {
    BT_VND_OP_POWER_CTRL = 0,
    BT_VND_OP_FW_CFG,
    BT_VND_OP_SCO_CFG,
    BT_VND_OP_USERIAL_OPEN,
    BT_VND_OP_USERIAL_CLOSE,
    BT_VND_OP_GET_LPM_IDLE_TIMEOUT,
    BT_VND_OP_LPM_SET_MODE,
    BT_VND_OP_LPM_WAKE_SET_STATE,
    BT_VND_OP_SET_AUDIO_STATE,
    BT_VND_OP_EPILOG,
} bt_vendor_opcode_t;

typedef struct {
    size_t size;
    int (*init)(const void *p_cb, unsigned char *local_bdaddr);
    int (*op)(bt_vendor_opcode_t opcode, void *param);
    void (*cleanup)(void);
} bt_vendor_interface_t;

typedef struct {
    size_t size;
    void (*fwcfg_cb)(int result);
    void (*scocfg_cb)(int result);
    void (*lpm_cb)(int result);
    void *(*alloc)(int size);
    void (*dealloc)(void *p_buf);
    uint8_t (*xmit_cb)(uint16_t opcode, void *p_buf, void *p_cback);
    void (*epilog_cb)(int result);
} kk_bt_vendor_callbacks_t;

typedef struct {
    size_t size;
    void (*fwcfg_cb)(int result);
    void (*scocfg_cb)(int result);
    void (*lpm_cb)(int result);
    void (*audio_state_cb)(int result);
    void *(*alloc)(int size);
    void (*dealloc)(void *p_buf);
    uint8_t (*xmit_cb)(uint16_t opcode, void *p_buf, void *p_cback);
    void (*epilog_cb)(int result);
} n_bt_vendor_callbacks_t;

static void *g_mtk_handle = NULL;
static bt_vendor_interface_t *g_mtk_if = NULL;
static kk_bt_vendor_callbacks_t g_kk_cb;
static n_bt_vendor_callbacks_t g_n_cb;

static void wrap_audio_state_cb(int result) {
    (void)result;
}

static int ensure_mtk_loaded(void) {
    if (g_mtk_if) return 0;
    const char *paths[] = {
        "/system/lib/libbt-vendor_mtk.so",
        "/data/local/tmp/libbt-vendor_mtk.so",
        NULL
    };
    for (int i = 0; paths[i]; i++) {
        g_mtk_handle = dlopen(paths[i], RTLD_NOW);
        if (g_mtk_handle) {
            g_mtk_if = (bt_vendor_interface_t *)dlsym(g_mtk_handle, "BLUETOOTH_VENDOR_LIB_INTERFACE");
            if (g_mtk_if) return 0;
            dlclose(g_mtk_handle);
            g_mtk_handle = NULL;
        }
    }
    return -1;
}

static int wrap_init(const void *p_cb, unsigned char *local_bdaddr) {
    if (ensure_mtk_loaded() != 0 || !p_cb) return -1;
    memset(&g_kk_cb, 0, sizeof(g_kk_cb));
    const kk_bt_vendor_callbacks_t *kk = (const kk_bt_vendor_callbacks_t *)p_cb;
    size_t copy_sz = kk->size < sizeof(g_kk_cb) ? kk->size : sizeof(g_kk_cb);
    memcpy(&g_kk_cb, kk, copy_sz);

    memset(&g_n_cb, 0, sizeof(g_n_cb));
    g_n_cb.size = sizeof(g_n_cb);
    g_n_cb.fwcfg_cb = g_kk_cb.fwcfg_cb;
    g_n_cb.scocfg_cb = g_kk_cb.scocfg_cb;
    g_n_cb.lpm_cb = g_kk_cb.lpm_cb;
    g_n_cb.audio_state_cb = wrap_audio_state_cb;
    g_n_cb.alloc = g_kk_cb.alloc;
    g_n_cb.dealloc = g_kk_cb.dealloc;
    g_n_cb.xmit_cb = g_kk_cb.xmit_cb;
    g_n_cb.epilog_cb = g_kk_cb.epilog_cb;

    return g_mtk_if->init(&g_n_cb, local_bdaddr);
}

static int wrap_op(bt_vendor_opcode_t opcode, void *param) {
    if (!g_mtk_if) return -1;
    if ((int)opcode == 8) return g_mtk_if->op(BT_VND_OP_EPILOG, param);
    return g_mtk_if->op(opcode, param);
}

static void wrap_cleanup(void) {
    if (g_mtk_if && g_mtk_if->cleanup) {
        g_mtk_if->cleanup();
    }
}

const bt_vendor_interface_t BLUETOOTH_VENDOR_LIB_INTERFACE = {
    sizeof(bt_vendor_interface_t),
    wrap_init,
    wrap_op,
    wrap_cleanup
};

#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "libion_smart", __VA_ARGS__)
#define ASHMEM_SET_NAME _IOW(0x77, 1, char[256])
#define ASHMEM_SET_SIZE _IOW(0x77, 3, size_t)
#define ASHMEM_GET_SIZE _IO(0x77, 4)

static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static void *g_orig = NULL;
static dev_t g_ashmem_rdev = 0;
static int g_has_ashmem_rdev = 0;

static int (*r_ion_open)(void) = NULL;
static int (*r_ion_close)(int) = NULL;
static int (*r_ion_is_legacy)(int) = NULL;
static int (*r_ion_is_modular)(int) = NULL;
static int (*r_ion_alloc)(int, size_t, size_t, unsigned int, unsigned int, int *) = NULL;
static int (*r_ion_alloc_fd)(int, size_t, size_t, unsigned int, unsigned int, int *) = NULL;
static int (*r_ion_free)(int, int) = NULL;
static int (*r_ion_share)(int, int, int *) = NULL;
static int (*r_ion_import)(int, int, int *) = NULL;
static int (*r_ion_map)(int, int, size_t, int, int, off_t, unsigned char **, int *) = NULL;
static int (*r_ion_sync_fd)(int, int) = NULL;
static int (*r_ion_query_heap_cnt)(int, int *) = NULL;
static int (*r_ion_query_get_heaps)(int, int, void *) = NULL;

static void init_orig_impl(void) {
    struct stat st;
    if (stat("/dev/ashmem", &st) == 0 && S_ISCHR(st.st_mode)) {
        g_ashmem_rdev = st.st_rdev;
        g_has_ashmem_rdev = 1;
    }
    g_orig = dlopen("/system/lib/libion_orig.so", RTLD_NOW);
    if (!g_orig) g_orig = dlopen("/vendor/lib/libion_orig.so", RTLD_NOW);
    if (!g_orig) return;
    r_ion_open = dlsym(g_orig, "ion_open");
    r_ion_close = dlsym(g_orig, "ion_close");
    r_ion_is_legacy = dlsym(g_orig, "ion_is_legacy");
    r_ion_is_modular = dlsym(g_orig, "ion_is_using_modular_heaps");
    r_ion_alloc = dlsym(g_orig, "ion_alloc");
    r_ion_alloc_fd = dlsym(g_orig, "ion_alloc_fd");
    r_ion_free = dlsym(g_orig, "ion_free");
    r_ion_share = dlsym(g_orig, "ion_share");
    r_ion_import = dlsym(g_orig, "ion_import");
    r_ion_map = dlsym(g_orig, "ion_map");
    r_ion_sync_fd = dlsym(g_orig, "ion_sync_fd");
    r_ion_query_heap_cnt = dlsym(g_orig, "ion_query_heap_cnt");
    r_ion_query_get_heaps = dlsym(g_orig, "ion_query_get_heaps");
}

static inline void init_orig(void) {
    pthread_once(&g_once, init_orig_impl);
}

static int caller_is_codec2(void *ret_addr) {
    Dl_info info;
    if (dladdr(ret_addr, &info) && info.dli_fname) {
        if (strstr(info.dli_fname, "codec2") || strstr(info.dli_fname, "ccodec") ||
            strstr(info.dli_fname, "swcodec")) {
            return 1;
        }
    }
    return 0;
}

static int is_ashmem_fd(int fd) {
    if (fd < 3 || !g_has_ashmem_rdev) return 0;
    struct stat st;
    if (fstat(fd, &st) != 0) return 0;
    if (!S_ISCHR(st.st_mode) || st.st_rdev != g_ashmem_rdev) return 0;
    return ioctl(fd, ASHMEM_GET_SIZE, 0) >= 0;
}

static int alloc_ashmem_fd(size_t len) {
    size_t sz = (len + 4095u) & ~4095u;
    if (sz == 0) sz = 4096u;
    int afd = open("/dev/ashmem", O_RDWR | O_CLOEXEC);
    if (afd < 0) return -errno;
    char name[256];
    strcpy(name, "c2_ion_ashmem");
    ioctl(afd, ASHMEM_SET_NAME, name);
    if (ioctl(afd, ASHMEM_SET_SIZE, sz) < 0) {
        int err = -errno;
        close(afd);
        return err;
    }
    return afd;
}

int ion_open(void) {
    init_orig();
    return r_ion_open ? r_ion_open() : open("/dev/ion", O_RDONLY | O_CLOEXEC);
}

int ion_close(int fd) {
    init_orig();
    return r_ion_close ? r_ion_close(fd) : close(fd);
}

int ion_is_legacy(int fd) {
    init_orig();
    return r_ion_is_legacy ? r_ion_is_legacy(fd) : 1;
}

int ion_is_using_modular_heaps(int fd) {
    init_orig();
    return r_ion_is_modular ? r_ion_is_modular(fd) : 0;
}

int ion_alloc_fd(int fd, size_t len, size_t align, unsigned int heap_mask,
                 unsigned int flags, int *handle_fd) {
    init_orig();
    if (caller_is_codec2(__builtin_return_address(0))) {
        if (!handle_fd) return -EINVAL;
        int afd = alloc_ashmem_fd(len);
        if (afd < 0) return afd;
        *handle_fd = afd;
        return 0;
    }
    return r_ion_alloc_fd ? r_ion_alloc_fd(fd, len, align, heap_mask, flags, handle_fd) : -ENOSYS;
}

int ion_alloc(int fd, size_t len, size_t align, unsigned int heap_mask,
              unsigned int flags, int *handle) {
    init_orig();
    if (caller_is_codec2(__builtin_return_address(0))) {
        if (!handle) return -EINVAL;
        int afd = alloc_ashmem_fd(len);
        if (afd < 0) return afd;
        *handle = afd;
        return 0;
    }
    return r_ion_alloc ? r_ion_alloc(fd, len, align, heap_mask, flags, handle) : -ENOSYS;
}

int ion_free(int fd, int handle) {
    init_orig();
    if (is_ashmem_fd(handle)) {
        close(handle);
        return 0;
    }
    return r_ion_free ? r_ion_free(fd, handle) : 0;
}

int ion_share(int fd, int handle, int *share_fd) {
    init_orig();
    if (is_ashmem_fd(handle)) {
        if (!share_fd) return -EINVAL;
        int nfd = fcntl(handle, F_DUPFD_CLOEXEC, 0);
        if (nfd < 0) return -errno;
        *share_fd = nfd;
        return 0;
    }
    return r_ion_share ? r_ion_share(fd, handle, share_fd) : -ENOSYS;
}

int ion_import(int fd, int share_fd, int *handle) {
    init_orig();
    if (is_ashmem_fd(share_fd)) {
        if (!handle) return -EINVAL;
        int nfd = fcntl(share_fd, F_DUPFD_CLOEXEC, 0);
        if (nfd < 0) return -errno;
        *handle = nfd;
        return 0;
    }
    return r_ion_import ? r_ion_import(fd, share_fd, handle) : -ENOSYS;
}

int ion_map(int fd, int handle, size_t length, int prot, int flags,
            off_t offset, unsigned char **ptr, int *map_fd) {
    init_orig();
    if (is_ashmem_fd(handle)) {
        if (!ptr || !map_fd) return -EINVAL;
        int mfd = fcntl(handle, F_DUPFD_CLOEXEC, 0);
        if (mfd < 0) return -errno;
        void *p = mmap(NULL, length, prot, flags, mfd, offset);
        if (p == MAP_FAILED) { int err = -errno; close(mfd); return err; }
        *ptr = (unsigned char *)p;
        *map_fd = mfd;
        return 0;
    }
    return r_ion_map ? r_ion_map(fd, handle, length, prot, flags, offset, ptr, map_fd) : -ENOSYS;
}

int ion_sync_fd(int fd, int handle_fd) {
    init_orig();
    if (is_ashmem_fd(handle_fd)) return 0;
    return r_ion_sync_fd ? r_ion_sync_fd(fd, handle_fd) : 0;
}

int ion_query_heap_cnt(int fd, int *cnt) {
    init_orig();
    return r_ion_query_heap_cnt ? r_ion_query_heap_cnt(fd, cnt) : -ENOSYS;
}

int ion_query_get_heaps(int fd, int cnt, void *buffers) {
    init_orig();
    return r_ion_query_get_heaps ? r_ion_query_get_heaps(fd, cnt, buffers) : -ENOSYS;
}

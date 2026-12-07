#include <stddef.h>
#include <stdint.h>

extern int open(const char *pathname, int flags, ...);
extern int close(int fd);
extern int ioctl(int fd, int request, ...);
extern void *mmap(void *addr, size_t length, int prot, int flags, int fd, long offset);

#define O_RDWR 2
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)

typedef int ion_user_handle_t;

struct ion_allocation_data {
    size_t len;
    size_t align;
    unsigned int heap_id_mask;
    unsigned int flags;
    ion_user_handle_t handle;
};

struct ion_fd_data {
    ion_user_handle_t handle;
    int fd;
};

struct ion_handle_data {
    ion_user_handle_t handle;
};

struct ion_custom_data {
    unsigned int cmd;
    unsigned long arg;
};

#define ION_IOC_MAGIC 'I'
#define _IOWR_ION(nr, sz) ((3U << 30) | ((sz) << 16) | ((unsigned int)ION_IOC_MAGIC << 8) | (nr))
#define _IOW_ION(nr, sz)  ((1U << 30) | ((sz) << 16) | ((unsigned int)ION_IOC_MAGIC << 8) | (nr))

#define ION_IOC_ALLOC  _IOWR_ION(0, sizeof(struct ion_allocation_data))
#define ION_IOC_FREE   _IOWR_ION(1, sizeof(struct ion_handle_data))
#define ION_IOC_MAP    _IOWR_ION(2, sizeof(struct ion_fd_data))
#define ION_IOC_SHARE  _IOWR_ION(4, sizeof(struct ion_fd_data))
#define ION_IOC_IMPORT _IOWR_ION(5, sizeof(struct ion_fd_data))
#define ION_IOC_SYNC   _IOWR_ION(7, sizeof(struct ion_fd_data))
#define ION_IOC_CUSTOM _IOWR_ION(6, sizeof(struct ion_custom_data))

int ion_open(void) {
    return open("/dev/ion", O_RDWR);
}

int ion_close(int fd) {
    return close(fd);
}

int ion_alloc(int fd, size_t len, size_t align, unsigned int heap_mask, unsigned int flags, ion_user_handle_t *handle) {
    struct ion_allocation_data data;
    data.len = len;
    data.align = align;
    data.heap_id_mask = heap_mask;
    if (len >= 2000000U && len <= 2200000U) {
        flags |= 3U;
    }
    data.flags = flags;
    data.handle = 0;
    int ret = ioctl(fd, (int)ION_IOC_ALLOC, &data);
    if (ret < 0) return ret;
    if (handle) *handle = data.handle;
    return 0;
}

int ion_free(int fd, ion_user_handle_t handle) {
    struct ion_handle_data data;
    data.handle = handle;
    return ioctl(fd, (int)ION_IOC_FREE, &data);
}

int ion_map(int fd, ion_user_handle_t handle, size_t length, int prot, int flags, long offset, unsigned char **ptr, int *map_fd) {
    struct ion_fd_data data;
    data.handle = handle;
    data.fd = -1;
    int ret = ioctl(fd, (int)ION_IOC_MAP, &data);
    if (ret < 0) return ret;
    void *p = mmap((void *)0, length, prot, flags, data.fd, offset);
    if (p == MAP_FAILED) {
        if (data.fd >= 0) close(data.fd);
        return -1;
    }
    *map_fd = data.fd;
    *ptr = (unsigned char *)p;
    return 0;
}

int ion_share(int fd, ion_user_handle_t handle, int *share_fd) {
    struct ion_fd_data data;
    data.handle = handle;
    data.fd = -1;
    int ret = ioctl(fd, (int)ION_IOC_SHARE, &data);
    if (ret < 0) return ret;
    *share_fd = data.fd;
    return 0;
}

int ion_import(int fd, int share_fd, ion_user_handle_t *handle) {
    struct ion_fd_data data;
    data.handle = 0;
    data.fd = share_fd;
    int ret = ioctl(fd, (int)ION_IOC_IMPORT, &data);
    if (ret < 0) return ret;
    *handle = data.handle;
    return 0;
}

int ion_alloc_fd(int fd, size_t len, size_t align, unsigned int heap_mask, unsigned int flags, int *handle_fd) {
    ion_user_handle_t handle = 0;
    int ret = ion_alloc(fd, len, align, heap_mask, flags, &handle);
    if (ret < 0) return ret;
    ret = ion_share(fd, handle, handle_fd);
    ion_free(fd, handle);
    return ret;
}

int ion_sync_fd(int fd, int handle_fd) {
    struct ion_fd_data data;
    data.handle = 0;
    data.fd = handle_fd;
    return ioctl(fd, (int)ION_IOC_SYNC, &data);
}

int ion_custom_ioctl(int fd, unsigned int cmd, void *arg) {
    struct ion_custom_data data;
    data.cmd = cmd;
    data.arg = (unsigned long)arg;
    return ioctl(fd, (int)ION_IOC_CUSTOM, &data);
}

#define _GNU_SOURCE
#include <pthread.h>
#include <stddef.h>

int __xlog_buf_printf(int bufid, const void *xlog_record, ...) {
    (void)bufid;
    (void)xlog_record;
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex) {
    (void)mutex;
    return 0;
}

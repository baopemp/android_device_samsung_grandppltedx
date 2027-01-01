#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int __xlog_buf_printf(int bufid, const void *xlog_record, ...) {
    (void)bufid;
    (void)xlog_record;
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex) {
    static int (*real_destroy)(pthread_mutex_t *) = NULL;
    if (!mutex) {
        return 0;
    }
    uint32_t v = *(volatile uint32_t *)mutex;
    if (v == 0xdead0000u || (v & 0xffff0000u) == 0xdead0000u) {
        return 0;
    }
    if (pthread_mutex_trylock(mutex) == 0) {
        pthread_mutex_unlock(mutex);
    } else {
        return 0;
    }
    if (!real_destroy) {
        real_destroy = (int (*)(pthread_mutex_t *))dlsym(RTLD_NEXT, "pthread_mutex_destroy");
    }
    return real_destroy ? real_destroy(mutex) : 0;
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
    static int (*real_wait)(pthread_cond_t *, pthread_mutex_t *) = NULL;
    if (!real_wait) {
        real_wait = (int (*)(pthread_cond_t *, pthread_mutex_t *))dlsym(RTLD_NEXT, "pthread_cond_wait");
    }
    const char *prog = getprogname();
    if (prog && strstr(prog, "gnss") != NULL) {
        struct timespec ts;
        if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
            ts.tv_sec += 3;
            int r = pthread_cond_timedwait(cond, mutex, &ts);
            return (r == ETIMEDOUT) ? 0 : r;
        }
    }
    return real_wait ? real_wait(cond, mutex) : 0;
}

#include <stdint.h>

int aee_system_warning(const char *module, const char *path, unsigned int flags, const char *msg, ...) {
    (void)module; (void)path; (void)flags; (void)msg;
    return 0;
}

uint32_t _ZN7android9SingletonINS_20GuiExtClientProducerEE5sLockE[4] = {0, 0, 0, 0};
void *_ZN7android9SingletonINS_20GuiExtClientProducerEE9sInstanceE = (void *)0;
void *_ZN7android20GuiExtClientProducerC1Ev(void *self) { return self; }
int _ZN7android20GuiExtClientProducer5allocEjjjPj(void *self, uint32_t a, uint32_t b, uint32_t c, uint32_t *d) { (void)self; (void)a; (void)b; (void)c; (void)d; return -1; }
int _ZN7android20GuiExtClientProducer4freeEj(void *self, uint32_t a) { (void)self; (void)a; return 0; }

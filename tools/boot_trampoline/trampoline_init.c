#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>

#define LINUX_REBOOT_MAGIC1 0xfee1dead
#define LINUX_REBOOT_MAGIC2 672274793
#define LINUX_REBOOT_CMD_RESTART2 0xA1B2C3D4

static const char kMagic[16] = "CM11_BOOT_ONCE!";

int main(void) {
    mkdir("/dev", 0755);
    mknod("/dev/p25", S_IFBLK | 0600, makedev(179, 25));

    int fd = -1;
    struct timespec ts = {0, 10000000};
    for (int i = 0; i < 400; i++) {
        fd = open("/dev/p25", O_RDWR | O_SYNC);
        if (fd >= 0) break;
        nanosleep(&ts, NULL);
    }

    if (fd >= 0) {
        lseek(fd, 0, SEEK_SET);
        (void)write(fd, kMagic, sizeof(kMagic));
        fsync(fd);
        close(fd);
    }

    sync();
    syscall(__NR_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_RESTART2, "recovery");

    for (;;) {
        sleep(1);
    }
    return 0;
}

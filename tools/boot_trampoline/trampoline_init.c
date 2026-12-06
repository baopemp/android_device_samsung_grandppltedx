#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>

#define LINUX_REBOOT_MAGIC1 0xfee1dead
#define LINUX_REBOOT_MAGIC2 672274793
#define LINUX_REBOOT_CMD_RESTART2 0xA1B2C3D4

static const char kMagic[16] = "CM11_BOOT_ONCE!";
static const char kChargerMagic[16] = "CM11_CHARGER!!!";

static int is_charger_cmdline(void) {
    int is_chg = 0;
    mkdir("/proc", 0555);
    if (mount("proc", "/proc", "proc", 0, NULL) == 0) {
        char buf[2048];
        int pfd = open("/proc/cmdline", O_RDONLY);
        if (pfd >= 0) {
            ssize_t n = read(pfd, buf, sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = '\0';
                if (strstr(buf, "androidboot.mode=charger") != NULL ||
                    strstr(buf, "lpm_boot=1") != NULL) {
                    is_chg = 1;
                }
            }
            close(pfd);
        }
        umount("/proc");
    }
    rmdir("/proc");
    return is_chg;
}

int main(void) {
    int is_chg = is_charger_cmdline();
    const char *magic = is_chg ? kChargerMagic : kMagic;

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
        (void)write(fd, magic, sizeof(kMagic));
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

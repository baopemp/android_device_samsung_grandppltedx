#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define LINUX_REBOOT_MAGIC1 0xfee1dead
#define LINUX_REBOOT_MAGIC2 672274793
#define LINUX_REBOOT_CMD_RESTART2 0xa1b2c3d4

extern int __real_madvise(void *addr, size_t length, int advice);
int __wrap_madvise(void *addr, size_t length, int advice) {
    if (advice == 18) {
        return 0;
    }
    return __real_madvise(addr, length, advice);
}

static const char kMagic[16] = "CM11_BOOT_ONCE!";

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

static void run_direct_charger(char **envp) {
    mkdir("/proc", 0555);
    (void)mount("proc", "/proc", "proc", 0, NULL);
    mkdir("/sys", 0755);
    (void)mount("sysfs", "/sys", "sysfs", 0, NULL);
    mkdir("/dev", 0755);
    mkdir("/dev/graphics", 0755);
    mkdir("/dev/input", 0755);
    (void)mknod("/dev/null", S_IFCHR | 0666, makedev(1, 3));
    (void)mknod("/dev/graphics/fb0", S_IFCHR | 0666, makedev(29, 0));
    for (int i = 0; i < 10; i++) {
        char p[32];
        snprintf(p, sizeof(p), "/dev/input/event%d", i);
        (void)mknod(p, S_IFCHR | 0660, makedev(13, 64 + i));
    }

    int nfd = open("/dev/null", O_RDWR);
    if (nfd >= 0) {
        dup2(nfd, 0);
        dup2(nfd, 1);
        dup2(nfd, 2);
        if (nfd > 2) close(nfd);
    }

    sleep(1);

    for (;;) {
        pid_t pid = fork();
        if (pid == 0) {
            char *chg_argv[2] = { (char *)"/charger", NULL };
            execve("/charger", chg_argv, envp);
            _exit(127);
        }
        if (pid > 0) {
            int st = 0;
            (void)waitpid(pid, &st, 0);
        }
        sleep(2);
    }
}

int main(int argc, char **argv, char **envp) {
    (void)argc;
    (void)argv;
    if (is_charger_cmdline()) {
        run_direct_charger(envp);
    }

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

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#define LINUX_REBOOT_MAGIC1 0xfee1dead
#define LINUX_REBOOT_MAGIC2 672274793
#define LINUX_REBOOT_CMD_RESTART2 0xA1B2C3D4

extern int __real_madvise(void *addr, size_t length, int advice);

int __wrap_madvise(void *addr, size_t length, int advice) {
    if (advice == 18) {
        return 0;
    }
    return __real_madvise(addr, length, advice);
}

static const char kMagic[16] = "CM11_BOOT_ONCE!";

static uint32_t parse_hex8(const char *s) {
    uint32_t v = 0;
    for (int i = 0; i < 8; i++) {
        char c = s[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
    }
    return v;
}

static int gzread_full(gzFile gz, void *buf, size_t n) {
    uint8_t *p = (uint8_t *)buf;
    while (n > 0) {
        unsigned int chunk = n > 65536 ? 65536 : (unsigned int)n;
        int r = gzread(gz, p, chunk);
        if (r <= 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

static void mkdir_parents(const char *path) {
    char tmp[512];
    size_t len = strlen(path);
    if (len >= sizeof(tmp)) return;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
}

static int extract_cpio_gz(const char *archive_path) {
    gzFile gz = gzopen(archive_path, "rb");
    if (!gz) return -1;

    char hdr[110];
    char namebuf[512];
    static uint8_t iobuf[65536];
    char pad[4];

    for (;;) {
        if (gzread_full(gz, hdr, 110) != 0) break;
        if (memcmp(hdr, "070701", 6) != 0) break;

        uint32_t mode = parse_hex8(hdr + 14);
        uint32_t filesize = parse_hex8(hdr + 54);
        uint32_t rmajor = parse_hex8(hdr + 78);
        uint32_t rminor = parse_hex8(hdr + 86);
        uint32_t namesize = parse_hex8(hdr + 94);

        if (namesize == 0 || namesize >= sizeof(namebuf) - 2) break;
        if (gzread_full(gz, namebuf, namesize) != 0) break;
        namebuf[namesize] = '\0';

        size_t name_pad = (4 - ((110 + namesize) & 3)) & 3;
        if (name_pad && gzread_full(gz, pad, name_pad) != 0) break;

        if (strcmp(namebuf, "TRAILER!!!") == 0) break;

        char fullpath[520];
        const char *rel = namebuf;
        while (*rel == '/') rel++;
        if (rel[0] == '.' && rel[1] == '/') rel += 2;
        if (rel[0] == '\0' || (rel[0] == '.' && rel[1] == '\0')) {
            size_t rem = filesize;
            while (rem > 0) {
                size_t c = rem > sizeof(iobuf) ? sizeof(iobuf) : rem;
                if (gzread_full(gz, iobuf, c) != 0) break;
                rem -= c;
            }
        } else {
            fullpath[0] = '/';
            size_t rlen = strlen(rel);
            if (rlen >= sizeof(fullpath) - 2) rlen = sizeof(fullpath) - 2;
            memcpy(fullpath + 1, rel, rlen);
            fullpath[1 + rlen] = '\0';

            mkdir_parents(fullpath);

            if (S_ISDIR(mode)) {
                mkdir(fullpath, mode & 07777);
                chmod(fullpath, mode & 07777);
            } else if (S_ISLNK(mode)) {
                if (filesize < sizeof(iobuf) - 1) {
                    if (gzread_full(gz, iobuf, filesize) != 0) break;
                    iobuf[filesize] = '\0';
                    unlink(fullpath);
                    symlink((const char *)iobuf, fullpath);
                }
            } else if (S_ISREG(mode)) {
                unlink(fullpath);
                int fd = open(fullpath, O_CREAT | O_WRONLY | O_TRUNC, mode & 07777);
                size_t rem = filesize;
                while (rem > 0) {
                    size_t c = rem > sizeof(iobuf) ? sizeof(iobuf) : rem;
                    if (gzread_full(gz, iobuf, c) != 0) {
                        if (fd >= 0) close(fd);
                        gzclose(gz);
                        return -1;
                    }
                    if (fd >= 0) (void)write(fd, iobuf, c);
                    rem -= c;
                }
                if (fd >= 0) {
                    close(fd);
                    chmod(fullpath, mode & 07777);
                }
            } else if (S_ISCHR(mode) || S_ISBLK(mode) || S_ISFIFO(mode)) {
                unlink(fullpath);
                mknod(fullpath, mode, makedev(rmajor, rminor));
                chmod(fullpath, mode & 07777);
            } else {
                size_t rem = filesize;
                while (rem > 0) {
                    size_t c = rem > sizeof(iobuf) ? sizeof(iobuf) : rem;
                    if (gzread_full(gz, iobuf, c) != 0) break;
                    rem -= c;
                }
            }
        }

        size_t data_pad = (4 - (filesize & 3)) & 3;
        if (data_pad && gzread_full(gz, pad, data_pad) != 0) break;
    }

    gzclose(gz);
    return 0;
}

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

int main(int argc, char **argv, char **envp) {
    (void)argc;
    if (is_charger_cmdline()) {
        unlink("/init");
        extract_cpio_gz("/boot_cm11.cpio.gz");
        unlink("/boot_cm11.cpio.gz");
        execve("/init", argv, envp);
        for (;;) {
            sleep(1);
        }
    }

    unlink("/boot_cm11.cpio.gz");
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

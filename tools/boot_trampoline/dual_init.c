#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

extern int __real_madvise(void *addr, size_t length, int advice);

int __wrap_madvise(void *addr, size_t length, int advice) {
    if (advice == 18) {
        return 0;
    }
    return __real_madvise(addr, length, advice);
}

static const char kMagic[16] = "CM11_BOOT_ONCE!";
static const char kChargerMagic[16] = "CM11_CHARGER!!!";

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

int main(int argc, char **argv, char **envp) {
    (void)argc;
    mkdir("/dev", 0755);
    mknod("/dev/p25", S_IFBLK | 0600, makedev(179, 25));

    int boot_cm11 = 0;
    int boot_charger = 0;
    int fd = -1;
    struct timespec ts = {0, 10000000};
    for (int i = 0; i < 400; i++) {
        fd = open("/dev/p25", O_RDWR | O_SYNC);
        if (fd >= 0) break;
        nanosleep(&ts, NULL);
    }

    if (fd >= 0) {
        char buf[16];
        memset(buf, 0, sizeof(buf));
        if (read(fd, buf, sizeof(buf)) == sizeof(buf)) {
            if (memcmp(buf, kMagic, sizeof(kMagic)) == 0) {
                boot_cm11 = 1;
            } else if (memcmp(buf, kChargerMagic, sizeof(kChargerMagic)) == 0) {
                boot_cm11 = 1;
                boot_charger = 1;
            }
            if (boot_cm11) {
                char zero[16];
                memset(zero, 0, sizeof(zero));
                lseek(fd, 0, SEEK_SET);
                (void)write(fd, zero, sizeof(zero));
                fsync(fd);
            }
        }
        close(fd);
    }

    unlink("/dev/p25");
    unlink("/init");

    if (boot_cm11) {
        extract_cpio_gz("/boot_cm11.cpio.gz");
        if (boot_charger) {
            int cfd = open("/.charger_mode", O_CREAT | O_WRONLY | O_TRUNC, 0600);
            if (cfd >= 0) close(cfd);
        }
    } else {
        extract_cpio_gz("/boot_twrp.cpio.gz");
    }

    unlink("/boot_cm11.cpio.gz");
    unlink("/boot_twrp.cpio.gz");

    execve("/init", argv, envp);
    for (;;) {
        sleep(1);
    }
    return 0;
}

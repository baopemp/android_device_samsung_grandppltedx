#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/poll.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define LINUX_REBOOT_MAGIC1 0xfee1dead
#define LINUX_REBOOT_MAGIC2 672274793
#define LINUX_REBOOT_CMD_RESTART2 0xa1b2c3d4
#define LINUX_REBOOT_CMD_POWER_OFF 0x4321fedc

extern int __real_madvise(void *addr, size_t length, int advice);
int __wrap_madvise(void *addr, size_t length, int advice) {
    if (advice == 18) return 0;
    return __real_madvise(addr, length, advice);
}

static int read_int_file(const char *path, int fallback) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return fallback;
    char buf[32];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return fallback;
    buf[n] = '\0';
    return atoi(buf);
}

static void write_str_file(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) {
        (void)write(fd, val, strlen(val));
        close(fd);
    }
}

static int is_charger_online(void) {
    if (read_int_file("/sys/class/power_supply/usb/online", 0) > 0) return 1;
    if (read_int_file("/sys/class/power_supply/ac/online", 0) > 0) return 1;
    return 0;
}

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static const uint8_t kDigits[11][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x19,0x19,0x02,0x04,0x08,0x13,0x13}
};

static void fill_rect(uint8_t *fb, uint32_t stride, uint32_t w, uint32_t h,
                      int x, int y, int rw, int rh, uint32_t color) {
    if (x < 0) { rw += x; x = 0; }
    if (y < 0) { rh += y; y = 0; }
    if (x + rw > (int)w) rw = (int)w - x;
    if (y + rh > (int)h) rh = (int)h - y;
    if (rw <= 0 || rh <= 0) return;
    for (int row = y; row < y + rh; row++) {
        uint32_t *dst = (uint32_t *)(fb + (size_t)row * stride) + x;
        for (int col = 0; col < rw; col++) {
            dst[col] = color;
        }
    }
}

static void draw_glyph(uint8_t *fb, uint32_t stride, uint32_t w, uint32_t h,
                       int idx, int x, int y, int scale, uint32_t color) {
    if (idx < 0 || idx > 10) return;
    for (int r = 0; r < 7; r++) {
        uint8_t bits = kDigits[idx][r];
        for (int c = 0; c < 5; c++) {
            if (bits & (1 << (4 - c))) {
                fill_rect(fb, stride, w, h, x + c * scale, y + r * scale, scale, scale, color);
            }
        }
    }
}

static void draw_battery(uint8_t *fb, uint32_t stride, uint32_t w, uint32_t h, int cap, int anim_step) {
    if (cap < 0) cap = 0;
    if (cap > 100) cap = 100;

    fill_rect(fb, stride, w, h, 0, 0, (int)w, (int)h, 0xFF000000);

    int bw = 180;
    int bh = 300;
    int bx = ((int)w - bw) / 2;
    int by = ((int)h - bh) / 2 - 40;
    int border = 10;

    fill_rect(fb, stride, w, h, bx + bw / 3, by - 22, bw / 3, 22, 0xFFE0E0E0);
    fill_rect(fb, stride, w, h, bx, by, bw, border, 0xFFE0E0E0);
    fill_rect(fb, stride, w, h, bx, by + bh - border, bw, border, 0xFFE0E0E0);
    fill_rect(fb, stride, w, h, bx, by, border, bh, 0xFFE0E0E0);
    fill_rect(fb, stride, w, h, bx + bw - border, by, border, bh, 0xFFE0E0E0);

    int inner_x = bx + border + 8;
    int inner_y = by + border + 8;
    int inner_w = bw - 2 * (border + 8);
    int inner_h = bh - 2 * (border + 8);

    int disp_cap = cap;
    if (cap < 100) {
        int extra = (anim_step % 4) * 5;
        disp_cap = cap + extra;
        if (disp_cap > 100) disp_cap = 100;
    }
    int fill_h = (inner_h * disp_cap) / 100;
    uint32_t col = (cap <= 15) ? 0xFFFF3B30 : 0xFF34C759;
    fill_rect(fb, stride, w, h, inner_x, inner_y + inner_h - fill_h, inner_w, fill_h, col);

    char num[8];
    int len = snprintf(num, sizeof(num), "%d%%", cap);
    int scale = 8;
    int glyph_w = 5 * scale;
    int gap = 2 * scale;
    int total_w = len * glyph_w + (len - 1) * gap;
    int tx = ((int)w - total_w) / 2;
    int ty = by + bh + 44;
    for (int i = 0; i < len; i++) {
        int gi = (num[i] == '%') ? 10 : (num[i] - '0');
        draw_glyph(fb, stride, w, h, gi, tx + i * (glyph_w + gap), ty, scale, 0xFFFFFFFF);
    }
}

int main(void) {
    int fb_fd = open("/dev/graphics/fb0", O_RDWR);
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    uint8_t *fb_mem = NULL;
    uint32_t stride = 0, w = 540, h = 960;

    if (fb_fd >= 0 &&
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &fi) == 0 &&
        ioctl(fb_fd, FBIOGET_VSCREENINFO, &vi) == 0 &&
        vi.bits_per_pixel == 32 && fi.smem_len > 0) {
        w = vi.xres;
        h = vi.yres;
        stride = fi.line_length;
        void *m = mmap(NULL, fi.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
        if (m != MAP_FAILED) {
            fb_mem = (uint8_t *)m;
        }
    }

    struct pollfd pfds[16];
    int npfds = 0;
    DIR *dir = opendir("/dev/input");
    if (dir) {
        struct dirent *de;
        while ((de = readdir(dir)) != NULL && npfds < 16) {
            if (strncmp(de->d_name, "event", 5) == 0) {
                char p[64];
                snprintf(p, sizeof(p), "/dev/input/%s", de->d_name);
                int efd = open(p, O_RDONLY | O_NONBLOCK);
                if (efd >= 0) {
                    pfds[npfds].fd = efd;
                    pfds[npfds].events = POLLIN;
                    npfds++;
                }
            }
        }
        closedir(dir);
    }

    write_str_file("/sys/class/graphics/fb0/blank", "0");
    write_str_file("/sys/class/leds/lcd-backlight/brightness", "128");

    int screen_on = 1;
    int64_t boot_grace_until = now_ms() + 10000;
    int64_t screen_off_at = now_ms() + 10000;
    int64_t next_draw = 0;
    int64_t pwr_down_at = 0;
    int64_t unplug_at = 0;
    int anim_step = 0;

    for (;;) {
        int64_t now = now_ms();

        if (now >= boot_grace_until && !is_charger_online()) {
            if (unplug_at == 0) {
                unplug_at = now + 3000;
            } else if (now >= unplug_at) {
                sync();
                syscall(__NR_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
                        LINUX_REBOOT_CMD_POWER_OFF, NULL);
                for (;;) sleep(1);
            }
        } else {
            unplug_at = 0;
        }

        if (pwr_down_at > 0 && now - pwr_down_at >= 1500) {
            write_str_file("/sys/class/leds/lcd-backlight/brightness", "0");
            if (fb_mem) {
                munmap(fb_mem, fi.smem_len);
                fb_mem = NULL;
            }
            if (fb_fd >= 0) {
                close(fb_fd);
                fb_fd = -1;
            }
            int64_t wait_rel = now_ms() + 2000;
            while (pwr_down_at > 0 && now_ms() < wait_rel) {
                int r = poll(pfds, (nfds_t)npfds, 50);
                if (r > 0) {
                    for (int i = 0; i < npfds; i++) {
                        if (pfds[i].revents & POLLIN) {
                            struct input_event ev;
                            while (read(pfds[i].fd, &ev, sizeof(ev)) == sizeof(ev)) {
                                if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 0) {
                                    pwr_down_at = 0;
                                }
                            }
                        }
                    }
                }
            }
            sync();
            syscall(__NR_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
                    LINUX_REBOOT_CMD_RESTART2, "");
            for (;;) sleep(1);
        }

        if (screen_on && now >= screen_off_at && pwr_down_at == 0) {
            write_str_file("/sys/class/leds/lcd-backlight/brightness", "0");
            screen_on = 0;
        }

        if (screen_on && fb_mem && now >= next_draw) {
            int cap = read_int_file("/sys/class/power_supply/battery/capacity", 0);
            uint32_t page = (vi.yres_virtual >= 2 * h) ? ((uint32_t)anim_step & 1u) : 0u;
            uint8_t *active = fb_mem + (size_t)(page * h) * stride;
            draw_battery(active, stride, w, h, cap, anim_step++);
            vi.xoffset = 0;
            vi.yoffset = page * h;
            vi.activate = FB_ACTIVATE_NOW;
            (void)ioctl(fb_fd, FBIOPAN_DISPLAY, &vi);
            next_draw = now + 700;
        }

        int ret = poll(pfds, (nfds_t)npfds, 200);
        if (ret > 0) {
            for (int i = 0; i < npfds; i++) {
                if (pfds[i].revents & POLLIN) {
                    struct input_event ev;
                    while (read(pfds[i].fd, &ev, sizeof(ev)) == sizeof(ev)) {
                        if (ev.type == EV_KEY &&
                            (ev.code == KEY_POWER || ev.code == KEY_HOME || ev.code == KEY_HOMEPAGE)) {
                            if (ev.value == 1) {
                                if (ev.code == KEY_POWER) pwr_down_at = now_ms();
                                if (!screen_on) {
                                    write_str_file("/sys/class/leds/lcd-backlight/brightness", "128");
                                    screen_on = 1;
                                    next_draw = 0;
                                }
                                screen_off_at = now_ms() + 8000;
                            } else if (ev.value == 0) {
                                if (ev.code == KEY_POWER) pwr_down_at = 0;
                            }
                        }
                    }
                }
            }
        }
    }
    return 0;
}

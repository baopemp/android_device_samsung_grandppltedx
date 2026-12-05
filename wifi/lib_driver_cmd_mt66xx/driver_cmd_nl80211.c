#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

struct wpabuf;

static int read_macaddr(char *buf, size_t buf_len) {
    FILE *fp = fopen("/sys/class/net/wlan0/address", "r");
    char mac[32] = "00:08:22:00:00:00";
    if (fp) {
        if (fgets(mac, sizeof(mac), fp)) {
            size_t len = strlen(mac);
            while (len > 0 && (mac[len - 1] == '\n' || mac[len - 1] == '\r')) {
                mac[--len] = '\0';
            }
        }
        fclose(fp);
    }
    int n = snprintf(buf, buf_len, "Macaddr = %s\n", mac);
    return (n > 0 && (size_t)n < buf_len) ? n : 0;
}

static int read_rssi(char *buf, size_t buf_len) {
    FILE *fp = fopen("/proc/net/wireless", "r");
    int rssi = -55;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strstr(line, "wlan0:")) {
                unsigned status = 0;
                float link = 0, level = -55, noise = 0;
                char *colon = strchr(line, ':');
                if (colon && sscanf(colon + 1, "%u %f %f %f", &status, &link, &level, &noise) >= 3) {
                    if (level < 0 && level > -120) {
                        rssi = (int)level;
                    }
                }
                break;
            }
        }
        fclose(fp);
    }
    int n = snprintf(buf, buf_len, "wlan0 rssi %d\n", rssi);
    return (n > 0 && (size_t)n < buf_len) ? n : 0;
}

int wpa_driver_nl80211_driver_cmd(void *priv, char *cmd, char *buf, size_t buf_len) {
    (void)priv;
    if (!cmd) {
        return -1;
    }
    if (buf && buf_len > 0) {
        buf[0] = '\0';
    }
    if (strcasecmp(cmd, "MACADDR") == 0) {
        return read_macaddr(buf, buf_len);
    }
    if (strncasecmp(cmd, "RSSI", 4) == 0) {
        return read_rssi(buf, buf_len);
    }
    if (strcasecmp(cmd, "LINKSPEED") == 0) {
        int n = snprintf(buf, buf_len, "LinkSpeed 72\n");
        return (n > 0 && (size_t)n < buf_len) ? n : 0;
    }
    if (buf && buf_len > 2) {
        int n = snprintf(buf, buf_len, "OK");
        return (n > 0 && (size_t)n < buf_len) ? n : 0;
    }
    return 0;
}

int wpa_driver_set_p2p_noa(void *priv, uint8_t count, int start, int duration) {
    (void)priv;
    (void)count;
    (void)start;
    (void)duration;
    return 0;
}

int wpa_driver_get_p2p_noa(void *priv, uint8_t *buf, size_t len) {
    (void)priv;
    (void)buf;
    (void)len;
    return 0;
}

int wpa_driver_set_p2p_ps(void *priv, int legacy_ps, int opp_ps, int ctwindow) {
    (void)priv;
    (void)legacy_ps;
    (void)opp_ps;
    (void)ctwindow;
    return 0;
}

int wpa_driver_set_ap_wps_p2p_ie(void *priv, const struct wpabuf *beacon,
                                 const struct wpabuf *proberesp,
                                 const struct wpabuf *assocresp) {
    (void)priv;
    (void)beacon;
    (void)proberesp;
    (void)assocresp;
    return 0;
}

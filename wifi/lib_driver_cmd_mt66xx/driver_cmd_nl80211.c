#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <net/if.h>
#include <linux/sockios.h>
#include <linux/netlink.h>
#include <linux/genetlink.h>

#ifndef NL80211_CMD_SET_WOWLAN
#define NL80211_CMD_SET_WOWLAN 74
#endif
#ifndef NL80211_ATTR_WIPHY
#define NL80211_ATTR_WIPHY 1
#endif
#ifndef NL80211_ATTR_IFINDEX
#define NL80211_ATTR_IFINDEX 3
#endif
#ifndef NL80211_ATTR_WOWLAN_TRIGGERS
#define NL80211_ATTR_WOWLAN_TRIGGERS 117
#endif
#ifndef NL80211_WOWLAN_TRIG_ANY
#define NL80211_WOWLAN_TRIG_ANY 1
#endif

struct wpabuf;

struct mtk_priv_cmd {
    char buf[512];
    int used_len;
    int total_len;
};

static int nl_send_recv(int fd, struct nlmsghdr *nlh, char *rx, size_t rxsz) {
    struct sockaddr_nl sa;
    ssize_t n;
    struct nlmsghdr *r;

    memset(&sa, 0, sizeof(sa));
    sa.nl_family = AF_NETLINK;
    if (sendto(fd, nlh, nlh->nlmsg_len, 0, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        return -errno;
    }
    n = recv(fd, rx, rxsz, 0);
    if (n < 0) {
        return -errno;
    }
    if (n < (ssize_t)sizeof(struct nlmsghdr)) {
        return -EBADMSG;
    }
    r = (struct nlmsghdr *)rx;
    if (r->nlmsg_type == NLMSG_ERROR) {
        if (n >= (ssize_t)(NLMSG_HDRLEN + sizeof(struct nlmsgerr))) {
            struct nlmsgerr *err = (struct nlmsgerr *)NLMSG_DATA(r);
            return err->error;
        }
        return -EBADMSG;
    }
    return (int)n;
}

static int get_nl80211_family(int fd) {
    char buf[256], rx[8192];
    struct nlmsghdr *nlh = (struct nlmsghdr *)buf;
    struct genlmsghdr *gnl = (struct genlmsghdr *)(buf + NLMSG_HDRLEN);
    struct nlattr *nla;
    const char *name = "nl80211";
    size_t len = NLA_HDRLEN + strlen(name) + 1;
    int n, rem;
    struct nlmsghdr *r;
    struct nlattr *a;

    memset(buf, 0, sizeof(buf));
    nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
    nlh->nlmsg_type = GENL_ID_CTRL;
    nlh->nlmsg_flags = NLM_F_REQUEST;
    nlh->nlmsg_seq = 1;
    gnl->cmd = CTRL_CMD_GETFAMILY;
    gnl->version = 1;

    nla = (struct nlattr *)(buf + nlh->nlmsg_len);
    nla->nla_len = (uint16_t)len;
    nla->nla_type = CTRL_ATTR_FAMILY_NAME;
    memcpy((char *)nla + NLA_HDRLEN, name, strlen(name) + 1);
    nlh->nlmsg_len += NLA_ALIGN(len);

    n = nl_send_recv(fd, nlh, rx, sizeof(rx));
    if (n < 0) {
        return n;
    }
    r = (struct nlmsghdr *)rx;
    if (r->nlmsg_len < (uint32_t)(NLMSG_HDRLEN + GENL_HDRLEN) || r->nlmsg_len > (uint32_t)n) {
        return -EBADMSG;
    }
    rem = (int)(r->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    a = (struct nlattr *)(rx + NLMSG_HDRLEN + GENL_HDRLEN);
    while (rem >= (int)NLA_HDRLEN && a->nla_len >= NLA_HDRLEN && (int)a->nla_len <= rem) {
        if (a->nla_type == CTRL_ATTR_FAMILY_ID && a->nla_len >= NLA_HDRLEN + sizeof(uint16_t)) {
            uint16_t id = 0;
            memcpy(&id, (char *)a + NLA_HDRLEN, sizeof(id));
            return (int)id;
        }
        rem -= (int)NLA_ALIGN(a->nla_len);
        a = (struct nlattr *)((char *)a + NLA_ALIGN(a->nla_len));
    }
    return -ENOENT;
}

static int set_wowlan_any(int fd, int fam, uint16_t attr_type, uint32_t target, uint32_t seq) {
    char buf[256], rx[512];
    struct nlmsghdr *nlh = (struct nlmsghdr *)buf;
    struct genlmsghdr *gnl = (struct genlmsghdr *)(buf + NLMSG_HDRLEN);
    struct nlattr *a1, *nest, *t1;
    uint32_t nest_off;

    memset(buf, 0, sizeof(buf));
    nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
    nlh->nlmsg_type = (uint16_t)fam;
    nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_ACK;
    nlh->nlmsg_seq = seq;
    gnl->cmd = NL80211_CMD_SET_WOWLAN;
    gnl->version = 0;

    a1 = (struct nlattr *)(buf + nlh->nlmsg_len);
    a1->nla_len = NLA_HDRLEN + sizeof(uint32_t);
    a1->nla_type = attr_type;
    memcpy((char *)a1 + NLA_HDRLEN, &target, sizeof(target));
    nlh->nlmsg_len += NLA_ALIGN(a1->nla_len);

    nest_off = nlh->nlmsg_len;
    nest = (struct nlattr *)(buf + nest_off);
    nest->nla_type = NL80211_ATTR_WOWLAN_TRIGGERS;
    nest->nla_len = NLA_HDRLEN;
    nlh->nlmsg_len += NLA_HDRLEN;

    t1 = (struct nlattr *)(buf + nlh->nlmsg_len);
    t1->nla_type = NL80211_WOWLAN_TRIG_ANY;
    t1->nla_len = NLA_HDRLEN;
    nlh->nlmsg_len += NLA_ALIGN(t1->nla_len);

    nest->nla_len = (uint16_t)(nlh->nlmsg_len - nest_off);
    return nl_send_recv(fd, nlh, rx, sizeof(rx));
}

static void ensure_wowlan_enabled(int force) {
    static unsigned int last_wlan_idx = 0;
    static unsigned int last_p2p_idx = 0;
    unsigned int wlan_idx = if_nametoindex("wlan0");
    unsigned int p2p_idx = if_nametoindex("p2p0");
    int fd, fam;
    struct sockaddr_nl local;
    struct timeval tv;

    if (wlan_idx == 0 && p2p_idx == 0) {
        last_wlan_idx = 0;
        last_p2p_idx = 0;
        return;
    }
    if (!force && wlan_idx == last_wlan_idx && p2p_idx == last_p2p_idx) {
        return;
    }

    fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_GENERIC);
    if (fd < 0) {
        return;
    }
    tv.tv_sec = 1;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    memset(&local, 0, sizeof(local));
    local.nl_family = AF_NETLINK;
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) == 0) {
        fam = get_nl80211_family(fd);
        if (fam > 0) {
            int ok = 0;
            if (wlan_idx > 0 && set_wowlan_any(fd, fam, NL80211_ATTR_IFINDEX, wlan_idx, 2) == 0) {
                ok = 1;
            }
            if (p2p_idx > 0) {
                if (set_wowlan_any(fd, fam, NL80211_ATTR_IFINDEX, p2p_idx, 3) == 0 && wlan_idx == 0) {
                    ok = 1;
                }
            } else {
                set_wowlan_any(fd, fam, NL80211_ATTR_WIPHY, 1, 3);
            }
            if (ok) {
                last_wlan_idx = wlan_idx;
                last_p2p_idx = p2p_idx;
            }
        }
    }
    close(fd);
}

static int send_mtk_priv_cmd(const char *ifname, const char *cmd_str) {
    int sock, ret;
    struct mtk_priv_cmd priv;
    struct ifreq ifr;

    if (!ifname || !cmd_str || if_nametoindex(ifname) == 0) {
        return -ENODEV;
    }
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        return -errno;
    }

    memset(&priv, 0, sizeof(priv));
    snprintf(priv.buf, sizeof(priv.buf), "%s", cmd_str);
    priv.used_len = (int)strlen(priv.buf);
    priv.total_len = (int)sizeof(priv.buf);

    memset(&ifr, 0, sizeof(ifr));
    snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", ifname);
    ifr.ifr_data = (char *)&priv;

    ret = ioctl(sock, SIOCDEVPRIVATE + 1, &ifr);
    close(sock);
    return ret < 0 ? -errno : 0;
}

static int read_macaddr(char *buf, size_t buf_len) {
    FILE *fp = fopen("/sys/class/net/wlan0/address", "r");
    char mac[32] = "00:08:22:00:00:00";
    int n;
    if (!buf || buf_len == 0) {
        if (fp) {
            fclose(fp);
        }
        return 0;
    }
    if (fp) {
        if (fgets(mac, sizeof(mac), fp)) {
            size_t len = strlen(mac);
            while (len > 0 && (mac[len - 1] == '\n' || mac[len - 1] == '\r')) {
                mac[--len] = '\0';
            }
        }
        fclose(fp);
    }
    n = snprintf(buf, buf_len, "Macaddr = %s\n", mac);
    return (n > 0 && (size_t)n < buf_len) ? n : 0;
}

static int read_rssi(char *buf, size_t buf_len) {
    FILE *fp = fopen("/proc/net/wireless", "r");
    int rssi = -55;
    int n;
    if (!buf || buf_len == 0) {
        if (fp) {
            fclose(fp);
        }
        return 0;
    }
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
                    } else if (level > 0 && level <= 256) {
                        int dbm = (int)level - 256;
                        if (dbm < 0 && dbm > -120) {
                            rssi = dbm;
                        }
                    }
                }
                break;
            }
        }
        fclose(fp);
    }
    n = snprintf(buf, buf_len, "wlan0 rssi %d\n", rssi);
    return (n > 0 && (size_t)n < buf_len) ? n : 0;
}

static int set_iface_up(const char *ifname, int up) {
    int sock;
    struct ifreq ifr;

    if (!ifname || if_nametoindex(ifname) == 0) {
        return -ENODEV;
    }
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        return -errno;
    }
    memset(&ifr, 0, sizeof(ifr));
    snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", ifname);
    if (ioctl(sock, SIOCGIFFLAGS, &ifr) < 0) {
        int err = -errno;
        close(sock);
        return err;
    }
    if (up) {
        ifr.ifr_flags |= IFF_UP;
    } else {
        ifr.ifr_flags &= ~IFF_UP;
    }
    if (ioctl(sock, SIOCSIFFLAGS, &ifr) < 0) {
        int err = -errno;
        close(sock);
        return err;
    }
    close(sock);
    return 0;
}

int wpa_driver_nl80211_driver_cmd(void *priv, char *cmd, char *buf, size_t buf_len) {
    (void)priv;
    if (!cmd) {
        return -1;
    }
    if (buf && buf_len > 0) {
        buf[0] = '\0';
    }
    if (strcasecmp(cmd, "STOP") == 0) {
        set_iface_up("wlan0", 0);
    } else if (strcasecmp(cmd, "START") == 0) {
        set_iface_up("wlan0", 1);
        ensure_wowlan_enabled(1);
    } else {
        ensure_wowlan_enabled(0);
        if (strcasecmp(cmd, "MACADDR") == 0) {
            ensure_wowlan_enabled(1);
            return read_macaddr(buf, buf_len);
        } else if (strncasecmp(cmd, "RSSI", 4) == 0) {
            return read_rssi(buf, buf_len);
        } else if (strcasecmp(cmd, "LINKSPEED") == 0) {
            int n;
            if (!buf || buf_len == 0) {
                return 0;
            }
            n = snprintf(buf, buf_len, "LinkSpeed 72\n");
            return (n > 0 && (size_t)n < buf_len) ? n : 0;
        } else if (strncasecmp(cmd, "SETSUSPENDMODE ", 15) == 0 ||
                   strncasecmp(cmd, "SETSUSPENDOPT ", 14) == 0) {
            const char *arg = (strncasecmp(cmd, "SETSUSPENDMODE ", 15) == 0) ? (cmd + 15) : (cmd + 14);
            int enable = atoi(arg) ? 1 : 0;
            char kcmd[32];
            if (enable) {
                ensure_wowlan_enabled(1);
            }
            snprintf(kcmd, sizeof(kcmd), "SETSUSPENDMODE %d", enable);
            send_mtk_priv_cmd("wlan0", kcmd);
        }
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

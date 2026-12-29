#include "dde_mac80211.h"
#include "dde_wpa2.h"

/* ==========================================================================
 * Compact mac80211 STA MLME + WPA2-PSK 4-Way Handshake + AES-CCMP bridge
 * ========================================================================== */
#define MAX_SCAN_BSS 16

enum sta_state {
    STA_IDLE = 0,
    STA_AUTH_SENT,
    STA_AUTH_OK,
    STA_ASSOC_SENT,
    STA_ASSOC_OK,
    STA_EAPOL_WAIT_M1,
    STA_EAPOL_WAIT_M3,
    STA_CONNECTED,
};

static struct ieee80211_hw *g_hw = NULL;
static struct ieee80211_vif g_vif;
static struct ieee80211_sta g_ap_sta;
static bool g_hw_started = false;
static bool g_sta_added = false;

static struct dde_wifi_bss g_scan_results[MAX_SCAN_BSS];
static size_t g_scan_count = 0;

static enum sta_state g_state = STA_IDLE;
static u8   g_target_bssid[6];
static u8   g_target_ssid[32];
static size_t g_target_ssid_len = 0;
static u8   g_target_channel = 1;
static u8   g_target_security = DDE_WIFI_SEC_OPEN;
static u16  g_tx_seq = 0;
static u16  g_aid = 0;

/* WPA2-PSK 4-way handshake & CCMP state */
static u8   g_pmk[32];
static u8   g_ptk[48]; /* KCK[16] | KEK[16] | TK[16] */
static u8   g_gtk[16];
static u8   g_gtk_id = 1;
static u8   g_anonce[32];
static u8   g_snonce[32];
static bool g_ptk_installed = false;
static bool g_gtk_installed = false;
static bool g_hw_crypto = false;
static u64  g_tx_pn = 1;
static u64  g_rx_pn_ucast = 0;
static u64  g_rx_pn_mcast = 0;
static struct ieee80211_key_conf g_ptk_conf;
static struct ieee80211_key_conf g_gtk_conf;

static u64  g_stat_tx_frames = 0;
static u64  g_stat_rx_frames = 0;

/* Standard RSN IE for WPA2-PSK / AES-CCMP (20 bytes body + 2 bytes TLV = 22 bytes) */
static const u8 WPA2_RSN_IE[22] = {
    WLAN_EID_RSN, 20,
    0x01, 0x00,             /* Version 1 */
    0x00, 0x0f, 0xac, 0x04, /* Group cipher: CCMP */
    0x01, 0x00,             /* Pairwise count: 1 */
    0x00, 0x0f, 0xac, 0x04, /* Pairwise cipher: CCMP */
    0x01, 0x00,             /* AKM count: 1 */
    0x00, 0x0f, 0xac, 0x02, /* AKM: PSK */
    0x00, 0x00              /* RSN Capabilities */
};

static const u8 LLC_SNAP_HDR[6] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00 };

static inline u16 next_seq_ctrl(void) {
    u16 s = g_tx_seq++;
    return (u16)((s & 0x0fffu) << 4);
}

static inline void put_le16_at(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static inline u16  get_le16_at(const u8 *p)  { return (u16)p[0] | ((u16)p[1] << 8); }
static inline u16  get_be16_at(const u8 *p)  { return ((u16)p[0] << 8) | (u16)p[1]; }
static inline void put_be16_at(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }

static void gen_snonce(u8 out[32]) {
    u64 seed = dde_jiffies() ^ 0x525a45524f383032ULL;
    u32 lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    seed ^= ((u64)hi << 32) | lo;
    for (int i = 0; i < 32; i++) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        out[i] = (u8)(seed >> 33);
    }
}

static void tx_80211_raw(const u8 *frame, size_t len, struct ieee80211_sta *sta) {
    if (!g_hw || !g_hw->ops || !g_hw->ops->tx) return;
    struct sk_buff *skb = alloc_skb((unsigned int)len + 64, GFP_ATOMIC);
    if (!skb) return;
    skb_reserve(skb, 32);
    skb_put_data(skb, frame, (unsigned int)len);
    struct ieee80211_tx_control ctrl;
    ctrl.sta = sta;
    g_hw->ops->tx(g_hw, &ctrl, skb);
    g_stat_tx_frames++;
}

static void tune_channel(u8 channel) {
    if (!g_hw || !g_hw->ops || !g_hw->ops->config) return;
    static struct ieee80211_channel ch;
    memset(&ch, 0, sizeof(ch));
    ch.hw_value = channel;
    if (channel <= 14) {
        ch.band = NL80211_BAND_2GHZ;
        ch.center_freq = (channel == 14) ? 2484u : (2407u + 5u * channel);
    } else {
        ch.band = NL80211_BAND_5GHZ;
        ch.center_freq = 5000u + 5u * channel;
    }
    g_hw->conf.chandef.chan = &ch;
    g_hw->conf.chandef.center_freq1 = ch.center_freq;
    g_hw->ops->config(g_hw, -1, IEEE80211_CONF_CHANGE_CHANNEL);
}

/* --------------------------------------------------------------------------
 * Management frame builders (Probe Req, Open Auth, Assoc Req)
 * -------------------------------------------------------------------------- */
static void send_probe_req(void) {
    u8 buf[64];
    size_t pos = 0;
    put_le16_at(buf + 0, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_PROBE_REQ);
    put_le16_at(buf + 2, 0);
    memset(buf + 4, 0xff, 6);            /* A1 = broadcast */
    memcpy(buf + 10, g_vif.addr, 6);     /* A2 = STA */
    memset(buf + 16, 0xff, 6);           /* A3 = broadcast BSSID */
    put_le16_at(buf + 22, next_seq_ctrl());
    pos = 24;
    /* Wildcard SSID IE */
    buf[pos++] = WLAN_EID_SSID;
    buf[pos++] = 0;
    /* Supported rates */
    buf[pos++] = WLAN_EID_SUPP_RATES;
    buf[pos++] = 4;
    buf[pos++] = 0x82; buf[pos++] = 0x84; buf[pos++] = 0x8b; buf[pos++] = 0x96;
    tx_80211_raw(buf, pos, NULL);
}

static void send_auth_req(void) {
    u8 buf[48];
    put_le16_at(buf + 0, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_AUTH);
    put_le16_at(buf + 2, 0);
    memcpy(buf + 4, g_target_bssid, 6);  /* A1 = AP */
    memcpy(buf + 10, g_vif.addr, 6);     /* A2 = STA */
    memcpy(buf + 16, g_target_bssid, 6); /* A3 = BSSID */
    put_le16_at(buf + 22, next_seq_ctrl());
    put_le16_at(buf + 24, 0); /* Algorithm: Open System */
    put_le16_at(buf + 26, 1); /* Transaction Seq 1 */
    put_le16_at(buf + 28, 0); /* Status 0 */
    tx_80211_raw(buf, 30, NULL);
}

static void send_assoc_req(void) {
    u8 buf[128];
    put_le16_at(buf + 0, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_ASSOC_REQ);
    put_le16_at(buf + 2, 0);
    memcpy(buf + 4, g_target_bssid, 6);
    memcpy(buf + 10, g_vif.addr, 6);
    memcpy(buf + 16, g_target_bssid, 6);
    put_le16_at(buf + 22, next_seq_ctrl());
    u16 capab = (g_target_security == DDE_WIFI_SEC_WPA2) ? 0x0411u : 0x0401u;
    put_le16_at(buf + 24, capab); /* ESS + ShortSlot (+ Privacy if WPA2) */
    put_le16_at(buf + 26, 10);    /* Listen interval */
    size_t pos = 28;
    buf[pos++] = WLAN_EID_SSID;
    buf[pos++] = (u8)g_target_ssid_len;
    memcpy(buf + pos, g_target_ssid, g_target_ssid_len);
    pos += g_target_ssid_len;
    buf[pos++] = WLAN_EID_SUPP_RATES;
    buf[pos++] = 4;
    buf[pos++] = 0x82; buf[pos++] = 0x84; buf[pos++] = 0x8b; buf[pos++] = 0x96;
    if (g_target_security == DDE_WIFI_SEC_WPA2) {
        memcpy(buf + pos, WPA2_RSN_IE, sizeof(WPA2_RSN_IE));
        pos += sizeof(WPA2_RSN_IE);
    }
    tx_80211_raw(buf, pos, NULL);
}

/* --------------------------------------------------------------------------
 * EAPOL-Key (WPA2-PSK 4-Way Handshake)
 * -------------------------------------------------------------------------- */
static void send_eapol_frame(const u8 *eapol, size_t eapol_len) {
    u8 buf[256];
    if (24 + 8 + eapol_len > sizeof(buf)) return;
    put_le16_at(buf + 0, IEEE80211_FTYPE_DATA | IEEE80211_STYPE_DATA | IEEE80211_FCTL_TODS);
    put_le16_at(buf + 2, 0);
    memcpy(buf + 4, g_target_bssid, 6);  /* A1 = BSSID */
    memcpy(buf + 10, g_vif.addr, 6);     /* A2 = SA (STA) */
    memcpy(buf + 16, g_target_bssid, 6); /* A3 = DA (AP) */
    put_le16_at(buf + 22, next_seq_ctrl());
    memcpy(buf + 24, LLC_SNAP_HDR, 6);
    put_be16_at(buf + 30, ETH_P_PAE);
    memcpy(buf + 32, eapol, eapol_len);
    tx_80211_raw(buf, 32 + eapol_len, &g_ap_sta);
}

static void handle_eapol_rx(const u8 *eapol, size_t len) {
    /* 4B EAPOL hdr + 95B EAPOL-Key body = 99B minimum */
    if (len < 99) return;
    u8 ptype = eapol[1];
    u16 body_len = get_be16_at(eapol + 2);
    if (ptype != 3 || (size_t)body_len + 4 > len) return; /* Type 3 = EAPOL-Key */
    u8 desc_type = eapol[4];
    if (desc_type != 2) return; /* 2 = RSN Key Descriptor */

    u16 key_info = get_be16_at(eapol + 5);
    const u8 *replay = eapol + 9;
    const u8 *nonce  = eapol + 17;
    const u8 *rx_mic = eapol + 81;
    u16 kd_len = get_be16_at(eapol + 97);
    if ((size_t)99 + kd_len > len) return;

    bool pairwise = (key_info & 0x0008u) != 0;
    bool ack      = (key_info & 0x0080u) != 0;
    bool mic_flag = (key_info & 0x0100u) != 0;
    bool install  = (key_info & 0x0040u) != 0;
    bool secure   = (key_info & 0x0200u) != 0;
    bool enc_kd   = (key_info & 0x1000u) != 0;

    if ((g_state == STA_ASSOC_OK || g_state == STA_EAPOL_WAIT_M1) && pairwise && ack && !mic_flag) {
        /* M1: capture ANonce, derive PTK, send M2 */
        memcpy(g_anonce, nonce, 32);
        gen_snonce(g_snonce);
        dde_wpa2_derive_ptk(g_pmk, g_target_bssid, g_vif.addr, g_anonce, g_snonce, g_ptk);

        u8 m2[99 + sizeof(WPA2_RSN_IE)];
        memset(m2, 0, sizeof(m2));
        m2[0] = 2; /* 802.1X-2004 */
        m2[1] = 3; /* EAPOL-Key */
        put_be16_at(m2 + 2, (u16)(sizeof(m2) - 4));
        m2[4] = 2; /* RSN */
        put_be16_at(m2 + 5, 0x010Au); /* Version=2 (HMAC-SHA1/AES) | Pairwise | MIC */
        put_be16_at(m2 + 7, 16);      /* Key Length = 16 (CCMP) */
        memcpy(m2 + 9, replay, 8);
        memcpy(m2 + 17, g_snonce, 32);
        put_be16_at(m2 + 97, (u16)sizeof(WPA2_RSN_IE));
        memcpy(m2 + 99, WPA2_RSN_IE, sizeof(WPA2_RSN_IE));

        u8 mic[20];
        dde_hmac_sha1(g_ptk, 16, m2, sizeof(m2), mic);
        memcpy(m2 + 81, mic, 16);

        g_state = STA_EAPOL_WAIT_M3;
        printk("mac80211: WPA2 M1 received -> sending M2\n");
        send_eapol_frame(m2, sizeof(m2));
        return;
    }

    if (g_state == STA_EAPOL_WAIT_M3 && pairwise && ack && mic_flag && install && secure) {
        /* Verify M3 MIC over full EAPOL frame with MIC zeroed */
        size_t full_len = (size_t)body_len + 4;
        if (full_len > 512) return;
        u8 copy[512];
        memcpy(copy, eapol, full_len);
        memset(copy + 81, 0, 16);
        u8 calc_mic[20];
        dde_hmac_sha1(g_ptk, 16, copy, full_len, calc_mic);
        if (memcmp(calc_mic, rx_mic, 16) != 0) {
            printk("mac80211: WPA2 M3 MIC mismatch!\n");
            return;
        }
        /* Unwrap Key Data with KEK (g_ptk + 16) if encrypted, extract GTK KDE */
        if (enc_kd && kd_len >= 24 && (kd_len % 8) == 0 && kd_len <= 256) {
            u8 unwrapped[256];
            size_t ulen = 0;
            if (!dde_aes128_key_unwrap(g_ptk + 16, eapol + 99, kd_len, unwrapped, &ulen)) {
                printk("mac80211: WPA2 M3 AES Key Unwrap failed!\n");
                return;
            }
            /* Walk TLVs inside unwrapped Key Data for GTK KDE (DD len 00 0F AC 01 keyid 00 GTK[16]) */
            size_t off = 0;
            while (off + 2 <= ulen) {
                u8 eid = unwrapped[off];
                u8 elen = unwrapped[off + 1];
                if (eid == 0xdd && elen == 0) break; /* padding */
                if (off + 2 + elen > ulen) break;
                if (eid == 0xdd && elen >= 22 &&
                    unwrapped[off + 2] == 0x00 && unwrapped[off + 3] == 0x0f &&
                    unwrapped[off + 4] == 0xac && unwrapped[off + 5] == 0x01) {
                    g_gtk_id = unwrapped[off + 6] & 0x03u;
                    memcpy(g_gtk, unwrapped + off + 8, 16);
                    g_gtk_installed = true;
                }
                off += 2 + elen;
            }
        }

        /* Send M4 (before installing PTK so M4 goes unencrypted per IEEE 802.11i) */
        u8 m4[99];
        memset(m4, 0, sizeof(m4));
        m4[0] = 2;
        m4[1] = 3;
        put_be16_at(m4 + 2, (u16)(sizeof(m4) - 4));
        m4[4] = 2;
        put_be16_at(m4 + 5, 0x030Au); /* Version=2 | Pairwise | MIC | Secure */
        memcpy(m4 + 9, replay, 8);
        u8 m4_mic[20];
        dde_hmac_sha1(g_ptk, 16, m4, sizeof(m4), m4_mic);
        memcpy(m4 + 81, m4_mic, 16);
        send_eapol_frame(m4, sizeof(m4));

        /* Install PTK & GTK via ops->set_key (fallback to software CCMP on -EOPNOTSUPP) */
        memset(&g_ptk_conf, 0, sizeof(g_ptk_conf));
        g_ptk_conf.cipher = WLAN_CIPHER_SUITE_CCMP;
        g_ptk_conf.icv_len = 8;
        g_ptk_conf.iv_len = 8;
        g_ptk_conf.keyidx = 0;
        g_ptk_conf.flags = IEEE80211_KEY_FLAG_PAIRWISE | IEEE80211_KEY_FLAG_GENERATE_IV;
        g_ptk_conf.keylen = 16;
        memcpy(g_ptk_conf.key, g_ptk + 32, 16);

        g_hw_crypto = false;
        if (g_hw && g_hw->ops && g_hw->ops->set_key) {
            int krc = g_hw->ops->set_key(g_hw, SET_KEY, &g_vif, &g_ap_sta, &g_ptk_conf);
            if (krc == 0) g_hw_crypto = true;
            if (g_gtk_installed) {
                memset(&g_gtk_conf, 0, sizeof(g_gtk_conf));
                g_gtk_conf.cipher = WLAN_CIPHER_SUITE_CCMP;
                g_gtk_conf.icv_len = 8;
                g_gtk_conf.iv_len = 8;
                g_gtk_conf.keyidx = (s8)g_gtk_id;
                g_gtk_conf.keylen = 16;
                memcpy(g_gtk_conf.key, g_gtk, 16);
                (void)g_hw->ops->set_key(g_hw, SET_KEY, &g_vif, NULL, &g_gtk_conf);
            }
        }
        g_ptk_installed = true;
        g_tx_pn = 1;
        g_rx_pn_ucast = 0;
        g_rx_pn_mcast = 0;
        g_state = STA_CONNECTED;
        printk("mac80211: WPA2 4-way handshake COMPLETE (hw_crypto=%d, gtk=%d)\n",
               g_hw_crypto ? 1 : 0, g_gtk_installed ? 1 : 0);
    }
}

/* --------------------------------------------------------------------------
 * RX frame parser (Beacons, ProbeResp, Auth, AssocResp, Data)
 * -------------------------------------------------------------------------- */
static void record_bss(const u8 *bssid, const u8 *ies, size_t ies_len, s8 rssi) {
    u8 ssid[32];
    u8 ssid_len = 0;
    u8 channel = 1;
    u8 security = DDE_WIFI_SEC_OPEN;

    size_t off = 0;
    while (off + 2 <= ies_len) {
        u8 eid = ies[off];
        u8 elen = ies[off + 1];
        if (off + 2 + elen > ies_len) break;
        const u8 *val = ies + off + 2;
        if (eid == WLAN_EID_SSID && elen <= 32) {
            ssid_len = elen;
            memcpy(ssid, val, elen);
        } else if (eid == WLAN_EID_DS_PARAMS && elen >= 1) {
            channel = val[0];
        } else if (eid == WLAN_EID_RSN && elen >= 2) {
            security = DDE_WIFI_SEC_WPA2;
        }
        off += 2 + elen;
    }

    for (size_t i = 0; i < g_scan_count; i++) {
        if (memcmp(g_scan_results[i].bssid, bssid, 6) == 0) {
            g_scan_results[i].rssi = rssi;
            if (ssid_len > 0) {
                g_scan_results[i].ssid_len = ssid_len;
                memcpy(g_scan_results[i].ssid, ssid, ssid_len);
            }
            g_scan_results[i].channel = channel;
            g_scan_results[i].security = security;
            return;
        }
    }
    if (g_scan_count < MAX_SCAN_BSS) {
        struct dde_wifi_bss *b = &g_scan_results[g_scan_count++];
        memset(b, 0, sizeof(*b));
        memcpy(b->bssid, bssid, 6);
        b->ssid_len = ssid_len;
        memcpy(b->ssid, ssid, ssid_len);
        b->channel = channel;
        b->rssi = rssi;
        b->security = security;
    }
}

void ieee80211_rx_napi(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                       struct sk_buff *skb, struct napi_struct *napi) {
    (void)hw; (void)sta; (void)napi;
    if (!skb || skb->len < 24) {
        if (skb) dev_kfree_skb(skb);
        return;
    }
    g_stat_rx_frames++;

    const u8 *f = skb->data;
    size_t flen = skb->len;
    u16 fc = get_le16_at(f);
    u16 ftype = fc & IEEE80211_FCTL_FTYPE;
    u16 stype = fc & IEEE80211_FCTL_STYPE;

    if (ftype == IEEE80211_FTYPE_MGMT) {
        if ((stype == IEEE80211_STYPE_BEACON || stype == IEEE80211_STYPE_PROBE_RESP) && flen >= 36) {
            /* 24B hdr + 12B fixed params (tsf[8] + beacon_int[2] + capab[2]) */
            record_bss(f + 16, f + 36, flen - 36, -50);
        } else if (stype == IEEE80211_STYPE_AUTH && flen >= 30 && g_state == STA_AUTH_SENT) {
            if (memcmp(f + 4, g_vif.addr, 6) == 0 && memcmp(f + 16, g_target_bssid, 6) == 0) {
                u16 seq = get_le16_at(f + 26);
                u16 status = get_le16_at(f + 28);
                if (seq == 2 && status == 0) {
                    printk("mac80211: Open Auth OK\n");
                    g_state = STA_AUTH_OK;
                }
            }
        } else if (stype == IEEE80211_STYPE_ASSOC_RESP && flen >= 30 && g_state == STA_ASSOC_SENT) {
            if (memcmp(f + 4, g_vif.addr, 6) == 0 && memcmp(f + 16, g_target_bssid, 6) == 0) {
                u16 status = get_le16_at(f + 26);
                u16 aid = get_le16_at(f + 28) & 0x3fffu;
                if (status == 0) {
                    g_aid = aid;
                    printk("mac80211: Assoc OK (aid=%u)\n", g_aid);
                    g_state = STA_ASSOC_OK;
                }
            }
        }
        dev_kfree_skb(skb);
        return;
    }

    if (ftype == IEEE80211_FTYPE_DATA && (fc & IEEE80211_FCTL_FROMDS)) {
        const u8 *a1 = f + 4;  /* DA */
        const u8 *a2 = f + 10; /* BSSID */
        if (memcmp(a2, g_target_bssid, 6) != 0) {
            dev_kfree_skb(skb);
            return;
        }
        bool is_mcast = (a1[0] & 0x01u) != 0;
        if (!is_mcast && memcmp(a1, g_vif.addr, 6) != 0) {
            dev_kfree_skb(skb);
            return;
        }

        u8 dec_buf[2400];
        const u8 *plain_frame = f;
        size_t plain_len = flen;

        if (fc & IEEE80211_FCTL_PROTECTED) {
            if (!g_hw_crypto) {
                if (plain_len > sizeof(dec_buf)) { dev_kfree_skb(skb); return; }
                const u8 *key = is_mcast ? g_gtk : (g_ptk + 32);
                if (is_mcast && !g_gtk_installed) { dev_kfree_skb(skb); return; }
                if (!is_mcast && !g_ptk_installed) { dev_kfree_skb(skb); return; }
                uint64_t rx_pn = 0;
                if (!dde_ccmp_decrypt(key, f, flen, dec_buf, &plain_len, &rx_pn)) {
                    printk("mac80211: CCMP decrypt/MIC failed!\n");
                    dev_kfree_skb(skb);
                    return;
                }
                u64 *last_pn = is_mcast ? &g_rx_pn_mcast : &g_rx_pn_ucast;
                if (rx_pn <= *last_pn) {
                    dev_kfree_skb(skb);
                    return;
                }
                *last_pn = rx_pn;
                plain_frame = dec_buf;
            }
        }

        size_t hdr_len = (stype == IEEE80211_STYPE_QOS_DATA) ? 26 : 24;
        if (plain_len < hdr_len + 8) {
            dev_kfree_skb(skb);
            return;
        }
        const u8 *llc = plain_frame + hdr_len;
        if (memcmp(llc, LLC_SNAP_HDR, 6) != 0) {
            dev_kfree_skb(skb);
            return;
        }
        u16 ethertype = get_be16_at(llc + 6);
        const u8 *payload = llc + 8;
        size_t payload_len = plain_len - hdr_len - 8;

        if (ethertype == ETH_P_PAE) {
            handle_eapol_rx(payload, payload_len);
            dev_kfree_skb(skb);
            return;
        }

        /* Only forward regular data frames once connected (and encrypted if WPA2!) */
        if (g_state != STA_CONNECTED) {
            dev_kfree_skb(skb);
            return;
        }
        if (g_target_security == DDE_WIFI_SEC_WPA2 && !(fc & IEEE80211_FCTL_PROTECTED)) {
            dev_kfree_skb(skb);
            return;
        }

        /* Reconstruct 802.3 Ethernet frame: DA(A1) | SA(A3) | EtherType | payload */
        if (14 + payload_len <= 2048) {
            u8 eth[2048];
            memcpy(eth, plain_frame + 4, 6);       /* DA = A1 */
            memcpy(eth + 6, plain_frame + 16, 6);  /* SA = A3 */
            put_be16_at(eth + 12, ethertype);
            memcpy(eth + 14, payload, payload_len);
            dde_host_deliver_rx(eth, 14 + payload_len);
        }
    }

    dev_kfree_skb(skb);
}

/* --------------------------------------------------------------------------
 * mac80211 registration & DDE Wi-Fi API
 * -------------------------------------------------------------------------- */
int ieee80211_get_vht_max_nss(struct ieee80211_vht_cap *cap,
                              enum ieee80211_vht_chanwidth bw,
                              int mcs, bool ext_nss_bw_capable,
                              unsigned int max_vht_nss) {
    (void)cap; (void)bw; (void)mcs; (void)ext_nss_bw_capable;
    return max_vht_nss ? (int)max_vht_nss : 1;
}

struct ieee80211_hw *ieee80211_alloc_hw(size_t priv_data_len, const struct ieee80211_ops *ops) {
    struct ieee80211_hw *hw = (struct ieee80211_hw *)kzalloc(sizeof(*hw), GFP_KERNEL);
    if (!hw) return NULL;
    hw->wiphy = (struct wiphy *)kzalloc(sizeof(struct wiphy), GFP_KERNEL);
    if (!hw->wiphy) { kfree(hw); return NULL; }
    hw->wiphy->hw = hw;
    if (priv_data_len > 0) {
        hw->priv = kzalloc(priv_data_len, GFP_KERNEL);
        if (!hw->priv) { kfree(hw->wiphy); kfree(hw); return NULL; }
    }
    hw->ops = ops;
    hw->queues = 4;
    return hw;
}

int ieee80211_register_hw(struct ieee80211_hw *hw) {
    if (!hw) return -EINVAL;
    hw->registered = true;
    g_hw = hw;
    return 0;
}

void ieee80211_unregister_hw(struct ieee80211_hw *hw) {
    if (g_hw == hw) g_hw = NULL;
    if (hw) hw->registered = false;
}

void ieee80211_free_hw(struct ieee80211_hw *hw) {
    if (!hw) return;
    if (g_hw == hw) g_hw = NULL;
    if (hw->priv) kfree(hw->priv);
    if (hw->wiphy) kfree(hw->wiphy);
    kfree(hw);
}

bool dde_is_wifi_module(void) { return true; }
bool dde_mac80211_has_hw(void) { return g_hw != NULL; }

int32_t dde_mac80211_open(void) {
    if (!g_hw || !g_hw->ops) return -ENODEV;
    if (g_hw_started) return 0;
    if (g_hw->ops->start) {
        int rc = g_hw->ops->start(g_hw);
        if (rc != 0) return rc;
    }
    memset(&g_vif, 0, sizeof(g_vif));
    g_vif.type = NL80211_IFTYPE_STATION;
    memcpy(g_vif.addr, g_hw->wiphy->perm_addr, ETH_ALEN);
    g_vif.bss_conf.vif = &g_vif;
    memcpy(g_vif.bss_conf.addr, g_vif.addr, ETH_ALEN);
    g_vif.link_conf[0] = &g_vif.bss_conf;
    if (g_hw->ops->add_interface) {
        int rc = g_hw->ops->add_interface(g_hw, &g_vif);
        if (rc != 0) return rc;
    }
    g_hw_started = true;
    g_state = STA_IDLE;
    g_scan_count = 0;
    g_ptk_installed = false;
    g_gtk_installed = false;
    return 0;
}

void dde_mac80211_close(void) {
    if (!g_hw || !g_hw_started) return;
    dde_mac80211_disconnect();
    if (g_hw->ops->remove_interface) g_hw->ops->remove_interface(g_hw, &g_vif);
    if (g_hw->ops->stop) g_hw->ops->stop(g_hw, false);
    g_hw_started = false;
}

int32_t dde_mac80211_get_mac(uint8_t out_mac[6]) {
    if (!g_hw || !g_hw->wiphy || !out_mac) return -ENODEV;
    memcpy(out_mac, g_hw->wiphy->perm_addr, ETH_ALEN);
    return 0;
}

int32_t dde_mac80211_link_up(void) {
    return (g_state == STA_CONNECTED) ? 1 : 0;
}

int32_t dde_mac80211_scan(struct dde_wifi_bss *out_bss, size_t max_bss) {
    if (!g_hw_started) return -ENODEV;
    g_scan_count = 0;
    static const u8 scan_channels[] = { 1, 6, 11, 36 };
    for (size_t c = 0; c < ARRAY_SIZE(scan_channels); c++) {
        size_t before = g_scan_count;
        tune_channel(scan_channels[c]);
        send_probe_req();
        unsigned long until = dde_jiffies() + 400;
        while (time_before(dde_jiffies(), until)) {
            dde_core_poll_once();
            if (g_scan_count > before) break;
            udelay(500);
        }
    }
    size_t copy = g_scan_count < max_bss ? g_scan_count : max_bss;
    if (out_bss && copy > 0) memcpy(out_bss, g_scan_results, copy * sizeof(*out_bss));
    return (int32_t)copy;
}

int32_t dde_mac80211_connect(const uint8_t *ssid, size_t ssid_len,
                             const uint8_t *pass, size_t pass_len) {
    if (!g_hw_started || !ssid || ssid_len == 0 || ssid_len > 32) return -EINVAL;
    if (g_scan_count == 0) {
        (void)dde_mac80211_scan(NULL, 0);
    }

    const struct dde_wifi_bss *found = NULL;
    for (size_t i = 0; i < g_scan_count; i++) {
        if (g_scan_results[i].ssid_len == ssid_len &&
            memcmp(g_scan_results[i].ssid, ssid, ssid_len) == 0) {
            found = &g_scan_results[i];
            break;
        }
    }
    if (!found) {
        printk("mac80211: target SSID not found in scan\n");
        return -ENOENT;
    }

    memcpy(g_target_bssid, found->bssid, 6);
    memcpy(g_target_ssid, ssid, ssid_len);
    g_target_ssid_len = ssid_len;
    g_target_channel = found->channel;
    g_target_security = found->security;
    g_ptk_installed = false;
    g_gtk_installed = false;
    g_hw_crypto = false;

    if (g_target_security == DDE_WIFI_SEC_WPA2) {
        if (!pass || pass_len < 8 || pass_len > 63) return -EINVAL;
        printk("mac80211: deriving WPA2 PMK (PBKDF2-HMAC-SHA1 4096)...\n");
        dde_pbkdf2_sha1(pass, pass_len, ssid, ssid_len, 4096, g_pmk, 32);
    }

    tune_channel(g_target_channel);

    /* 1. Open Authentication */
    g_state = STA_AUTH_SENT;
    send_auth_req();
    unsigned long deadline = dde_jiffies() + 2000;
    while (g_state == STA_AUTH_SENT && time_before(dde_jiffies(), deadline)) {
        dde_core_poll_once();
        udelay(500);
    }
    if (g_state != STA_AUTH_OK) return -ETIMEDOUT;

    /* 2. Association */
    g_state = STA_ASSOC_SENT;
    send_assoc_req();
    deadline = dde_jiffies() + 2000;
    while (g_state == STA_ASSOC_SENT && time_before(dde_jiffies(), deadline)) {
        dde_core_poll_once();
        udelay(500);
    }
    if (g_state < STA_ASSOC_OK) return -ETIMEDOUT;

    /* Register AP STA + BSS info with driver */
    memset(&g_ap_sta, 0, sizeof(g_ap_sta));
    memcpy(g_ap_sta.addr, g_target_bssid, 6);
    g_ap_sta.aid = g_aid;
    g_ap_sta.deflink.sta = &g_ap_sta;
    memcpy(g_ap_sta.deflink.addr, g_target_bssid, 6);
    g_ap_sta.link[0] = &g_ap_sta.deflink;
    if (g_hw->ops->sta_add) {
        (void)g_hw->ops->sta_add(g_hw, &g_vif, &g_ap_sta);
        g_sta_added = true;
    } else if (g_hw->ops->sta_state) {
        (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_NOTEXIST, IEEE80211_STA_NONE);
        (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_NONE, IEEE80211_STA_AUTH);
        (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_AUTH, IEEE80211_STA_ASSOC);
        (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_ASSOC, IEEE80211_STA_AUTHORIZED);
        g_sta_added = true;
    }
    memcpy(g_vif.bss_conf.bssid, g_target_bssid, 6);
    g_vif.bss_conf.assoc = true;
    g_vif.bss_conf.aid = g_aid;
    g_vif.cfg.assoc = true;
    g_vif.cfg.aid = g_aid;
    memcpy(g_vif.cfg.ap_addr, g_target_bssid, 6);
    if (g_hw->ops->bss_info_changed) {
        g_hw->ops->bss_info_changed(g_hw, &g_vif, &g_vif.bss_conf,
                                    BSS_CHANGED_ASSOC | BSS_CHANGED_BSSID);
    }

    if (g_target_security == DDE_WIFI_SEC_OPEN) {
        g_state = STA_CONNECTED;
        return 0;
    }

    /* 3. Wait for WPA2-PSK 4-Way Handshake (M1 -> M2 -> M3 -> M4).
     * Note: M1 may have already arrived in the same RX burst as AssocResp! */
    if (g_state == STA_ASSOC_OK) {
        g_state = STA_EAPOL_WAIT_M1;
    }
    deadline = dde_jiffies() + 5000;
    while (g_state != STA_CONNECTED && time_before(dde_jiffies(), deadline)) {
        dde_core_poll_once();
        udelay(500);
    }
    return (g_state == STA_CONNECTED) ? 0 : -EACCES;
}

int32_t dde_mac80211_disconnect(void) {
    if (g_hw && g_hw_started && g_sta_added) {
        if (g_hw->ops->sta_remove) {
            (void)g_hw->ops->sta_remove(g_hw, &g_vif, &g_ap_sta);
        } else if (g_hw->ops->sta_state) {
            (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_AUTHORIZED, IEEE80211_STA_ASSOC);
            (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_ASSOC, IEEE80211_STA_AUTH);
            (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_AUTH, IEEE80211_STA_NONE);
            (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, IEEE80211_STA_NONE, IEEE80211_STA_NOTEXIST);
        }
        g_sta_added = false;
    }
    g_state = STA_IDLE;
    g_ptk_installed = false;
    g_gtk_installed = false;
    return 0;
}

int32_t dde_mac80211_status(struct dde_wifi_status *out_status) {
    if (!out_status) return -EINVAL;
    memset(out_status, 0, sizeof(*out_status));
    out_status->connected = (g_state == STA_CONNECTED) ? 1u : 0u;
    memcpy(out_status->bssid, g_target_bssid, 6);
    out_status->channel = g_target_channel;
    out_status->hw_crypto = g_hw_crypto ? 1u : 0u;
    out_status->tx_frames = g_stat_tx_frames;
    out_status->rx_frames = g_stat_rx_frames;
    return 0;
}

int32_t dde_mac80211_tx_eth(const uint8_t *eth_frame, size_t len) {
    if (g_state != STA_CONNECTED || !eth_frame || len < ETH_HLEN || len > 1600) {
        return -ENETDOWN;
    }
    /* Build 24B 802.11 Data header (ToDS=1) + 8B LLC/SNAP + payload */
    u8 hdr[24];
    put_le16_at(hdr + 0, IEEE80211_FTYPE_DATA | IEEE80211_STYPE_DATA | IEEE80211_FCTL_TODS);
    put_le16_at(hdr + 2, 0);
    memcpy(hdr + 4, g_target_bssid, 6); /* A1 = BSSID */
    memcpy(hdr + 10, eth_frame + 6, 6); /* A2 = SA */
    memcpy(hdr + 16, eth_frame + 0, 6); /* A3 = DA */
    put_le16_at(hdr + 22, next_seq_ctrl());

    size_t payload_len = len - ETH_HLEN;
    u8 plain[2048];
    memcpy(plain, LLC_SNAP_HDR, 6);
    plain[6] = eth_frame[12];
    plain[7] = eth_frame[13];
    memcpy(plain + 8, eth_frame + ETH_HLEN, payload_len);
    size_t plain_len = 8 + payload_len;

    if (g_target_security == DDE_WIFI_SEC_WPA2 && !g_hw_crypto) {
        u8 enc[2200];
        size_t enc_len = 0;
        if (!dde_ccmp_encrypt(g_ptk + 32, 0, g_tx_pn++, hdr, plain, plain_len, enc, &enc_len)) {
            return -EIO;
        }
        tx_80211_raw(enc, enc_len, &g_ap_sta);
    } else {
        u8 raw[2200];
        memcpy(raw, hdr, 24);
        memcpy(raw + 24, plain, plain_len);
        tx_80211_raw(raw, 24 + plain_len, &g_ap_sta);
    }
    return 0;
}

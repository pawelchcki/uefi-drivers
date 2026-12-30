#include "dde_mac80211.h"
#include "dde_wpa2.h"

/* Compact mac80211 STA MLME + WPA2-PSK 4-Way Handshake + AES-CCMP bridge */
_Static_assert(sizeof(struct ieee80211_tx_info) <= sizeof(((struct sk_buff *)0)->cb),
               "ieee80211_tx_info exceeds sk_buff::cb");
#define MAX_SCAN_BSS 64

enum sta_state {
    STA_IDLE = 0, STA_AUTH_SENT, STA_AUTH_OK, STA_ASSOC_SENT,
    STA_ASSOC_OK, STA_EAPOL_WAIT_M1, STA_EAPOL_WAIT_M3,
    STA_EAPOL_M4_SENT, STA_CONNECTED,
};

static struct ieee80211_hw *g_hw = NULL;
static struct ieee80211_vif g_vif;
static struct ieee80211_sta g_ap_sta;
static struct ieee80211_chanctx_conf g_chanctx;
static struct ieee80211_channel g_cur_chan_obj;
static bool g_hw_started = false, g_vif_added = false, g_sta_added = false, g_chanctx_added = false;
static volatile bool g_hw_scan_done = false;
static volatile bool g_hw_scan_aborted = false;

static struct dde_wifi_bss g_scan_results[MAX_SCAN_BSS];
static size_t g_scan_count = 0;

static enum sta_state g_state = STA_IDLE;
static u8     g_target_bssid[6], g_target_ssid[32];
static size_t g_target_ssid_len = 0;
static u8     g_target_channel = 1, g_target_security = DDE_WIFI_SEC_OPEN;
static u16    g_tx_seq = 0, g_aid = 0;

static u8   g_pmk[32], g_ptk[48], g_gtk[16], g_anonce[32], g_snonce[32];
static u8   g_gtk_id = 1;
static u8   g_pending_m1[256];
static size_t g_pending_m1_len = 0;
static bool g_pending_install_keys = false;
static bool g_ptk_installed = false, g_gtk_installed = false;
static bool g_hw_crypto_ptk = false, g_hw_crypto_gtk = false;
static u64  g_eapol_last_replay = 0;
static bool g_eapol_replay_valid = false;
static u64  g_tx_pn = 1, g_rx_pn_ucast[16], g_rx_pn_mcast = 0;
static struct ieee80211_key_conf g_ptk_conf, g_gtk_conf;
static u64  g_stat_tx_frames = 0, g_stat_rx_frames = 0;

static const u8 WPA2_RSN_IE[22] = {
    WLAN_EID_RSN, 20, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x02, 0x00, 0x00,
};
static const u8 LLC_SNAP_HDR[6] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00 };
static const u8 SUPP_RATES_2G[10] = {
    WLAN_EID_SUPP_RATES, 8, 0x82, 0x84, 0x8b, 0x96, 0x0c, 0x12, 0x18, 0x24
};
static const u8 SUPP_RATES_5G[10] = {
    WLAN_EID_SUPP_RATES, 8, 0x8c, 0x12, 0x98, 0x24, 0xb0, 0x48, 0x60, 0x6c
};
static const u8 BCAST_MAC[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

static inline void put_le16_at(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static inline u16  get_le16_at(const u8 *p)  { return (u16)p[0] | ((u16)p[1] << 8); }
static inline u16  get_be16_at(const u8 *p)  { return ((u16)p[0] << 8) | (u16)p[1]; }
static inline void put_be16_at(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static inline u64  get_be64_at(const u8 *p)  {
    return ((u64)p[0] << 56) | ((u64)p[1] << 48) | ((u64)p[2] << 40) | ((u64)p[3] << 32) |
           ((u64)p[4] << 24) | ((u64)p[5] << 16) | ((u64)p[6] << 8)  | (u64)p[7];
}

static void init_80211_hdr(u8 *buf, u16 fc, const u8 a1[6], const u8 a2[6], const u8 a3[6]) {
    put_le16_at(buf + 0, fc);
    put_le16_at(buf + 2, 0);
    memcpy(buf + 4, a1, 6);
    memcpy(buf + 10, a2, 6);
    memcpy(buf + 16, a3, 6);
    put_le16_at(buf + 22, (u16)((g_tx_seq++ & 0x0fffu) << 4));
}

static void gen_snonce(u8 out[32]) {
    u32 lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    u64 seed = dde_jiffies() ^ 0x525a45524f383032ULL ^ (((u64)hi << 32) | lo);
    for (int i = 0; i < 32; i++) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        out[i] = (u8)(seed >> 33);
    }
}

static u8 g_cur_channel = 1;

static int tx_80211_raw_key(const u8 *frame, size_t len,
                            struct ieee80211_sta *sta,
                            struct ieee80211_key_conf *key,
                            u32 tx_flags) {
    if (!g_hw || !g_hw->ops || !g_hw->ops->tx) return -ENODEV;
    if (!frame || len == 0 || len > 2400u) return -EINVAL;
    unsigned int headroom = g_hw->extra_tx_headroom > 64u ? g_hw->extra_tx_headroom : 64u;
    struct sk_buff *skb = alloc_skb((unsigned int)len + headroom + 64u, GFP_ATOMIC);
    if (!skb) return -ENOMEM;
    skb_reserve(skb, headroom);
    skb_put_data(skb, frame, (unsigned int)len);
    struct ieee80211_tx_info *info = IEEE80211_SKB_CB(skb);
    memset(info, 0, sizeof(*info));
    info->flags = tx_flags;
    info->band = (g_cur_channel <= 14) ? NL80211_BAND_2GHZ : NL80211_BAND_5GHZ;
    info->control.vif = &g_vif;
    info->control.hw_key = key;
    info->control.rates[0].idx = 0;
    info->control.rates[0].count = 4;
    info->control.rates[1].idx = -1;
    struct ieee80211_tx_control ctrl = { .sta = sta };
    g_hw->ops->tx(g_hw, &ctrl, skb);
    g_stat_tx_frames++;
    return 0;
}

static int tx_80211_raw(const u8 *frame, size_t len, struct ieee80211_sta *sta) {
    return tx_80211_raw_key(frame, len, sta, NULL, 0);
}

static void fill_channel(struct ieee80211_channel *ch, u8 channel) {
    memset(ch, 0, sizeof(*ch));
    ch->hw_value = channel;
    ch->band = (channel <= 14) ? NL80211_BAND_2GHZ : NL80211_BAND_5GHZ;
    ch->center_freq = (channel == 14) ? 2484u :
                      (channel <= 14) ? (2407u + 5u * channel) : (5000u + 5u * channel);
    ch->max_power = 20;
}

static void tune_channel(u8 channel) {
    if (!g_hw || !g_hw->ops) return;
    g_cur_channel = channel;
    fill_channel(&g_cur_chan_obj, channel);
    g_hw->conf.chandef.chan = &g_cur_chan_obj;
    g_hw->conf.chandef.center_freq1 = g_cur_chan_obj.center_freq;
    g_hw->conf.chandef.width = NL80211_CHAN_WIDTH_20;
    if (g_hw->ops->config) {
        (void)g_hw->ops->config(g_hw, -1, IEEE80211_CONF_CHANGE_CHANNEL);
    }
}

static void release_chanctx(void) {
    if (!g_hw || !g_hw->ops || !g_chanctx_added) return;
    if (g_hw->ops->unassign_vif_chanctx) {
        g_hw->ops->unassign_vif_chanctx(g_hw, &g_vif, &g_vif.bss_conf, &g_chanctx);
    }
    if (g_hw->ops->remove_chanctx) {
        g_hw->ops->remove_chanctx(g_hw, &g_chanctx);
    }
    g_vif.bss_conf.chanctx_conf = NULL;
    g_chanctx_added = false;
}

static void setup_chanctx(u8 channel) {
    release_chanctx();
    fill_channel(&g_cur_chan_obj, channel);
    memset(&g_chanctx, 0, sizeof(g_chanctx));
    g_chanctx.def.chan = &g_cur_chan_obj;
    g_chanctx.def.center_freq1 = g_cur_chan_obj.center_freq;
    g_chanctx.def.width = NL80211_CHAN_WIDTH_20;
    g_chanctx.min_def = g_chanctx.def;
    g_chanctx.rx_chains_static = 2;
    g_chanctx.rx_chains_dynamic = 2;
    if (g_hw && g_hw->ops && g_hw->ops->add_chanctx && g_hw->ops->assign_vif_chanctx) {
        if (g_hw->ops->add_chanctx(g_hw, &g_chanctx) == 0) {
            g_vif.bss_conf.chanctx_conf = &g_chanctx;
            if (g_hw->ops->assign_vif_chanctx(g_hw, &g_vif, &g_vif.bss_conf, &g_chanctx) == 0) {
                g_chanctx_added = true;
            } else {
                g_vif.bss_conf.chanctx_conf = NULL;
                if (g_hw->ops->remove_chanctx) g_hw->ops->remove_chanctx(g_hw, &g_chanctx);
            }
        }
    }
}

void ieee80211_scan_completed(struct ieee80211_hw *hw, struct cfg80211_scan_info *info) {
    (void)hw;
    g_hw_scan_aborted = info ? info->aborted : false;
    g_hw_scan_done = true;
}

static void install_wpa2_keys(void);

static bool poll_until(enum sta_state min_state, unsigned long timeout_ms) {
    unsigned long deadline = dde_jiffies() + timeout_ms;
    while (g_state < min_state && time_before(dde_jiffies(), deadline)) {
        dde_core_poll_once();
        if (g_pending_install_keys) {
            g_pending_install_keys = false;
            /* Flush plaintext EAPOL M4 to hardware before installing PTK/GTK. */
            for (int k = 0; k < 20; k++) {
                dde_core_poll_once();
                udelay(1000);
            }
            install_wpa2_keys();
        }
        udelay(500);
    }
    return g_state >= min_state;
}

/* ---- Management frame builders ---- */

static void send_probe_req(void) {
    u8 buf[64];
    const u8 *rates = (g_cur_channel <= 14) ? SUPP_RATES_2G : SUPP_RATES_5G;
    init_80211_hdr(buf, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_PROBE_REQ,
                   BCAST_MAC, g_vif.addr, BCAST_MAC);
    buf[24] = WLAN_EID_SSID;
    buf[25] = 0;
    memcpy(buf + 26, rates, 10);
    tx_80211_raw(buf, 36, NULL);
}

static void send_auth_req(void) {
    u8 buf[30];
    init_80211_hdr(buf, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_AUTH,
                   g_target_bssid, g_vif.addr, g_target_bssid);
    put_le16_at(buf + 24, 0);
    put_le16_at(buf + 26, 1);
    put_le16_at(buf + 28, 0);
    tx_80211_raw(buf, sizeof(buf), NULL);
}

static void send_assoc_req(void) {
    u8 buf[128];
    const u8 *rates = (g_target_channel <= 14) ? SUPP_RATES_2G : SUPP_RATES_5G;
    init_80211_hdr(buf, IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_ASSOC_REQ,
                   g_target_bssid, g_vif.addr, g_target_bssid);
    put_le16_at(buf + 24, (g_target_security == DDE_WIFI_SEC_WPA2) ? 0x0411u : 0x0401u);
    put_le16_at(buf + 26, 10);
    size_t pos = 28;
    buf[pos++] = WLAN_EID_SSID;
    buf[pos++] = (u8)g_target_ssid_len;
    memcpy(buf + pos, g_target_ssid, g_target_ssid_len);
    pos += g_target_ssid_len;
    memcpy(buf + pos, rates, 10);
    pos += 10;
    if (g_target_security == DDE_WIFI_SEC_WPA2) {
        memcpy(buf + pos, WPA2_RSN_IE, sizeof(WPA2_RSN_IE));
        pos += sizeof(WPA2_RSN_IE);
    }
    tx_80211_raw(buf, pos, NULL);
}

/* ---- WPA2-PSK 4-Way Handshake ---- */

static int send_eapol_key(u16 key_info, u16 key_len, const u8 replay[8],
                          const u8 *nonce, const u8 *kd, size_t kd_len) {
    u8 buf[256];
    size_t eapol_len = 99 + kd_len;
    if (32 + eapol_len > sizeof(buf)) return -EMSGSIZE;

    init_80211_hdr(buf, IEEE80211_FTYPE_DATA | IEEE80211_STYPE_DATA | IEEE80211_FCTL_TODS,
                   g_target_bssid, g_vif.addr, g_target_bssid);
    memcpy(buf + 24, LLC_SNAP_HDR, 6);
    put_be16_at(buf + 30, ETH_P_PAE);

    u8 *e = buf + 32;
    memset(e, 0, eapol_len);
    e[0] = 2; e[1] = 3; e[4] = 2;
    put_be16_at(e + 2, (u16)(eapol_len - 4));
    put_be16_at(e + 5, key_info);
    put_be16_at(e + 7, key_len);
    memcpy(e + 9, replay, 8);
    if (nonce) memcpy(e + 17, nonce, 32);
    if (kd && kd_len) {
        put_be16_at(e + 97, (u16)kd_len);
        memcpy(e + 99, kd, kd_len);
    }
    u8 mic[20];
    dde_hmac_sha1(g_ptk, 16, e, eapol_len, mic);
    memcpy(e + 81, mic, 16);
    return tx_80211_raw_key(buf, 32 + eapol_len, g_sta_added ? &g_ap_sta : NULL, NULL,
                            IEEE80211_TX_CTL_USE_MINRATE);
}

static bool unwrap_m3_gtk(const u8 *kd, size_t kd_len) {
    if (kd_len < 24 || (kd_len % 8) != 0 || kd_len > 416) return false;
    u8 plain[416];
    size_t ulen = 0;
    if (!dde_aes128_key_unwrap(g_ptk + 16, kd, kd_len, plain, &ulen)) {
        printk("mac80211: WPA2 M3 AES Key Unwrap failed!\n");
        return false;
    }
    bool found_gtk = false;
    for (size_t off = 0; off + 2 <= ulen; ) {
        u8 eid = plain[off], elen = plain[off + 1];
        if (eid == 0xdd && elen == 0) break; /* IEEE 802.11i padding marker */
        if (off + 2 + elen > ulen) {
            memzero_explicit(plain, sizeof(plain));
            return false;
        }
        if (eid == 0xdd && elen >= 4 &&
            plain[off + 2] == 0x00 && plain[off + 3] == 0x0f &&
            plain[off + 4] == 0xac && plain[off + 5] == 0x01) {
            if (elen != 22) {
                memzero_explicit(plain, sizeof(plain));
                return false;
            }
            g_gtk_id = plain[off + 6] & 0x03u;
            memcpy(g_gtk, plain + off + 8, 16);
            g_gtk_installed = true;
            found_gtk = true;
        }
        off += 2 + elen;
    }
    memzero_explicit(plain, sizeof(plain));
    return found_gtk;
}

static void install_wpa2_keys(void) {
    memset(&g_ptk_conf, 0, sizeof(g_ptk_conf));
    g_ptk_conf.cipher = WLAN_CIPHER_SUITE_CCMP;
    g_ptk_conf.icv_len = 8;
    g_ptk_conf.iv_len = 8;
    g_ptk_conf.flags = IEEE80211_KEY_FLAG_PAIRWISE;
    g_ptk_conf.keylen = 16;
    memcpy(g_ptk_conf.key, g_ptk + 32, 16);

    g_hw_crypto_ptk = false;
    g_hw_crypto_gtk = false;
    if (g_hw && g_hw->ops && g_hw->ops->set_key) {
        if (g_hw->ops->set_key(g_hw, SET_KEY, &g_vif, &g_ap_sta, &g_ptk_conf) == 0) {
            g_hw_crypto_ptk = true;
        }
        if (g_gtk_installed) {
            memset(&g_gtk_conf, 0, sizeof(g_gtk_conf));
            g_gtk_conf.cipher = WLAN_CIPHER_SUITE_CCMP;
            g_gtk_conf.icv_len = 8;
            g_gtk_conf.iv_len = 8;
            g_gtk_conf.keyidx = (s8)g_gtk_id;
            g_gtk_conf.keylen = 16;
            memcpy(g_gtk_conf.key, g_gtk, 16);
            if (g_hw->ops->set_key(g_hw, SET_KEY, &g_vif, NULL, &g_gtk_conf) == 0) {
                g_hw_crypto_gtk = true;
            }
        }
    }
    g_ptk_installed = true;
    g_tx_pn = 1;
    memset(g_rx_pn_ucast, 0, sizeof(g_rx_pn_ucast));
    g_rx_pn_mcast = 0;
    g_state = STA_CONNECTED;
    printk("mac80211: WPA2 4-way handshake COMPLETE (hw_ptk=%d, hw_gtk=%d, gtk=%d)\n",
           g_hw_crypto_ptk ? 1 : 0, g_hw_crypto_gtk ? 1 : 0, g_gtk_installed ? 1 : 0);
}

static void handle_eapol_rx(const u8 *eapol, size_t len) {
    if (len < 99 || eapol[1] != 3 || eapol[4] != 2) return;
    u16 body_len = get_be16_at(eapol + 2);
    u16 key_info = get_be16_at(eapol + 5);
    u16 kd_len = get_be16_at(eapol + 97);
    if ((size_t)body_len + 4 > len || (size_t)99 + kd_len > len ||
        (size_t)body_len + 4 < (size_t)99 + kd_len) return;
    if ((key_info & 0x0007u) != 2u) return; /* Require WPA2 AES-CCMP (Version 2) */

    const u8 *replay = eapol + 9;
    u64 rcnt = get_be64_at(replay);
    bool pairwise = (key_info & 0x0008u) != 0;
    bool ack      = (key_info & 0x0080u) != 0;
    bool mic_flag = (key_info & 0x0100u) != 0;

    if (pairwise && ack && !mic_flag) {
        if (g_state == STA_ASSOC_OK && !g_sta_added) {
            if (len <= sizeof(g_pending_m1)) {
                memcpy(g_pending_m1, eapol, len);
                g_pending_m1_len = len;
            }
            return;
        }
        if (g_state == STA_EAPOL_WAIT_M1 || g_state == STA_EAPOL_WAIT_M3) {
            if (g_eapol_replay_valid && rcnt <= g_eapol_last_replay) return;
            g_eapol_last_replay = rcnt;
            g_eapol_replay_valid = true;
            memcpy(g_anonce, eapol + 17, 32);
            gen_snonce(g_snonce);
            dde_wpa2_derive_ptk(g_pmk, g_target_bssid, g_vif.addr, g_anonce, g_snonce, g_ptk);
            g_state = STA_EAPOL_WAIT_M3;
            printk("mac80211: WPA2 M1 received -> sending M2\n");
            (void)send_eapol_key(0x010Au, 16, replay, g_snonce, WPA2_RSN_IE, sizeof(WPA2_RSN_IE));
            return;
        }
    }

    if (g_state == STA_EAPOL_WAIT_M3 && pairwise && ack && mic_flag &&
        (key_info & 0x0040u) && (key_info & 0x0200u)) {
        if (!g_eapol_replay_valid || rcnt < g_eapol_last_replay) return;
        if (memcmp(eapol + 17, g_anonce, 32) != 0) {
            printk("mac80211: WPA2 M3 ANonce mismatch!\n");
            return;
        }
        size_t full_len = (size_t)body_len + 4;
        u8 copy[600], calc_mic[20];
        if (full_len > sizeof(copy)) return;
        memcpy(copy, eapol, full_len);
        memset(copy + 81, 0, 16);
        dde_hmac_sha1(g_ptk, 16, copy, full_len, calc_mic);
        u8 diff = 0;
        for (int i = 0; i < 16; i++) diff |= (u8)(calc_mic[i] ^ eapol[81 + i]);
        if (diff != 0) {
            printk("mac80211: WPA2 M3 MIC mismatch!\n");
            return;
        }
        if ((key_info & 0x1000u) && !unwrap_m3_gtk(eapol + 99, kd_len)) return;
        g_eapol_last_replay = rcnt;
        if (send_eapol_key(0x030Au, 0, replay, NULL, NULL, 0) == 0) {
            g_state = STA_EAPOL_M4_SENT;
            g_pending_install_keys = true;
        }
    }
}

/* ---- RX frame parser ---- */

static bool parse_wpa2_rsn_ie(const u8 *val, size_t elen) {
    static const u8 CCMP_SUITE[4] = { 0x00, 0x0f, 0xac, 0x04 };
    static const u8 PSK_AKM[4]    = { 0x00, 0x0f, 0xac, 0x02 };
    /* Minimum: version(2) + group(4) + pw_cnt(2) + 1*pw(4) + akm_cnt(2) + 1*akm(4) = 18 */
    if (elen < 18u) return false;
    if (get_le16_at(val) != 1u) return false;
    if (memcmp(val + 2, CCMP_SUITE, 4) != 0) return false;
    size_t pos = 6u;
    if (pos + 2u > elen) return false;
    u16 pw_cnt = get_le16_at(val + pos);
    pos += 2u;
    if (pw_cnt == 0 || (size_t)pw_cnt > (elen - pos) / 4u) return false;
    bool has_ccmp_pw = false;
    for (u16 i = 0; i < pw_cnt; i++, pos += 4u) {
        if (memcmp(val + pos, CCMP_SUITE, 4) == 0) has_ccmp_pw = true;
    }
    if (!has_ccmp_pw) return false;
    if (pos + 2u > elen) return false;
    u16 akm_cnt = get_le16_at(val + pos);
    pos += 2u;
    if (akm_cnt == 0 || (size_t)akm_cnt > (elen - pos) / 4u) return false;
    bool has_psk_akm = false;
    for (u16 i = 0; i < akm_cnt; i++, pos += 4u) {
        if (memcmp(val + pos, PSK_AKM, 4) == 0) has_psk_akm = true;
    }
    return has_psk_akm;
}

static void record_bss(const u8 *bssid, const u8 *ies, size_t ies_len, s8 rssi) {
    u8 ssid[32], ssid_len = 0, channel = g_cur_channel ? g_cur_channel : 1,
       security = DDE_WIFI_SEC_OPEN;
    bool saw_rsn = false;

    for (size_t off = 0; off + 2 <= ies_len; ) {
        u8 eid = ies[off], elen = ies[off + 1];
        if (off + 2 + elen > ies_len) break;
        const u8 *val = ies + off + 2;
        if (eid == WLAN_EID_SSID && elen <= 32) { ssid_len = elen; memcpy(ssid, val, elen); }
        else if ((eid == WLAN_EID_DS_PARAMS || eid == 61u) && elen >= 1 && val[0] >= 1) channel = val[0];
        else if (eid == WLAN_EID_RSN) {
            saw_rsn = true;
            if (parse_wpa2_rsn_ie(val, elen)) security = DDE_WIFI_SEC_WPA2;
        }
        off += 2 + elen;
    }
    if (channel < 1) return;
    if (saw_rsn && security != DDE_WIFI_SEC_WPA2) return;

    struct dde_wifi_bss *slot = NULL;
    for (size_t i = 0; i < g_scan_count; i++) {
        if (memcmp(g_scan_results[i].bssid, bssid, 6) == 0) { slot = &g_scan_results[i]; break; }
    }
    if (!slot) {
        if (g_scan_count >= MAX_SCAN_BSS || (ssid_len == 0 && g_scan_count >= 48)) return;
        slot = &g_scan_results[g_scan_count++];
        memset(slot, 0, sizeof(*slot));
        memcpy(slot->bssid, bssid, 6);
    }
    if (ssid_len > 0) { slot->ssid_len = ssid_len; memcpy(slot->ssid, ssid, ssid_len); }
    slot->channel = channel;
    slot->rssi = rssi;
    slot->security = security;
}

static void handle_mgmt_rx(const u8 *f, size_t flen, u16 stype) {
    if ((stype == IEEE80211_STYPE_BEACON || stype == IEEE80211_STYPE_PROBE_RESP) && flen >= 36) {
        record_bss(f + 16, f + 36, flen - 36, -50);
        return;
    }
    if (flen < 30 || memcmp(f + 4, g_vif.addr, 6) != 0 ||
        memcmp(f + 16, g_target_bssid, 6) != 0) {
        return;
    }
    if (stype == IEEE80211_STYPE_AUTH && g_state == STA_AUTH_SENT &&
        get_le16_at(f + 26) == 2 && get_le16_at(f + 28) == 0) {
        printk("mac80211: Open Auth OK\n");
        g_state = STA_AUTH_OK;
    } else if (stype == IEEE80211_STYPE_ASSOC_RESP && g_state == STA_ASSOC_SENT &&
               get_le16_at(f + 26) == 0) {
        g_aid = get_le16_at(f + 28) & 0x3fffu;
        printk("mac80211: Assoc OK (aid=%u)\n", g_aid);
        g_state = STA_ASSOC_OK;
    }
}

static void handle_data_rx(const u8 *f, size_t flen, u16 fc, u16 stype, u32 rx_flags) {
    /* Structural validation: only 3-address FromDS Data / QoS-Data, no fragments, no +HTC/Order */
    if (stype != IEEE80211_STYPE_DATA && stype != IEEE80211_STYPE_QOS_DATA) return;
    if ((fc & (IEEE80211_FCTL_TODS | IEEE80211_FCTL_FROMDS)) != IEEE80211_FCTL_FROMDS) return;
    if ((fc & IEEE80211_FCTL_MOREFRAGS) != 0) return;
    if ((fc & IEEE80211_FCTL_ORDER) != 0) return;
    if ((get_le16_at(f + 22) & 0x000fu) != 0) return;

    bool is_qos = (stype == IEEE80211_STYPE_QOS_DATA);
    size_t hdr_len = is_qos ? 26u : 24u;
    if (flen < hdr_len) return;
    u8 tid = 0;
    if (is_qos) {
        u16 qc = get_le16_at(f + 24);
        if (qc & 0x0080u) return; /* Reject A-MSDU */
        tid = (u8)(qc & 0x000fu);
    }

    const u8 *a1 = f + 4, *a2 = f + 10;
    if (memcmp(a2, g_target_bssid, 6) != 0) return;
    bool is_mcast = (a1[0] & 0x01u) != 0;
    if (!is_mcast && memcmp(a1, g_vif.addr, 6) != 0) return;

    u8 dec_buf[2400];
    const u8 *plain = f;
    size_t plain_len = flen;
    bool hw_dec = is_mcast ? g_hw_crypto_gtk : g_hw_crypto_ptk;
    bool already_decrypted = hw_dec && ((rx_flags & RX_FLAG_DECRYPTED) != 0);

    if (fc & IEEE80211_FCTL_PROTECTED) {
        if (already_decrypted) {
            if (plain_len >= hdr_len + 16 &&
                memcmp(plain + hdr_len, LLC_SNAP_HDR, 6) != 0 &&
                memcmp(plain + hdr_len + 8, LLC_SNAP_HDR, 6) == 0) {
                hdr_len += 8;
            }
        } else {
            if (flen > sizeof(dec_buf) || flen < hdr_len + 8 + 8) return;
            if (is_mcast ? !g_gtk_installed : !g_ptk_installed) return;
            const u8 *ccmp = f + hdr_len;
            if (!(ccmp[3] & 0x20u)) return;
            u8 expected_key_id = is_mcast ? (u8)(g_gtk_id & 0x03u) : 0u;
            if ((ccmp[3] >> 6) != expected_key_id) return;
            uint64_t rx_pn = 0;
            if (!dde_ccmp_decrypt(is_mcast ? g_gtk : (g_ptk + 32), f, flen, dec_buf, &plain_len, &rx_pn)) {
                printk("mac80211: CCMP decrypt/MIC failed!\n");
                return;
            }
            u64 *last_pn = is_mcast ? &g_rx_pn_mcast : &g_rx_pn_ucast[tid];
            if (rx_pn <= *last_pn) return;
            *last_pn = rx_pn;
            plain = dec_buf;
        }
    }

    if (plain_len < hdr_len + 8 || memcmp(plain + hdr_len, LLC_SNAP_HDR, 6) != 0) return;

    u16 ethertype = get_be16_at(plain + hdr_len + 6);
    const u8 *payload = plain + hdr_len + 8;
    size_t payload_len = plain_len - hdr_len - 8;

    if (ethertype == ETH_P_PAE) {
        if (!is_mcast) handle_eapol_rx(payload, payload_len);
        return;
    }
    if (g_state != STA_CONNECTED) return;
    if (g_target_security == DDE_WIFI_SEC_WPA2 && !(fc & IEEE80211_FCTL_PROTECTED)) return;

    if (14 + payload_len <= 2048) {
        u8 eth[2048];
        memcpy(eth, plain + 4, 6);
        memcpy(eth + 6, plain + 16, 6);
        put_be16_at(eth + 12, ethertype);
        memcpy(eth + 14, payload, payload_len);
        dde_host_deliver_rx(eth, 14 + payload_len);
    }
}

void ieee80211_rx_napi(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                       struct sk_buff *skb, struct napi_struct *napi) {
    (void)hw; (void)sta; (void)napi;
    if (!skb) return;
    if (skb_is_nonlinear(skb)) {
        if (skb->len > 2400u || skb_linearize(skb) != 0) {
            dev_kfree_skb(skb);
            return;
        }
    }
    if (skb->data && skb->end >= skb->data &&
        skb->len >= 24 && skb->len <= (size_t)(skb->end - skb->data)) {
        g_stat_rx_frames++;
        u32 rx_flags = IEEE80211_SKB_RXCB(skb)->flag;
        u16 fc = get_le16_at(skb->data);
        u16 ftype = fc & IEEE80211_FCTL_FTYPE, stype = fc & IEEE80211_FCTL_STYPE;
        if (ftype == IEEE80211_FTYPE_MGMT) {
            handle_mgmt_rx(skb->data, skb->len, stype);
        } else if (ftype == IEEE80211_FTYPE_DATA && (fc & IEEE80211_FCTL_FROMDS)) {
            handle_data_rx(skb->data, skb->len, fc, stype, rx_flags);
        }
    }
    dev_kfree_skb(skb);
}

/* ---- mac80211 registration & DDE Wi-Fi API ---- */

int ieee80211_get_vht_max_nss(struct ieee80211_vht_cap *cap, enum ieee80211_vht_chanwidth bw,
                              int mcs, bool ext_nss_bw_capable, unsigned int max_vht_nss) {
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
    if (g_hw == hw) {
        g_hw_started = false;
        g_vif_added = false;
        g_sta_added = false;
        g_chanctx_added = false;
        g_state = STA_IDLE;
        g_ptk_installed = false;
        g_gtk_installed = false;
        g_hw_crypto_ptk = false;
        g_hw_crypto_gtk = false;
        g_pending_m1_len = 0;
        g_pending_install_keys = false;
        g_eapol_replay_valid = false;
        g_eapol_last_replay = 0;
        g_hw = NULL;
    }
    if (hw) hw->registered = false;
}

void ieee80211_free_hw(struct ieee80211_hw *hw) {
    if (!hw) return;
    if (g_hw == hw) ieee80211_unregister_hw(hw);
    if (hw->priv) kfree(hw->priv);
    if (hw->wiphy) kfree(hw->wiphy);
    kfree(hw);
}

bool dde_is_wifi_module(void) { return true; }
bool dde_mac80211_has_hw(void) { return g_hw != NULL; }

static void transition_ap_sta(bool add) {
    static const enum ieee80211_sta_state steps[5] = {
        IEEE80211_STA_NOTEXIST, IEEE80211_STA_NONE, IEEE80211_STA_AUTH,
        IEEE80211_STA_ASSOC, IEEE80211_STA_AUTHORIZED,
    };
    if (add) {
        if (g_hw->ops->sta_add) {
            (void)g_hw->ops->sta_add(g_hw, &g_vif, &g_ap_sta);
        } else if (g_hw->ops->sta_state) {
            for (int i = 0; i < 4; i++)
                (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, steps[i], steps[i + 1]);
        }
        g_sta_added = true;
    } else if (g_sta_added) {
        if (g_hw->ops->sta_remove) {
            (void)g_hw->ops->sta_remove(g_hw, &g_vif, &g_ap_sta);
        } else if (g_hw->ops->sta_state) {
            for (int i = 4; i > 0; i--)
                (void)g_hw->ops->sta_state(g_hw, &g_vif, &g_ap_sta, steps[i], steps[i - 1]);
        }
        g_sta_added = false;
    }
}

int32_t dde_mac80211_open(void) {
    if (!g_hw || !g_hw->ops) return -ENODEV;
    if (g_hw_started) return 0;
    if (g_hw->vif_data_size > sizeof(g_vif.drv_priv) ||
        g_hw->sta_data_size > sizeof(g_ap_sta.drv_priv) ||
        g_hw->chanctx_data_size > sizeof(g_chanctx.drv_priv)) {
        printk("mac80211: drv_priv overflow vif=%u sta=%u ctx=%u\n",
               (unsigned)g_hw->vif_data_size, (unsigned)g_hw->sta_data_size,
               (unsigned)g_hw->chanctx_data_size);
        return -ENOMEM;
    }
    if (g_hw->ops->start) {
        int rc = g_hw->ops->start(g_hw);
        if (rc != 0) return rc;
    }
    memset(&g_vif, 0, sizeof(g_vif));
    g_vif.type = NL80211_IFTYPE_STATION;
    memcpy(g_vif.addr, g_hw->wiphy->perm_addr, ETH_ALEN);
    g_vif.bss_conf.vif = &g_vif;
    g_vif.bss_conf.qos = true;
    memcpy(g_vif.bss_conf.addr, g_vif.addr, ETH_ALEN);
    g_vif.link_conf[0] = &g_vif.bss_conf;
    g_vif_added = false;
    if (g_hw->ops->add_interface) {
        int rc = g_hw->ops->add_interface(g_hw, &g_vif);
        if (rc != 0) {
            if (g_hw->ops->stop) g_hw->ops->stop(g_hw, false);
            return rc;
        }
        g_vif_added = true;
    }
    if (g_hw->ops->conf_tx) {
        static const struct ieee80211_tx_queue_params wmm[4] = {
            { .txop = 47, .cw_min = 3,  .cw_max = 7,    .aifs = 2 },
            { .txop = 94, .cw_min = 7,  .cw_max = 15,   .aifs = 2 },
            { .txop = 0,  .cw_min = 15, .cw_max = 1023, .aifs = 3 },
            { .txop = 0,  .cw_min = 15, .cw_max = 1023, .aifs = 7 },
        };
        for (u16 q = 0; q < 4; q++) {
            (void)g_hw->ops->conf_tx(g_hw, &g_vif, 0, q, &wmm[q]);
        }
    }
    if (g_hw->ops->configure_filter) {
        unsigned int total = FIF_ALLMULTI | FIF_OTHER_BSS | FIF_BCN_PRBRESP_PROMISC;
        g_hw->ops->configure_filter(g_hw, total, &total, 0);
    }
    g_hw_started = true;
    g_state = STA_IDLE;
    g_scan_count = 0;
    g_ptk_installed = g_gtk_installed = false;
    g_hw_crypto_ptk = g_hw_crypto_gtk = false;
    g_eapol_replay_valid = false;
    g_eapol_last_replay = 0;
    memset(g_rx_pn_ucast, 0, sizeof(g_rx_pn_ucast));
    g_rx_pn_mcast = 0;
    return 0;
}

void dde_mac80211_close(void) {
    if (!g_hw || !g_hw->ops || !g_hw_started) return;
    dde_mac80211_disconnect();
    if (g_vif_added && g_hw->ops->remove_interface) {
        g_hw->ops->remove_interface(g_hw, &g_vif);
        g_vif_added = false;
    }
    if (g_hw->ops->stop) g_hw->ops->stop(g_hw, false);
    g_hw_started = false;
}

int32_t dde_mac80211_get_mac(uint8_t out_mac[6]) {
    if (!g_hw || !g_hw->wiphy || !out_mac) return -ENODEV;
    memcpy(out_mac, g_hw->wiphy->perm_addr, ETH_ALEN);
    return 0;
}

int32_t dde_mac80211_link_up(void) { return (g_state == STA_CONNECTED) ? 1 : 0; }

int32_t dde_mac80211_scan(struct dde_wifi_bss *out_bss, size_t max_bss) {
    if (!g_hw || !g_hw->ops || !g_hw_started) return -ENODEV;
    g_scan_count = 0;
    static const u8 scan_channels[] = { 1, 6, 11, 36, 40, 44, 48, 149, 153, 157, 161 };
    if (g_hw->ops->hw_scan) {
        static struct ieee80211_scan_request sreq;
        static struct ieee80211_channel chs[ARRAY_SIZE(scan_channels)];
        static struct cfg80211_ssid wildcard_ssid;
        memset(&sreq, 0, sizeof(sreq));
        memset(&wildcard_ssid, 0, sizeof(wildcard_ssid));
        for (size_t c = 0; c < ARRAY_SIZE(scan_channels); c++) {
            fill_channel(&chs[c], scan_channels[c]);
            sreq.req.channels[c] = &chs[c];
        }
        sreq.req.n_channels = ARRAY_SIZE(scan_channels);
        sreq.req.ssids = &wildcard_ssid;
        sreq.req.n_ssids = 1;
        memset(sreq.req.bssid, 0xff, ETH_ALEN);
        sreq.req.wiphy = g_hw->wiphy;
        g_hw_scan_done = false;
        g_hw_scan_aborted = false;
        int rc = g_hw->ops->hw_scan(g_hw, &g_vif, &sreq);
        if (rc != 0) {
            printk("mac80211: hw_scan failed rc=%d\n", rc);
            return rc;
        }
        unsigned long until = dde_jiffies() + 6000;
        while (!g_hw_scan_done && time_before(dde_jiffies(), until)) {
            dde_core_poll_once();
            udelay(500);
        }
        if (!g_hw_scan_done) {
            if (g_hw->ops->cancel_hw_scan) {
                g_hw->ops->cancel_hw_scan(g_hw, &g_vif);
            }
            printk("mac80211: hw_scan timed out bss=%u rx=%llu\n",
                   (unsigned)g_scan_count, (unsigned long long)g_stat_rx_frames);
            return -ETIMEDOUT;
        }
        if (g_hw_scan_aborted) {
            printk("mac80211: hw_scan aborted bss=%u rx=%llu\n",
                   (unsigned)g_scan_count, (unsigned long long)g_stat_rx_frames);
            return -EIO;
        }
        printk("mac80211: hw_scan done=1 bss=%u rx=%llu\n",
               (unsigned)g_scan_count, (unsigned long long)g_stat_rx_frames);
    } else {
        for (size_t c = 0; c < ARRAY_SIZE(scan_channels); c++) {
            tune_channel(scan_channels[c]);
            send_probe_req();
            unsigned long start = dde_jiffies();
            unsigned long mid = start + 110;
            unsigned long until = start + 220;
            bool second_probe = false;
            while (time_before(dde_jiffies(), until)) {
                if (!second_probe && time_after_eq(dde_jiffies(), mid)) {
                    second_probe = true;
                    send_probe_req();
                }
                dde_core_poll_once();
                udelay(500);
            }
        }
        printk("mac80211: scan done bss=%u rx=%llu tx=%llu\n",
               (unsigned)g_scan_count, (unsigned long long)g_stat_rx_frames,
               (unsigned long long)g_stat_tx_frames);
    }
    for (size_t i = 0; i < g_scan_count && i < 6; i++) {
        char sbuf[33];
        size_t sl = g_scan_results[i].ssid_len;
        if (sl > 32) sl = 32;
        memcpy(sbuf, g_scan_results[i].ssid, sl);
        sbuf[sl] = '\0';
        printk("mac80211: bss[%u] ch=%u sec=%u ssid=%s\n",
               (unsigned)i, (unsigned)g_scan_results[i].channel,
               (unsigned)g_scan_results[i].security, sbuf);
    }
    size_t copy = g_scan_count < max_bss ? g_scan_count : max_bss;
    if (out_bss && copy > 0) memcpy(out_bss, g_scan_results, copy * sizeof(*out_bss));
    return (int32_t)copy;
}

int32_t dde_mac80211_connect(const uint8_t *ssid, size_t ssid_len,
                             const uint8_t *pass, size_t pass_len) {
    if (!g_hw || !g_hw->ops || !g_hw_started) return -ENODEV;
    if (!ssid || ssid_len == 0 || ssid_len > 32) return -EINVAL;
    const u8 required_sec = (pass && pass_len > 0) ? DDE_WIFI_SEC_WPA2 : DDE_WIFI_SEC_OPEN;
    if (required_sec == DDE_WIFI_SEC_WPA2 && (pass_len < 8 || pass_len > 63)) return -EINVAL;
    if (g_scan_count == 0) {
        int32_t sret = dde_mac80211_scan(NULL, 0);
        if (sret < 0) return sret;
    }

    const struct dde_wifi_bss *found = NULL;
    for (size_t i = 0; i < g_scan_count; i++) {
        if (g_scan_results[i].ssid_len == ssid_len &&
            memcmp(g_scan_results[i].ssid, ssid, ssid_len) == 0 &&
            g_scan_results[i].security == required_sec) {
            if (!found || (g_scan_results[i].channel > 14 && found->channel <= 14)) {
                found = &g_scan_results[i];
            }
        }
    }
    if (!found) {
        printk("mac80211: target SSID with required security not found in scan\n");
        return -ENOENT;
    }

    dde_mac80211_disconnect();

    memcpy(g_target_bssid, found->bssid, 6);
    memcpy(g_target_ssid, ssid, ssid_len);
    g_target_ssid_len = ssid_len;
    g_target_channel = found->channel;
    g_target_security = required_sec;
    g_ptk_installed = g_gtk_installed = false;
    g_hw_crypto_ptk = g_hw_crypto_gtk = false;
    g_eapol_replay_valid = false;
    g_eapol_last_replay = 0;
    memset(g_rx_pn_ucast, 0, sizeof(g_rx_pn_ucast));
    g_rx_pn_mcast = 0;
    g_pending_m1_len = 0;
    g_pending_install_keys = false;

    if (g_target_security == DDE_WIFI_SEC_WPA2) {
        printk("mac80211: deriving WPA2 PMK (PBKDF2-HMAC-SHA1 4096)...\n");
        dde_pbkdf2_sha1(pass, pass_len, ssid, ssid_len, 4096, g_pmk, 32);
    }

    setup_chanctx(g_target_channel);
    tune_channel(g_target_channel);

    struct ieee80211_prep_tx_info prep = { .duration = 3000 };
    if (g_hw->ops->mgd_prepare_tx && g_chanctx_added) {
        g_hw->ops->mgd_prepare_tx(g_hw, &g_vif, &prep);
    }

    g_state = STA_AUTH_SENT;
    send_auth_req();
    if (!poll_until(STA_AUTH_OK, 2000)) {
        if (g_hw->ops->mgd_complete_tx && g_chanctx_added) g_hw->ops->mgd_complete_tx(g_hw, &g_vif, &prep);
        dde_mac80211_disconnect();
        return -ETIMEDOUT;
    }

    g_state = STA_ASSOC_SENT;
    send_assoc_req();
    if (!poll_until(STA_ASSOC_OK, 2000)) {
        if (g_hw->ops->mgd_complete_tx && g_chanctx_added) g_hw->ops->mgd_complete_tx(g_hw, &g_vif, &prep);
        dde_mac80211_disconnect();
        return -ETIMEDOUT;
    }

    memcpy(g_vif.bss_conf.bssid, g_target_bssid, 6);
    memcpy(g_vif.cfg.ap_addr, g_target_bssid, 6);
    g_vif.bss_conf.assoc = g_vif.cfg.assoc = true;
    g_vif.bss_conf.aid = g_vif.cfg.aid = g_aid;
    g_vif.bss_conf.beacon_int = 100;
    g_vif.bss_conf.dtim_period = 3;

    memset(&g_ap_sta, 0, sizeof(g_ap_sta));
    memcpy(g_ap_sta.addr, g_target_bssid, 6);
    g_ap_sta.aid = g_aid;
    g_ap_sta.deflink.sta = &g_ap_sta;
    memcpy(g_ap_sta.deflink.addr, g_target_bssid, 6);
    g_ap_sta.deflink.supp_rates[NL80211_BAND_2GHZ] = 0xfffu;
    g_ap_sta.deflink.supp_rates[NL80211_BAND_5GHZ] = 0xffu;
    g_ap_sta.link[0] = &g_ap_sta.deflink;
    transition_ap_sta(true);

    if (g_hw->ops->bss_info_changed) {
        g_hw->ops->bss_info_changed(g_hw, &g_vif, &g_vif.bss_conf,
                                    BSS_CHANGED_ASSOC | BSS_CHANGED_BSSID | BSS_CHANGED_QOS);
    }
    if (g_hw->ops->mgd_complete_tx && g_chanctx_added) {
        prep.success = true;
        g_hw->ops->mgd_complete_tx(g_hw, &g_vif, &prep);
    }

    if (g_target_security == DDE_WIFI_SEC_OPEN) { g_state = STA_CONNECTED; return 0; }
    if (g_state == STA_ASSOC_OK) g_state = STA_EAPOL_WAIT_M1;
    if (g_pending_m1_len > 0) {
        size_t plen = g_pending_m1_len;
        g_pending_m1_len = 0;
        handle_eapol_rx(g_pending_m1, plen);
    }
    if (!(poll_until(STA_CONNECTED, 5000) && g_ptk_installed)) {
        dde_mac80211_disconnect();
        return -EACCES;
    }
    return 0;
}

int32_t dde_mac80211_disconnect(void) {
    if (g_hw && g_hw->ops && g_hw_started) {
        if (g_hw->ops->set_key) {
            if (g_hw_crypto_ptk) {
                (void)g_hw->ops->set_key(g_hw, DISABLE_KEY, &g_vif,
                                         g_sta_added ? &g_ap_sta : NULL, &g_ptk_conf);
            }
            if (g_hw_crypto_gtk) {
                (void)g_hw->ops->set_key(g_hw, DISABLE_KEY, &g_vif, NULL, &g_gtk_conf);
            }
        }
        if (g_vif.bss_conf.assoc || g_vif.cfg.assoc) {
            g_vif.bss_conf.assoc = false;
            g_vif.cfg.assoc = false;
            g_vif.bss_conf.aid = 0;
            g_vif.cfg.aid = 0;
            memset(g_vif.bss_conf.bssid, 0, 6);
            memset(g_vif.cfg.ap_addr, 0, 6);
            if (g_hw->ops->bss_info_changed) {
                g_hw->ops->bss_info_changed(g_hw, &g_vif, &g_vif.bss_conf,
                                            BSS_CHANGED_ASSOC | BSS_CHANGED_BSSID);
            }
        }
        transition_ap_sta(false);
        release_chanctx();
    }
    g_state = STA_IDLE;
    g_ptk_installed = g_gtk_installed = false;
    g_hw_crypto_ptk = g_hw_crypto_gtk = false;
    g_pending_m1_len = 0;
    g_pending_install_keys = false;
    g_eapol_replay_valid = false;
    g_eapol_last_replay = 0;
    g_tx_pn = 1;
    memset(g_rx_pn_ucast, 0, sizeof(g_rx_pn_ucast));
    g_rx_pn_mcast = 0;
    memzero_explicit(g_pmk, sizeof(g_pmk));
    memzero_explicit(g_ptk, sizeof(g_ptk));
    memzero_explicit(g_gtk, sizeof(g_gtk));
    memzero_explicit(&g_ptk_conf, sizeof(g_ptk_conf));
    memzero_explicit(&g_gtk_conf, sizeof(g_gtk_conf));
    return 0;
}

int32_t dde_mac80211_status(struct dde_wifi_status *out_status) {
    if (!out_status) return -EINVAL;
    memset(out_status, 0, sizeof(*out_status));
    out_status->connected = (g_state == STA_CONNECTED) ? 1u : 0u;
    memcpy(out_status->bssid, g_target_bssid, 6);
    out_status->channel = g_target_channel;
    out_status->hw_crypto = (g_hw_crypto_ptk || g_hw_crypto_gtk) ? 1u : 0u;
    out_status->tx_frames = g_stat_tx_frames;
    out_status->rx_frames = g_stat_rx_frames;
    return 0;
}

int32_t dde_mac80211_tx_eth(const uint8_t *eth_frame, size_t len) {
    if (g_state != STA_CONNECTED || !eth_frame || len < ETH_HLEN || len > 1600) {
        return -ENETDOWN;
    }
    u8 hdr[24], plain[2048], out[2200];
    init_80211_hdr(hdr, IEEE80211_FTYPE_DATA | IEEE80211_STYPE_DATA | IEEE80211_FCTL_TODS,
                   g_target_bssid, eth_frame + 6, eth_frame);

    size_t payload_len = len - ETH_HLEN;
    memcpy(plain, LLC_SNAP_HDR, 6);
    plain[6] = eth_frame[12];
    plain[7] = eth_frame[13];
    memcpy(plain + 8, eth_frame + ETH_HLEN, payload_len);
    size_t plain_len = 8 + payload_len;

    if (g_target_security == DDE_WIFI_SEC_WPA2 && !g_hw_crypto_ptk) {
        size_t enc_len = 0;
        if (!dde_ccmp_encrypt(g_ptk + 32, 0, g_tx_pn++, hdr, plain, plain_len, out, &enc_len)) {
            return -EIO;
        }
        return tx_80211_raw(out, enc_len, &g_ap_sta);
    } else if (g_target_security == DDE_WIFI_SEC_WPA2 && g_hw_crypto_ptk) {
        put_le16_at(hdr + 0, get_le16_at(hdr + 0) | IEEE80211_FCTL_PROTECTED);
        memcpy(out, hdr, 24);
        size_t off = 24;
        if (g_ptk_conf.flags & IEEE80211_KEY_FLAG_GENERATE_IV) {
            u64 pn = g_tx_pn++;
            out[off + 0] = (u8)(pn & 0xffu);
            out[off + 1] = (u8)((pn >> 8) & 0xffu);
            out[off + 2] = 0;
            out[off + 3] = (u8)(0x20u | ((g_ptk_conf.keyidx & 3) << 6));
            out[off + 4] = (u8)((pn >> 16) & 0xffu);
            out[off + 5] = (u8)((pn >> 24) & 0xffu);
            out[off + 6] = (u8)((pn >> 32) & 0xffu);
            out[off + 7] = (u8)((pn >> 40) & 0xffu);
            off += 8;
        }
        memcpy(out + off, plain, plain_len);
        return tx_80211_raw_key(out, off + plain_len, &g_ap_sta, &g_ptk_conf, 0);
    } else {
        memcpy(out, hdr, 24);
        memcpy(out + 24, plain, plain_len);
        return tx_80211_raw(out, 24 + plain_len, &g_ap_sta);
    }
}

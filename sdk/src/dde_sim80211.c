/* Simulated 802.11 PCI radio driver (`sim80211`) implementing standard Linux
 * `struct ieee80211_ops` on top of our unmodified upstream Linux 6.18.39 e1000
 * PCI NIC as a raw L2 RF air medium (EtherType 0x88B5).
 *
 * This lets QEMU OVMF UEFI execute the FULL 802.11 STA MLME + WPA2-PSK 4-way
 * handshake + AES-CCMP encryption + smoltcp DHCP/ICMP/TCP stack end-to-end
 * over real PCI DMA hardware before touching a physical Wi-Fi card!
 */
#include "dde_mac80211.h"

#define SIM80211_ETHERTYPE 0x88B5u

extern int32_t dde_core_raw_eth_tx(const uint8_t *data, size_t len);
extern void    dde_core_set_rx_interceptor(bool (*fn)(const uint8_t *frame, size_t len));

struct sim80211_priv {
    u8   mac[6];
    u8   channel;
    bool started;
};

static struct ieee80211_hw *g_sim_hw = NULL;

static bool sim80211_air_rx(const uint8_t *frame, size_t len) {
    /* RF air wrapper: dst[6] src[6] 0x88 0xB5 ch_lo ch_hi | 802.11 frame... */
    if (len < 16 + 24) return false;
    u16 et = ((u16)frame[12] << 8) | frame[13];
    if (et != SIM80211_ETHERTYPE) return false;

    if (!g_sim_hw) return true;
    struct sim80211_priv *priv = (struct sim80211_priv *)g_sim_hw->priv;
    u16 rx_ch = ((u16)frame[14] << 8) | (u16)frame[15];
    if (!priv->started) return true;
    if (priv->channel != 0 && rx_ch != 0 && rx_ch != priv->channel) {
        return true; /* tuned to a different RF channel */
    }

    size_t wlen = len - 16;
    struct sk_buff *skb = alloc_skb((unsigned int)wlen + 32, GFP_ATOMIC);
    if (!skb) return true;
    skb_put_data(skb, frame + 16, (unsigned int)wlen);
    ieee80211_rx_napi(g_sim_hw, NULL, skb, NULL);
    return true;
}

static void sim80211_tx(struct ieee80211_hw *hw, struct ieee80211_tx_control *ctrl,
                        struct sk_buff *skb) {
    (void)ctrl;
    if (!hw || !hw->priv) {
        if (skb) dev_kfree_skb(skb);
        return;
    }
    struct sim80211_priv *priv = (struct sim80211_priv *)hw->priv;
    if (skb && !skb_is_nonlinear(skb) && skb->len > 0 && skb->len <= 2048u - 16u &&
        skb->data && skb->end >= skb->data &&
        skb->len <= (size_t)(skb->end - skb->data)) {
        u8 air[2048];
        memset(air, 0xff, 6);             /* broadcast over air medium */
        memcpy(air + 6, priv->mac, 6);
        air[12] = (u8)(SIM80211_ETHERTYPE >> 8);
        air[13] = (u8)(SIM80211_ETHERTYPE & 0xff);
        air[14] = 0;
        air[15] = priv->channel;
        memcpy(air + 16, skb->data, skb->len);
        (void)dde_core_raw_eth_tx(air, 16 + skb->len);
    }
    ieee80211_tx_status(hw, skb);
}

static int sim80211_start(struct ieee80211_hw *hw) {
    struct sim80211_priv *priv = (struct sim80211_priv *)hw->priv;
    priv->started = true;
    /* QEMU's e1000 holds RX frames for ~500 ms during emulated PHY autoneg
     * after ndo_open(); let the virtual air link settle before channel 1 scan. */
    unsigned long until = dde_jiffies() + 600;
    while (time_before(dde_jiffies(), until)) {
        dde_core_poll_once();
        udelay(1000);
    }
    return 0;
}

static void sim80211_stop(struct ieee80211_hw *hw, bool suspend) {
    (void)suspend;
    struct sim80211_priv *priv = (struct sim80211_priv *)hw->priv;
    priv->started = false;
}

static int sim80211_add_iface(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif;
    return 0;
}

static void sim80211_remove_iface(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif;
}

static int sim80211_config(struct ieee80211_hw *hw, int radio_idx, u32 changed) {
    (void)radio_idx;
    struct sim80211_priv *priv = (struct sim80211_priv *)hw->priv;
    if ((changed & IEEE80211_CONF_CHANGE_CHANNEL) && hw->conf.chandef.chan) {
        priv->channel = (u8)hw->conf.chandef.chan->hw_value;
    }
    return 0;
}

static void sim80211_bss_info_changed(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                      struct ieee80211_bss_conf *info, u64 changed) {
    (void)hw; (void)vif; (void)info; (void)changed;
}

static int sim80211_sta_add(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                            struct ieee80211_sta *sta) {
    (void)hw; (void)vif; (void)sta;
    return 0;
}

static int sim80211_sta_remove(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                               struct ieee80211_sta *sta) {
    (void)hw; (void)vif; (void)sta;
    return 0;
}

static int sim80211_set_key(struct ieee80211_hw *hw, enum set_key_cmd cmd,
                            struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                            struct ieee80211_key_conf *key) {
    (void)hw; (void)cmd; (void)vif; (void)sta; (void)key;
    /* Request software AES-CCMP in dde_mac80211 so our full CCMP crypto path is exercised! */
    return -EOPNOTSUPP;
}

static const struct ieee80211_ops sim80211_ops = {
    .tx               = sim80211_tx,
    .start            = sim80211_start,
    .stop             = sim80211_stop,
    .add_interface    = sim80211_add_iface,
    .remove_interface = sim80211_remove_iface,
    .config           = sim80211_config,
    .bss_info_changed = sim80211_bss_info_changed,
    .sta_add          = sim80211_sta_add,
    .sta_remove       = sim80211_sta_remove,
    .set_key          = sim80211_set_key,
};

/* Called by dde_core.c right after e1000 finishes probing when linked into sim80211.rdrv. */
int dde_post_probe_attach_sim80211(const u8 mac[6]) {
    struct ieee80211_hw *hw = ieee80211_alloc_hw(sizeof(struct sim80211_priv), &sim80211_ops);
    if (!hw) return -ENOMEM;
    struct sim80211_priv *priv = (struct sim80211_priv *)hw->priv;
    memcpy(priv->mac, mac, 6);
    priv->channel = 1;
    SET_IEEE80211_PERM_ADDR(hw, mac);
    int rc = ieee80211_register_hw(hw);
    if (rc != 0) {
        ieee80211_free_hw(hw);
        return rc;
    }
    g_sim_hw = hw;
    dde_core_set_rx_interceptor(sim80211_air_rx);
    printk("sim80211: virtual 802.11 radio attached over e1000 air medium\n");
    return 0;
}

#ifndef UEFI_DRIVERS_MAC80211_H
#define UEFI_DRIVERS_MAC80211_H

#include "dde_linux_compat.h"
#include "dde_host.h"
#include "upstream_hdrs/nl80211.h"
#include "upstream_hdrs/ieee80211.h"
#include "upstream_hdrs/ieee80211_radiotap.h"

/* Forward declarations to avoid prototype-scoped struct warnings */
struct task_struct;
struct led_classdev;
struct mtk_wed_device;
struct wiphy;
struct ieee80211_hw;
struct ieee80211_vif;
struct ieee80211_sta;
struct ieee80211_channel;
struct cfg80211_chan_def;
struct ieee80211_chanctx_conf;
struct ieee80211_scan_ies;

#define ETH_P_PAE                   0x888Eu
#define IEEE80211_MAX_CHAINS        4
#define IEEE80211_TX_MAX_RATES      4
#define IEEE80211_RATE_SHORT_PREAMBLE BIT(0)
#define IEEE80211_CHAN_DISABLED     BIT(0)
#define IEEE80211_CHAN_NO_IR        BIT(1)
#define IEEE80211_CHAN_RADAR        BIT(3)
#define IEEE80211_TX_CTL_NO_CCK_RATE BIT(5)
#define IEEE80211_TX_CTL_NO_ACK      BIT(1)
#define IEEE80211_TX_CTL_REQ_TX_STATUS BIT(0)
#define IEEE80211_TX_STAT_ACK        BIT(9)
#define IEEE80211_TX_STAT_TX_FILTERED BIT(8)
#define IEEE80211_TX_STAT_NOACK_TRANSMITTED BIT(10)
#define IEEE80211_TX_CTL_AMPDU       BIT(12)
#define IEEE80211_TX_CTL_INJECTED    BIT(17)
#define IEEE80211_TX_CTL_FIRST_FRAGMENT BIT(4)
#define IEEE80211_TX_CTL_LDPC        BIT(18)
#define IEEE80211_TX_CTL_STBC        BIT(19)
#define IEEE80211_TX_CTL_USE_MINRATE BIT(20)
#define IEEE80211_TX_CTL_HW_80211_ENCAP BIT(21)
#define IEEE80211_TX_CTL_RATE_CTRL_PROBE BIT(16)
#define IEEE80211_TX_CTL_TX_OFFCHAN  BIT(22)
#define IEEE80211_TX_STATUS_EOSP     BIT(23)
#define IEEE80211_TX_CTRL_DONT_USE_RATE_MASK BIT(2)
#define IEEE80211_TX_CTRL_HW_80211_ENCAP BIT(3)
#define IEEE80211_TX_CTRL_PORT_CTRL_PROTO BIT(0)
#define IEEE80211_TX_CTRL_PS_RESPONSE BIT(4)
#define IEEE80211_TX_CTRL_MLO_LINK   GENMASK(31, 28)
#define IEEE80211_SMPS_AUTOMATIC     0
#define IEEE80211_SMPS_OFF           1
#define IEEE80211_SMPS_STATIC        2
#define IEEE80211_SMPS_DYNAMIC       3
#define WED_WO_STA_REC               0
#define IEEE80211_CONF_CHANGE_POWER  BIT(3)
#define IEEE80211_CONF_CHANGE_MONITOR BIT(0)
#define IEEE80211_AMPDU_TX_START_IMMEDIATE 1
#define IEEE80211_VIF_BEACON_FILTER  BIT(0)
#define IEEE80211_VIF_SUPPORTS_CQM_RSSI BIT(1)
#define IEEE80211_CONF_MONITOR       BIT(0)
#define IEEE80211_CONF_PS            BIT(1)
#define IEEE80211_CONF_IDLE          BIT(2)
#define IEEE80211_CONF_OFFCHANNEL    BIT(3)
#define IEEE80211_TPT_LEDTRIG_FL_RADIO BIT(0)
#define IEEE80211_TPT_LEDTRIG_FL_WORK  BIT(1)
#define IEEE80211_TPT_LEDTRIG_FL_CONNECTED BIT(2)
#define WIPHY_FLAG_HAS_CHANNEL_SWITCH BIT(18)
#define WIPHY_FLAG_SUPPORTS_TDLS      BIT(19)
#define WIPHY_FLAG_AP_UAPSD           BIT(14)
#define WIPHY_FLAG_HAS_REMAIN_ON_CHANNEL BIT(21)
#define WIPHY_FLAG_SUPPORTS_5_10_MHZ  BIT(22)
#define WIPHY_FLAG_HAS_STATIC_WEP     BIT(23)
#define WIPHY_FLAG_IBSS_RSN           BIT(12)
#define WIPHY_FLAG_4ADDR_AP           BIT(5)
#define WIPHY_FLAG_4ADDR_STATION      BIT(6)
#define WIPHY_FLAG_SPLIT_SCAN_6GHZ    BIT(24)
#define REGULATORY_COUNTRY_IE_IGNORE  BIT(6)
#define REGULATORY_DISABLE_BEACON_HINTS BIT(5)
#define REGULATORY_WIPHY_SELF_MANAGED BIT(7)
#define FIF_ALLMULTI                  BIT(1)
#define FIF_FCSFAIL                   BIT(2)
#define FIF_PLCPFAIL                  BIT(3)
#define FIF_BCN_PRBRESP_PROMISC       BIT(4)
#define FIF_CONTROL                   BIT(5)
#define FIF_OTHER_BSS                 BIT(6)
#define FIF_PSPOLL                    BIT(7)
#define FIF_PROBE_REQ                 BIT(8)
#define IEEE80211_REG_UNSET_AP        0
#define IEEE80211_REG_LPI_AP          1
#define IEEE80211_REG_SP_AP           2
#define IEEE80211_REG_VLP_AP          3
#define RX_ENC_LEGACY                 0
#define RX_ENC_HT                     1
#define RX_ENC_VHT                    2
#define RX_ENC_HE                     3
#define RX_ENC_EHT                    4
#define IEEE80211_HW_CHANCTX_STA_CSA  IEEE80211_HW_HANDLES_QUIET_CSA
#define CFG80211_TESTMODE_CMD(cmd)
#define CFG80211_TESTMODE_DUMP(cmd)
static inline void sched_set_fifo_low(struct task_struct *p) { (void)p; }
#define IEEE80211_KEY_FLAG_GENERATE_MMIE BIT(4)
#define IEEE80211_KEY_FLAG_GENERATE_IV_MGMT BIT(5)
#define IEEE80211_KEY_FLAG_PUT_IV_SPACE BIT(6)
#define IEEE80211_KEY_FLAG_PUT_MIC_SPACE BIT(7)
#define IEEE80211_KEY_FLAG_SW_MGMT_TX BIT(8)

enum ieee80211_hw_flags {
    IEEE80211_HW_HAS_RATE_CONTROL = 0,
    IEEE80211_HW_RX_INCLUDES_FCS,
    IEEE80211_HW_HOST_BROADCAST_PS_BUFFERING,
    IEEE80211_HW_SIGNAL_UNSPEC,
    IEEE80211_HW_SIGNAL_DBM,
    IEEE80211_HW_NEED_DTIM_BEFORE_ASSOC,
    IEEE80211_HW_SPECTRUM_MGMT,
    IEEE80211_HW_AMPDU_AGGREGATION,
    IEEE80211_HW_SUPPORTS_PS,
    IEEE80211_HW_PS_NULLFUNC_STACK,
    IEEE80211_HW_SUPPORTS_DYNAMIC_PS,
    IEEE80211_HW_MFP_CAPABLE,
    IEEE80211_HW_WANT_MONITOR_VIF,
    IEEE80211_HW_NO_AUTO_VIF,
    IEEE80211_HW_SW_CRYPTO_CONTROL,
    IEEE80211_HW_SUPPORT_FAST_XMIT,
    IEEE80211_HW_REPORTS_TX_ACK_STATUS,
    IEEE80211_HW_CONNECTION_MONITOR,
    IEEE80211_HW_QUEUE_CONTROL,
    IEEE80211_HW_SUPPORTS_PER_STA_GTK,
    IEEE80211_HW_AP_LINK_PS,
    IEEE80211_HW_TX_AMPDU_SETUP_IN_HW,
    IEEE80211_HW_SUPPORTS_RC_TABLE,
    IEEE80211_HW_P2P_DEV_ADDR_FOR_INTF,
    IEEE80211_HW_TIMING_BEACON_ONLY,
    IEEE80211_HW_SINGLE_SCAN_ON_ALL_BANDS,
    IEEE80211_HW_TDLS_WIDER_BW,
    IEEE80211_HW_SUPPORTS_AMSDU_IN_AMPDU,
    IEEE80211_HW_BEACON_TX_STATUS,
    IEEE80211_HW_NEEDS_UNIQUE_STA_ADDR,
    IEEE80211_HW_SUPPORTS_REORDERING_BUFFER,
    IEEE80211_HW_USES_RSS,
    IEEE80211_HW_TX_AMSDU,
    IEEE80211_HW_TX_FRAG_LIST,
    IEEE80211_HW_REPORTS_LOW_ACK,
    IEEE80211_HW_SUPPORTS_TX_FRAG,
    IEEE80211_HW_SUPPORTS_TDLS_BUFFER_STA,
    IEEE80211_HW_DEAUTH_NEED_MGD_TX_STATUS,
    IEEE80211_HW_DOESNT_SUPPORT_QOS_NDP,
    IEEE80211_HW_BUFF_MMPDU_TXQ,
    IEEE80211_HW_SUPPORTS_VHT_EXT_NSS_BW,
    IEEE80211_HW_STA_STATE_EXISTS,
    IEEE80211_HW_STRICTLY_ORDERED_TX,
    IEEE80211_HW_SUPPORTS_CLONED_SKBS,
    IEEE80211_HW_SUPPORTS_MULTI_BSSID,
    IEEE80211_HW_SUPPORTS_ONLY_HE_MULTI_BSSID,
    IEEE80211_HW_AMPDU_KEYBORDER_SUPPORT,
    IEEE80211_HW_SUPPORTS_TX_ENCAP_OFFLOAD,
    IEEE80211_HW_SUPPORTS_RX_DECAP_OFFLOAD,
    IEEE80211_HW_SUPPORTS_CONC_MON_RX_DECAP,
    IEEE80211_HW_DETECTS_COLOR_COLLISION,
    IEEE80211_HW_MLO_MCAST_MULTI_LINK_TX,
    IEEE80211_HW_DISALLOW_PUNCTURING,
    IEEE80211_HW_HANDLES_QUIET_CSA,
    IEEE80211_HW_STRICT,
    IEEE80211_HW_SUPPORTS_DYNAMIC_SMPS,
    NUM_IEEE80211_HW_FLAGS
};
#define IEEE80211_LINK_UNSPECIFIED   0x0fu
#define IEEE80211_IFACE_ITER_RESUME_ALL BIT(1)
#define IEEE80211_IFACE_ITER_ACTIVE  BIT(2)
#define IEEE80211_CHANCTX_CHANGE_WIDTH BIT(0)
#define IEEE80211_CHANCTX_CHANGE_RX_CHAINS BIT(1)
#define IEEE80211_CHANCTX_CHANGE_RADAR BIT(2)
#define IEEE80211_CHANCTX_CHANGE_MIN_WIDTH BIT(3)
#define IEEE80211_CHANCTX_CHANGE_CHANNEL BIT(4)
#define RATE_INFO_BW_20             0
#define RATE_INFO_BW_40             1
#define RATE_INFO_BW_80             2
#define RATE_INFO_BW_160            3
#define RATE_INFO_BW_320            4
#define RATE_INFO_BW_HE_RU          6
#define RATE_INFO_BW_EHT_RU         7
#define RATE_INFO_FLAGS_MCS         BIT(0)
#define RATE_INFO_FLAGS_VHT_MCS     BIT(1)
#define RATE_INFO_FLAGS_SHORT_GI    BIT(2)
#define RATE_INFO_FLAGS_HE_MCS      BIT(4)
#define RATE_INFO_FLAGS_EHT_MCS     BIT(6)
#define SURVEY_INFO_NOISE_DBM       BIT(0)
#define SURVEY_INFO_IN_USE          BIT(1)
#define SURVEY_INFO_TIME            BIT(2)
#define SURVEY_INFO_TIME_BUSY       BIT(3)
#define SURVEY_INFO_TIME_EXT_BUSY   BIT(4)
#define SURVEY_INFO_TIME_RX         BIT(5)
#define SURVEY_INFO_TIME_TX         BIT(6)
#define SURVEY_INFO_TIME_SCAN       BIT(7)
#define SURVEY_INFO_TIME_BSS_RX     BIT(8)
#define IEEE80211_HE_PPE_THRES_MAX_LEN 25
#define WIPHY_NAME_DEFAULT          "phy0"

static const u8 bridge_tunnel_header[6] __maybe_unused = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0xf8 };
static const u8 rfc1042_header[6] __maybe_unused       = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00 };

enum ieee80211_ac_numbers {
    IEEE80211_AC_VO = 0,
    IEEE80211_AC_VI = 1,
    IEEE80211_AC_BE = 2,
    IEEE80211_AC_BK = 3,
};

struct nla_policy { u8 type; u16 len; };

/* EWMA helper used by mt76 */
#define DECLARE_EWMA(name, _precision, _weight_rcp) \
    struct ewma_##name { unsigned long internal; }; \
    static inline void ewma_##name##_init(struct ewma_##name *e) { e->internal = 0; } \
    static inline unsigned long ewma_##name##_read(struct ewma_##name *e) { return e->internal >> (_precision); } \
    static inline void ewma_##name##_add(struct ewma_##name *e, unsigned long val) { \
        e->internal = val << (_precision); \
    }

/* Cooperative kthread backed by dde_fiber.S */
struct task_struct {
    int  (*fn)(void *);
    void *data;
    void *stack_base;
    void *sp;
    bool  running;
    bool  parked;
    bool  should_stop;
    bool  woken;
};
struct task_struct *kthread_run(int (*threadfn)(void *data), void *data, const char *namefmt, ...);
int  wake_up_process(struct task_struct *p);
int  kthread_park(struct task_struct *k);
void kthread_unpark(struct task_struct *k);
int  kthread_stop(struct task_struct *k);
bool kthread_should_stop(void);
bool kthread_should_park(void);
void kthread_parkme(void);
void schedule(void);
#define TASK_RUNNING        0
#define TASK_INTERRUPTIBLE  1
static inline void set_current_state(int st) { (void)st; }
static inline void __set_current_state(int st) { (void)st; }

/* Minimal idr, page_pool, led, mtk_wed, usb, kfifo, debugfs stubs for mt76 */
struct idr { void **slots; int cap; };
void  idr_init(struct idr *idr);
void  idr_destroy(struct idr *idr);
int   idr_alloc(struct idr *idr, void *ptr, int start, int end, gfp_t gfp);
void *idr_remove(struct idr *idr, unsigned long id);
void *idr_find(const struct idr *idr, unsigned long id);
void *idr_get_next(struct idr *idr, int *nextid);
static inline bool idr_is_empty(const struct idr *idr) {
    if (!idr || !idr->slots) return true;
    for (int i = 0; i < idr->cap; i++) if (idr->slots[i]) return false;
    return true;
}
#define idr_for_each_entry(idr, entry, id) \
    for ((id) = 0; ((entry) = idr_get_next((idr), &(id))) != NULL; ++(id))

struct page_pool_params {
    unsigned int flags;
    unsigned int order;
    unsigned int pool_size;
    int nid;
    struct device *dev;
    struct napi_struct *napi;
    enum dma_data_direction dma_dir;
    unsigned int max_len;
    unsigned int offset;
};
struct page_pool {
    struct device *dev;
    enum dma_data_direction dma_dir;
    struct page_pool_params p;
};
#define PP_FLAG_DMA_MAP      BIT(0)
#define PP_FLAG_DMA_SYNC_DEV BIT(1)
static inline struct page_pool *page_pool_create(const struct page_pool_params *params) {
    struct page_pool *pp = (struct page_pool *)kzalloc(sizeof(*pp), GFP_KERNEL);
    if (!pp) return ERR_PTR(-ENOMEM);
    if (params) {
        pp->p = *params;
        pp->dev = params->dev;
        pp->dma_dir = params->dma_dir;
    } else {
        pp->dma_dir = DMA_FROM_DEVICE;
    }
    return pp;
}
static inline struct page *page_pool_alloc_pages(struct page_pool *pool, gfp_t gfp) {
    struct page *pg = alloc_pages(gfp, pool ? pool->p.order : 0);
    if (pg) pg->pp = pool;
    return pg;
}
static inline void page_pool_recycle_direct(struct page_pool *pool, struct page *page) {
    (void)pool;
    if (page) put_page(page);
}
static inline struct page *pp_page_to_nmdesc(struct page *page) { return page; }
struct page *page_pool_dev_alloc_frag(struct page_pool *pool, u32 *offset, u32 size);
void page_pool_put_full_page(struct page_pool *pool, struct page *page, bool allow_direct);
void page_pool_destroy(struct page_pool *pool);
static inline enum dma_data_direction page_pool_get_dma_dir(struct page_pool *pool) {
    return pool ? pool->dma_dir : DMA_FROM_DEVICE;
}
static inline dma_addr_t page_pool_get_dma_addr(struct page *page) {
    return page ? (dma_addr_t)(uintptr_t)page_address(page) : 0;
}
static inline bool mtk_wed_get_rx_capa(struct mtk_wed_device *dev) { (void)dev; return false; }
static inline int page_pool_ethtool_stats_get_count(void) { return 0; }
static inline u8 *page_pool_ethtool_stats_get_strings(u8 *data) { return data; }
static inline int led_classdev_register(struct device *parent, struct led_classdev *led_cdev) {
    (void)parent; (void)led_cdev; return 0;
}
static inline void led_classdev_unregister(struct led_classdev *led_cdev) { (void)led_cdev; }

struct led_classdev {
    const char *name;
    const char *default_trigger;
    int max_brightness;
    void (*brightness_set)(struct led_classdev *led_cdev, int brightness);
    int  (*blink_set)(struct led_classdev *led_cdev, unsigned long *delay_on, unsigned long *delay_off);
};
struct mtk_wed_device { int dummy; };
struct mtk_wed_ops { int dummy; };
static inline bool mtk_wed_device_active(struct mtk_wed_device *dev) { (void)dev; return false; }
static inline bool mtk_wed_device_support_pao(struct mtk_wed_device *dev) { (void)dev; return false; }
static inline int  mtk_wed_device_attach(struct mtk_wed_device *dev) { (void)dev; return -ENODEV; }
static inline void mtk_wed_device_detach(struct mtk_wed_device *dev) { (void)dev; }
static inline void mtk_wed_device_irq_set_mask(struct mtk_wed_device *dev, u32 mask) { (void)dev; (void)mask; }
static inline u32  mtk_wed_device_irq_get(struct mtk_wed_device *dev, u32 mask) { (void)dev; (void)mask; return 0; }
static inline void mtk_wed_device_stop(struct mtk_wed_device *dev) { (void)dev; }
static inline void mtk_wed_device_start(struct mtk_wed_device *dev, u32 mask) { (void)dev; (void)mask; }
static inline int  mtk_wed_device_tx_ring_setup(struct mtk_wed_device *dev, int ring, void __iomem *regs, bool reset) {
    (void)dev; (void)ring; (void)regs; (void)reset; return -ENODEV;
}
static inline int  mtk_wed_device_txfree_ring_setup(struct mtk_wed_device *dev, void __iomem *regs) {
    (void)dev; (void)regs; return -ENODEV;
}
static inline int  mtk_wed_device_rx_ring_setup(struct mtk_wed_device *dev, int ring, void __iomem *regs, bool reset) {
    (void)dev; (void)ring; (void)regs; (void)reset; return -ENODEV;
}
static inline u32  mtk_wed_device_reg_read(struct mtk_wed_device *dev, u32 reg) { (void)dev; (void)reg; return 0; }
static inline void mtk_wed_device_reg_write(struct mtk_wed_device *dev, u32 reg, u32 val) { (void)dev; (void)reg; (void)val; }
static inline int  mtk_wed_device_update_msg(struct mtk_wed_device *dev, int id, void *data, size_t len) {
    (void)dev; (void)id; (void)data; (void)len; return -ENODEV;
}
static inline void mtk_wed_device_dma_reset(struct mtk_wed_device *dev) { (void)dev; }
static inline void mtk_wed_device_ppe_drop(struct mtk_wed_device *dev, bool enable) { (void)dev; (void)enable; }
struct usb_device { int dummy; };
struct usb_interface { struct device dev; struct usb_device *udev; };
struct urb { int status; };
static inline struct usb_interface *to_usb_interface(struct device *d) { (void)d; return NULL; }
static inline struct usb_device *interface_to_usbdev(struct usb_interface *intf) { (void)intf; return NULL; }
static inline unsigned int usb_rcvbulkpipe(struct usb_device *d, unsigned int ep) { (void)d; return ep; }
static inline unsigned int usb_sndbulkpipe(struct usb_device *d, unsigned int ep) { (void)d; return ep; }
static inline int usb_bulk_msg(struct usb_device *d, unsigned int pipe, void *data, int len, int *actual, int timeout) {
    (void)d; (void)pipe; (void)data; (void)len; (void)actual; (void)timeout; return -EOPNOTSUPP;
}

struct kfifo { int dummy; };
#define DECLARE_KFIFO_PTR(fifo, type) struct { type *buf; unsigned int size; } fifo
struct debugfs_blob_wrapper { void *data; unsigned long size; };
struct dentry { int dummy; };
struct file_operations { int dummy; };
struct seq_file { int dummy; };
struct nlattr { u16 nla_len; u16 nla_type; };
struct netlink_callback { int dummy; };
struct device_node { int dummy; };
struct sdio_func { int dummy; };
/* enum tc_setup_type defined in dde_linux_compat.h */

struct rate_info {
    u8  flags;
    u8  mcs;
    u16 legacy;
    u8  nss;
    u8  bw;
    u8  he_gi;
    u8  he_dcm;
    u8  he_ru_alloc;
    u8  eht_gi;
    u8  eht_ru_alloc;
};

struct ieee80211_rate_status {
    struct rate_info rate_idx;
    u8 try_count;
};

struct cfg80211_bitrate_mask {
    struct {
        u32 legacy;
        u8  ht_mcs[IEEE80211_HT_MCS_MASK_LEN];
        u16 vht_mcs[NL80211_VHT_NSS_MAX];
        u16 he_mcs[NL80211_HE_NSS_MAX];
        u16 eht_mcs[NL80211_EHT_NSS_MAX];
        enum nl80211_txrate_gi gi;
        enum nl80211_he_gi he_gi;
        u8 he_ltf;
    } control[NUM_NL80211_BANDS];
};

struct ieee80211_sta_ht_cap {
    u16 cap;
    bool ht_supported;
    u8 ampdu_factor;
    u8 ampdu_density;
    struct ieee80211_mcs_info mcs;
};

struct ieee80211_sta_vht_cap {
    bool vht_supported;
    u32 cap;
    struct ieee80211_vht_mcs_info vht_mcs;
};

struct ieee80211_sta_he_cap {
    bool has_he;
    struct ieee80211_he_cap_elem he_cap_elem;
    struct ieee80211_he_mcs_nss_supp he_mcs_nss_supp;
    u8 ppe_thres[IEEE80211_HE_PPE_THRES_MAX_LEN];
};

struct ieee80211_sta_eht_cap {
    bool has_eht;
    struct ieee80211_eht_cap_elem_fixed eht_cap_elem;
    u8 eht_mcs_nss_supp[16];
    u8 eht_ppe_thres[32];
};

struct ieee80211_iface_limit {
    u16 max;
    u16 types;
};

struct ieee80211_iface_combination {
    const struct ieee80211_iface_limit *limits;
    u32 num_different_channels;
    u16 max_interfaces;
    u8 n_limits;
    bool beacon_int_infra_match;
    u8 radar_detect_widths;
    u8 radar_detect_regions;
    u32 beacon_int_min_gcd;
};

struct ieee80211_sband_iftype_data {
    u16 types_mask;
    struct ieee80211_sta_he_cap he_cap;
    struct ieee80211_sta_eht_cap eht_cap;
    struct ieee80211_he_6ghz_capa he_6ghz_capa;
};

struct ieee80211_tx_queue_params {
    u16 txop;
    u16 cw_min;
    u16 cw_max;
    u8 aifs;
    bool acm;
    bool uapsd;
    bool mu_edca;
    struct ieee80211_he_mu_edca_param_ac_rec mu_edca_param_rec;
};

struct mac_address {
    u8 addr[ETH_ALEN];
};

enum environment_cap {
    ENVIRON_ANY = 0,
    ENVIRON_INDOOR = 1,
    ENVIRON_OUTDOOR = 2,
};

struct ieee80211_tpt_blink {
    int throughput;
    int blink_time;
};

struct cfg80211_sar_freq_ranges {
    u32 start_freq;
    u32 end_freq;
};

struct cfg80211_sar_capa {
    enum nl80211_sar_type type;
    u32 num_freq_ranges;
    const struct cfg80211_sar_freq_ranges *freq_ranges;
};

struct ieee80211_ampdu_params {
    enum ieee80211_ampdu_mlme_action {
        IEEE80211_AMPDU_RX_START = 0,
        IEEE80211_AMPDU_RX_STOP,
        IEEE80211_AMPDU_TX_START,
        IEEE80211_AMPDU_TX_STOP_CONT,
        IEEE80211_AMPDU_TX_STOP_FLUSH,
        IEEE80211_AMPDU_TX_STOP_FLUSH_CONT,
        IEEE80211_AMPDU_TX_OPERATIONAL,
    } action;
    struct ieee80211_sta *sta;
    u16 tid;
    u16 ssn;
    u16 buf_size;
    bool amsdu;
    u16 timeout;
};

struct ieee80211_low_level_stats {
    unsigned int dot11ACKFailureCount;
    unsigned int dot11RTSFailureCount;
    unsigned int dot11FCSErrorCount;
    unsigned int dot11RTSSuccessCount;
};

struct regulatory_request {
    struct wiphy *wiphy;
    u8 alpha2[2];
    enum nl80211_reg_initiator initiator;
    enum nl80211_dfs_regions dfs_region;
    enum environment_cap country_ie_env;
    bool user_reg_hint_type;
};

struct station_info {
    u64 filled;
    u32 tx_packets;
    u32 rx_packets;
    u64 tx_bytes;
    u64 rx_bytes;
    u32 tx_retries;
    u32 tx_failed;
    s8  signal;
    s8  signal_avg;
    s8  ack_signal;
    s8  avg_ack_signal;
    struct rate_info txrate;
    struct rate_info rxrate;
};

struct ieee80211_key_seq {
    union {
        struct { u32 iv32; u16 iv16; } tkip;
        struct { u8 pn[6]; } ccmp;
        struct { u8 pn[6]; } aes_cmac;
        struct { u8 pn[6]; } aes_gmac;
        struct { u8 pn[6]; } gcmp;
    };
};

struct cfg80211_gtk_rekey_data { const u8 *kek; const u8 *kck; const u8 *replay_ctr; };
struct cfg80211_wowlan { int dummy; };
struct ieee80211_prep_tx_info { u16 duration; u16 subtype; bool success; int link_id; };
struct ieee80211_mutable_offsets {
    u16 tim_offset;
    u16 tim_length;
    u16 cntdwn_counter_offs[2];
};

struct ieee80211_rate {
    u32 flags;
    u16 bitrate;
    u16 hw_value;
    u16 hw_value_short;
};

struct ieee80211_txq {
    struct ieee80211_vif *vif;
    struct ieee80211_sta *sta;
    u8 tid;
    u8 ac;
    u8 drv_priv[128] __aligned(8);
};

struct survey_info {
    struct ieee80211_channel *channel;
    u64 time;
    u64 time_busy;
    u64 time_ext_busy;
    u64 time_rx;
    u64 time_bss_rx;
    u64 time_tx;
    u64 time_scan;
    u32 filled;
    s8 noise;
};

struct cfg80211_sar_sub_specs {
    u32 freq_range_index;
    s32 power;
};

struct cfg80211_sar_specs {
    enum nl80211_sar_type type;
    u32 num_sub_specs;
    struct cfg80211_sar_sub_specs sub_specs[];
};

struct cfg80211_ssid {
    u8 ssid[IEEE80211_MAX_SSID_LEN];
    u8 ssid_len;
};

struct cfg80211_match_set {
    struct cfg80211_ssid ssid;
    u8 bssid[ETH_ALEN];
    s32 rssi_thold;
};

struct cfg80211_sched_scan_plan {
    u32 interval;
    u32 iterations;
};

struct cfg80211_sched_scan_request {
    struct cfg80211_ssid *ssids;
    int n_ssids;
    u32 n_channels;
    u32 flags;
    const u8 *ie;
    size_t ie_len;
    u32 delay;
    struct cfg80211_match_set *match_sets;
    int n_match_sets;
    struct cfg80211_sched_scan_plan *scan_plans;
    int n_scan_plans;
    u8 mac_addr[ETH_ALEN];
    u8 mac_addr_mask[ETH_ALEN];
    struct ieee80211_channel *channels[64];
};

struct ieee80211_scan_ies {
    const u8 *ies[NUM_NL80211_BANDS];
    size_t len[NUM_NL80211_BANDS];
    const u8 *common_ies;
    size_t common_ie_len;
};

struct cfg80211_scan_6ghz_params {
    u32 short_ssid;
    u32 channel_idx;
    u8  bssid[ETH_ALEN];
    bool short_ssid_valid;
    bool unsolicited_probe;
    bool psc_no_listen;
    bool psd_20;
};

struct cfg80211_scan_request {
    struct cfg80211_ssid *ssids;
    int n_ssids;
    u32 n_channels;
    u32 flags;
    u32 rates[NUM_NL80211_BANDS];
    struct wireless_dev *wdev;
    struct wiphy *wiphy;
    const u8 *ie;
    size_t ie_len;
    u16 duration;
    bool duration_mandatory;
    bool no_cck;
    u32 n_6ghz_params;
    struct cfg80211_scan_6ghz_params *scan_6ghz_params;
    u8 bssid[ETH_ALEN];
    u8 mac_addr[ETH_ALEN];
    u8 mac_addr_mask[ETH_ALEN];
    struct ieee80211_channel *channels[64];
};

struct cfg80211_scan_info {
    u64 scan_start_tsf;
    u8 tsf_bssid[ETH_ALEN];
    bool aborted;
};

struct ieee80211_scan_request {
    struct cfg80211_scan_request req;
};

struct ieee80211_vif_chanctx_switch {
    struct ieee80211_vif *vif;
    struct ieee80211_bss_conf *link_conf;
    struct ieee80211_chanctx_conf *old_ctx;
    struct ieee80211_chanctx_conf *new_ctx;
};

enum ieee80211_frame_release_type {
    IEEE80211_FRAME_RELEASE_PSPOLL = 0,
    IEEE80211_FRAME_RELEASE_UAPSD = 1,
};
enum ieee80211_sta_state {
    IEEE80211_STA_NOTEXIST = 0,
    IEEE80211_STA_NONE = 1,
    IEEE80211_STA_AUTH = 2,
    IEEE80211_STA_ASSOC = 3,
    IEEE80211_STA_AUTHORIZED = 4,
};
enum ieee80211_chanctx_switch_mode {
    CHANCTX_SWMODE_REASSIGN_VIF = 0,
    CHANCTX_SWMODE_SWAP_CONTEXTS = 1,
};
enum ieee80211_roc_type {
    IEEE80211_ROC_TYPE_NORMAL = 0,
    IEEE80211_ROC_TYPE_MGMT_TX = 1,
};
enum ieee80211_sta_rx_bandwidth {
    IEEE80211_STA_RX_BW_20 = 0,
    IEEE80211_STA_RX_BW_40 = 1,
    IEEE80211_STA_RX_BW_80 = 2,
    IEEE80211_STA_RX_BW_160 = 3,
    IEEE80211_STA_RX_BW_320 = 4,
};

#define IEEE80211_CONF_CHANGE_CHANNEL BIT(6)
#define BSS_CHANGED_ASSOC             BIT(0)
#define BSS_CHANGED_ERP_CTS_PROT      BIT(1)
#define BSS_CHANGED_ERP_PREAMBLE      BIT(2)
#define BSS_CHANGED_ERP_SLOT          BIT(3)
#define BSS_CHANGED_HT                BIT(4)
#define BSS_CHANGED_BASIC_RATES       BIT(5)
#define BSS_CHANGED_BEACON_INT        BIT(6)
#define BSS_CHANGED_BSSID             BIT(7)
#define BSS_CHANGED_BEACON            BIT(8)
#define BSS_CHANGED_BEACON_ENABLED    BIT(9)
#define BSS_CHANGED_CQM               BIT(10)
#define BSS_CHANGED_IBSS              BIT(11)
#define BSS_CHANGED_ARP_FILTER        BIT(12)
#define BSS_CHANGED_QOS               BIT(13)
#define BSS_CHANGED_IDLE              BIT(14)
#define BSS_CHANGED_SSID              BIT(15)
#define BSS_CHANGED_AP_PROBE_RESP     BIT(16)
#define BSS_CHANGED_PS                BIT(17)
#define BSS_CHANGED_TXPOWER           BIT(18)
#define BSS_CHANGED_P2P_PS            BIT(19)
#define BSS_CHANGED_BEACON_INFO       BIT(20)
#define BSS_CHANGED_BANDWIDTH         BIT(21)
#define BSS_CHANGED_OCB               BIT(22)
#define BSS_CHANGED_MU_GROUPS         BIT(23)
#define BSS_CHANGED_KEEP_ALIVE        BIT(24)
#define BSS_CHANGED_MCAST_RATE        BIT(25)
#define BSS_CHANGED_FTM_RESPONDER     BIT(26)
#define BSS_CHANGED_TWT               BIT(27)
#define BSS_CHANGED_HE_OBSS_PD        BIT(28)
#define BSS_CHANGED_HE_BSS_COLOR      BIT(29)
#define BSS_CHANGED_FILS_DISCOVERY    BIT(30)
#define BSS_CHANGED_UNSOL_BCAST_PROBE_RESP BIT(31)

enum set_key_cmd {
    SET_KEY = 0,
    DISABLE_KEY = 1,
};

#define IEEE80211_KEY_FLAG_PAIRWISE   BIT(1)
#define IEEE80211_KEY_FLAG_GENERATE_IV BIT(0)

struct ieee80211_channel {
    int band;
    u32 center_freq;
    u16 hw_value;
    u32 flags;
    int max_power;
    int max_reg_power;
};

struct ieee80211_supported_band {
    struct ieee80211_channel *channels;
    struct ieee80211_rate *bitrates;
    int n_channels;
    int n_bitrates;
    enum nl80211_band band;
    struct ieee80211_sta_ht_cap ht_cap;
    struct ieee80211_sta_vht_cap vht_cap;
    u16 n_iftype_data;
    const struct ieee80211_sband_iftype_data *iftype_data;
};

static inline void _ieee80211_set_sband_iftype_data(struct ieee80211_supported_band *sband,
                                                    const struct ieee80211_sband_iftype_data *iftd,
                                                    u16 n_iftd) {
    sband->iftype_data = iftd;
    sband->n_iftype_data = n_iftd;
}
#define ieee80211_set_sband_iftype_data(sband, iftd) \
    _ieee80211_set_sband_iftype_data(sband, iftd, ARRAY_SIZE(iftd))

struct ieee80211_hw;
struct wiphy {
    u8 perm_addr[ETH_ALEN];
    struct ieee80211_supported_band *bands[NUM_NL80211_BANDS];
    struct device dev;
    struct ieee80211_hw *hw;
    int n_radio;
    u32 flags;
    u32 features;
    u32 available_antennas_tx;
    u32 available_antennas_rx;
    u16 interface_modes;
    u8  max_scan_ssids;
    u16 max_scan_ie_len;
    u8  max_match_sets;
    u32 max_remain_on_channel_duration;
    u8  max_sched_scan_reqs;
    u8  max_sched_scan_ssids;
    u16 max_sched_scan_ie_len;
    u32 max_sched_scan_plan_interval;
    u32 max_sched_scan_plan_iterations;
    u32 max_sched_scan_plans;
    u32 cipher_suites_cnt;
    const u32 *cipher_suites;
    int n_cipher_suites;
    const struct ieee80211_iface_combination *iface_combinations;
    int n_iface_combinations;
    const struct cfg80211_sar_capa *sar_capa;
    u32 regulatory_flags;
    void (*reg_notifier)(struct wiphy *wiphy, struct regulatory_request *request);
    u8  addresses_cnt;
    struct mac_address *addresses;
    int n_addresses;
    u8  ext_features[16];
    char fw_version[32];
    u8  mbssid_max_interfaces;
};

static inline void wiphy_ext_feature_set(struct wiphy *wiphy, enum nl80211_ext_feature_index ftidx) {
    (void)wiphy; (void)ftidx;
}
#define wiphy_info(wiphy, fmt, ...) printk("WIPHY: " fmt, ##__VA_ARGS__)
#define wiphy_warn(wiphy, fmt, ...) printk("WIPHY WRN: " fmt, ##__VA_ARGS__)
#define wiphy_err(wiphy, fmt, ...)  printk("WIPHY ERR: " fmt, ##__VA_ARGS__)
static inline void wiphy_rfkill_start_polling(struct wiphy *wiphy) { (void)wiphy; }
static inline void wiphy_rfkill_set_hw_state(struct wiphy *wiphy, bool blocked) { (void)wiphy; (void)blocked; }
static inline void wiphy_read_of_freq_limits(struct wiphy *wiphy) { (void)wiphy; }
static inline const struct ieee80211_sta_he_cap *
ieee80211_get_he_iftype_cap(const struct ieee80211_supported_band *sband, u8 iftype) {
    if (!sband || !sband->iftype_data) return NULL;
    for (int i = 0; i < sband->n_iftype_data; i++) {
        if (sband->iftype_data[i].types_mask & BIT(iftype))
            return &sband->iftype_data[i].he_cap;
    }
    return NULL;
}
static inline const struct ieee80211_sta_eht_cap *
ieee80211_get_eht_iftype_cap(const struct ieee80211_supported_band *sband, u8 iftype) {
    if (!sband || !sband->iftype_data) return NULL;
    for (int i = 0; i < sband->n_iftype_data; i++) {
        if (sband->iftype_data[i].types_mask & BIT(iftype))
            return &sband->iftype_data[i].eht_cap;
    }
    return NULL;
}
static inline bool cfg80211_reg_can_beacon(struct wiphy *wiphy, struct cfg80211_chan_def *chandef,
                                           enum nl80211_iftype iftype) {
    (void)wiphy; (void)chandef; (void)iftype; return true;
}

static inline const char *wiphy_name(const struct wiphy *wiphy) {
    (void)wiphy;
    return WIPHY_NAME_DEFAULT;
}
static inline struct ieee80211_hw *wiphy_to_ieee80211_hw(struct wiphy *wiphy) {
    return wiphy ? wiphy->hw : NULL;
}

struct cfg80211_chan_def {
    struct ieee80211_channel *chan;
    int width;
    u32 center_freq1;
    u32 center_freq2;
};

struct ieee80211_chan_req {
    struct cfg80211_chan_def oper;
    struct cfg80211_chan_def ap;
};

struct ieee80211_channel_switch {
    u64 timestamp;
    bool block_tx;
    struct cfg80211_chan_def chandef;
    u8 count;
};

static inline bool cfg80211_chandef_identical(const struct cfg80211_chan_def *c1,
                                              const struct cfg80211_chan_def *c2) {
    return c1->chan == c2->chan && c1->width == c2->width &&
           c1->center_freq1 == c2->center_freq1 && c1->center_freq2 == c2->center_freq2;
}
static inline bool cfg80211_chandef_usable(struct wiphy *wiphy, const struct cfg80211_chan_def *chandef,
                                           u32 prohibited_flags) {
    (void)wiphy; (void)chandef; (void)prohibited_flags; return true;
}

struct ieee80211_chanctx_conf {
    struct cfg80211_chan_def def;
    struct cfg80211_chan_def min_def;
    u8 rx_chains_static;
    u8 rx_chains_dynamic;
    bool radar_enabled;
    u8 drv_priv[128] __aligned(8);
};

struct ieee80211_conf {
    struct cfg80211_chan_def chandef;
    int power_level;
    u32 flags;
    bool radar_enabled;
    int dynamic_ps_timeout;
    u16 listen_interval;
};

struct ieee80211_vif;
struct ieee80211_he_bss_color {
    u8 color;
    bool enabled;
    bool partial;
};

struct ieee80211_bss_conf {
    struct ieee80211_vif *vif;
    u8   bssid[ETH_ALEN];
    u8   addr[ETH_ALEN];
    bool assoc;
    bool qos;
    bool csa_active;
    bool he_support;
    bool eht_support;
    bool use_short_slot;
    bool enable_beacon;
    u16  aid;
    u16  beacon_int;
    u8   dtim_period;
    u8   power_type;
    u8   bssid_index;
    u8   bssid_indicator;
    u8   htc_trig_based_pkt_ext;
    u16  frame_time_rts_th;
    u32  basic_rates;
    s32  cqm_rssi_thold;
    u32  cqm_rssi_hyst;
    int  mcast_rate[NUM_NL80211_BANDS];
    struct ieee80211_he_bss_color he_bss_color;
    struct ieee80211_p2p_noa_attr p2p_noa_attr;
    struct cfg80211_bitrate_mask beacon_tx_rate;
    unsigned int link_id;
    struct cfg80211_chan_def chandef;
    struct ieee80211_chan_req chanreq;
};

#define IEEE80211_BSS_ARP_ADDR_LIST_LEN 4
struct ieee80211_vif_cfg {
    bool assoc;
    bool ibss_joined;
    u16  aid;
    u8   ap_addr[ETH_ALEN];
    u8   ssid[IEEE80211_MAX_SSID_LEN];
    size_t ssid_len;
    bool idle;
    bool ps;
    u16  eml_cap;
    u16  eml_med_sync_delay;
    __be32 arp_addr_list[IEEE80211_BSS_ARP_ADDR_LIST_LEN];
    int  arp_addr_cnt;
};

struct ieee80211_vif {
    enum nl80211_iftype type;
    bool p2p;
    u8  addr[ETH_ALEN];
    u32 driver_flags;
    u16 valid_links;
    u16 active_links;
    struct ieee80211_txq *txq;
    struct ieee80211_vif_cfg cfg;
    struct ieee80211_bss_conf bss_conf;
    struct ieee80211_bss_conf __rcu *link_conf[IEEE80211_MLD_MAX_NUM_LINKS];
    u8  drv_priv[512] __aligned(8);
};

static inline bool ieee80211_vif_is_mld(const struct ieee80211_vif *vif) {
    return vif && vif->valid_links != 0;
}
static inline u16 ieee80211_vif_usable_links(const struct ieee80211_vif *vif) {
    return vif ? vif->valid_links : 0;
}

#define link_conf_dereference_protected(vif, link_id) \
    ((link_id) == 0 ? &(vif)->bss_conf : (vif)->link_conf[link_id])

struct ieee80211_sta_aggregates {
    u16 max_amsdu_len;
    u16 max_rc_amsdu_len;
    u16 max_tid_amsdu_len[IEEE80211_NUM_TIDS];
};

struct ieee80211_link_sta {
    struct ieee80211_sta *sta;
    u8 addr[ETH_ALEN];
    u8 link_id;
    u8 rx_nss;
    enum ieee80211_sta_rx_bandwidth bandwidth;
    u32 supp_rates[NUM_NL80211_BANDS];
    struct ieee80211_sta_ht_cap ht_cap;
    struct ieee80211_sta_vht_cap vht_cap;
    struct ieee80211_sta_he_cap he_cap;
    struct ieee80211_sta_eht_cap eht_cap;
    struct ieee80211_he_6ghz_capa he_6ghz_capa;
    struct ieee80211_sta_aggregates agg;
    u8 smps_mode;
};

struct ieee80211_sta {
    u8   addr[ETH_ALEN];
    u16  aid;
    bool tdls;
    bool wme;
    bool mfp;
    u8   uapsd_queues;
    u8   max_sp;
    u16  valid_links;
    struct ieee80211_link_sta deflink;
    struct ieee80211_link_sta __rcu *link[IEEE80211_MLD_MAX_NUM_LINKS];
    struct ieee80211_txq *txq[IEEE80211_NUM_TIDS + 1];
    u8   drv_priv[512] __aligned(8);
};

#define link_sta_dereference_protected(sta, link_id) \
    ((link_id) == 0 ? &(sta)->deflink : (sta)->link[link_id])

struct ieee80211_key_conf {
    u32 cipher;
    u8  icv_len;
    u8  iv_len;
    u8  hw_key_idx;
    s8  keyidx;
    u16 flags;
    u8  keylen;
    u8  key[32];
};

struct ieee80211_tx_control {
    struct ieee80211_sta *sta;
};

struct ieee80211_tx_rate {
    s8 idx;
    u16 count:5, flags:11;
} __packed;

struct ieee80211_tx_info {
    u32 flags;
    u8  band;
    u8  hw_queue;
    u16 tx_time_est;
    union {
        struct {
            struct ieee80211_vif *vif;
            struct ieee80211_key_conf *hw_key;
            u32 flags;
            struct ieee80211_tx_rate rates[IEEE80211_TX_MAX_RATES];
        } control;
        struct {
            struct ieee80211_tx_rate rates[IEEE80211_TX_MAX_RATES];
            u8 ampdu_ack_len;
            u8 ampdu_len;
            void *status_driver_data[3];
        } status;
    };
};

struct ieee80211_tx_status {
    struct ieee80211_sta *sta;
    struct ieee80211_tx_info *info;
    struct sk_buff *skb;
    struct ieee80211_rate_status *rates;
    u8 n_rates;
    struct list_head *free_list;
};

static inline unsigned int ieee80211_hdrlen(__le16 fc) {
    u16 f = le16_to_cpu(fc);
    unsigned int hdrlen = 24;
    if ((f & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_DATA) {
        if ((f & (IEEE80211_FCTL_TODS | IEEE80211_FCTL_FROMDS)) == (IEEE80211_FCTL_TODS | IEEE80211_FCTL_FROMDS))
            hdrlen = 30;
        if (f & IEEE80211_STYPE_QOS_DATA)
            hdrlen += 2;
    } else if ((f & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_CTL) {
        hdrlen = 16;
    }
    return hdrlen;
}

static inline struct ieee80211_tx_info *IEEE80211_SKB_CB(struct sk_buff *skb) {
    return (struct ieee80211_tx_info *)skb->cb;
}

static inline unsigned int ieee80211_get_hdrlen_from_skb(const struct sk_buff *skb) {
    if (!skb || skb->len < 2) return 0;
    const struct ieee80211_hdr *hdr = (const struct ieee80211_hdr *)skb->data;
    return ieee80211_hdrlen(hdr->frame_control);
}

struct ieee80211_hw;
struct ieee80211_chanctx_conf;
static inline void cfg80211_chandef_create(struct cfg80211_chan_def *chandef,
                                           struct ieee80211_channel *chan,
                                           enum nl80211_channel_type channel_type) {
    memset(chandef, 0, sizeof(*chandef));
    chandef->chan = chan;
    chandef->center_freq1 = chan ? chan->center_freq : 0;
    chandef->width = (channel_type == NL80211_CHAN_NO_HT) ? NL80211_CHAN_WIDTH_20_NOHT : NL80211_CHAN_WIDTH_20;
}
static inline void ieee80211_scan_completed(struct ieee80211_hw *hw, struct cfg80211_scan_info *info) {
    (void)hw; (void)info;
}
static inline void ieee80211_ready_on_channel(struct ieee80211_hw *hw) { (void)hw; }
static inline void ieee80211_remain_on_channel_expired(struct ieee80211_hw *hw) { (void)hw; }
static inline struct sk_buff *ieee80211_probereq_get(struct ieee80211_hw *hw, const u8 *src_addr,
                                                     const u8 *ssid, size_t ssid_len, size_t tailroom) {
    (void)hw; (void)src_addr; (void)ssid; (void)ssid_len; (void)tailroom; return NULL;
}
static inline bool ieee80211_tx_prepare_skb(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                            struct sk_buff *skb, int band, struct ieee80211_sta **sta) {
    (void)hw; (void)vif; (void)skb; (void)band; if (sta) *sta = NULL; return true;
}

struct ieee80211_rx_status {
    u64 mactime;
    u64 boottime_ns;
    u32 device_timestamp;
    u32 ampdu_reference;
    u32 flag;
    u16 freq;
    u8  band;
    u8  rate_idx;
    u8  nss;
    u8  rx_flags;
    u8  chains;
    s8  chain_signal[IEEE80211_MAX_CHAINS];
    s8  signal;
    u8  antenna;
    u8  encoding;
    u8  bw;
    u8  enc_flags;
    u8  he_ru;
    u8  he_gi;
    u8  he_dcm;
    struct {
        u8 ru;
        u8 gi;
    } eht;
    u8  link_id;
    bool link_valid;
};

static inline struct ieee80211_rx_status *IEEE80211_SKB_RXCB(struct sk_buff *skb) {
    return (struct ieee80211_rx_status *)skb->cb;
}

#define RX_FLAG_DECRYPTED       BIT(0)
#define RX_FLAG_RADIOTAP_HE     BIT(1)
#define RX_FLAG_RADIOTAP_HE_MU  BIT(2)
#define RX_FLAG_8023            BIT(3)
#define RX_FLAG_DUP_VALIDATED   BIT(4)
#define RX_FLAG_MMIC_STRIPPED   BIT(5)
#define RX_FLAG_IV_STRIPPED     BIT(6)
#define RX_FLAG_ICV_STRIPPED    BIT(7)
#define RX_FLAG_PN_VALIDATED    BIT(8)
#define RX_FLAG_AMPDU_DETAILS   BIT(9)
#define RX_FLAG_MACTIME_START   BIT(10)
#define RX_FLAG_FAILED_FCS_CRC  BIT(11)
#define RX_FLAG_ALLOW_SAME_PN   BIT(12)
#define RX_FLAG_AMSDU_MORE      BIT(13)
#define RX_FLAG_SKIP_MONITOR    BIT(14)
#define RX_FLAG_ONLY_MONITOR    BIT(15)
#define RX_FLAG_MMIC_ERROR      BIT(16)
#define RX_FLAG_MIC_STRIPPED    BIT(17)
#define RX_FLAG_RADIOTAP_TLV_AT_END BIT(18)
#define RX_FLAG_NO_SIGNAL_VAL   BIT(19)
#define RX_ENC_FLAG_LDPC        BIT(0)
#define RX_ENC_FLAG_SHORTPRE    BIT(1)
#define RX_ENC_FLAG_SHORT_GI    BIT(2)
#define RX_ENC_FLAG_STBC_SHIFT  4
#define RX_ENC_FLAG_STBC_MASK   (3 << RX_ENC_FLAG_STBC_SHIFT)

static inline int ieee80211_channel_to_frequency(int chan, enum nl80211_band band) {
    if (chan <= 0) return 0;
    switch (band) {
    case NL80211_BAND_2GHZ:
        return (chan == 14) ? 2484 : (2407 + chan * 5);
    case NL80211_BAND_5GHZ:
        return 5000 + chan * 5;
    case NL80211_BAND_6GHZ:
        return (chan == 2) ? 5935 : (5950 + chan * 5);
    default:
        return 0;
    }
}
static inline int ieee80211_frequency_to_channel(int freq) {
    if (freq == 2484) return 14;
    if (freq < 2484) return (freq - 2407) / 5;
    if (freq >= 4910 && freq <= 4980) return (freq - 4000) / 5;
    if (freq < 5925) return (freq - 5000) / 5;
    if (freq == 5935) return 2;
    if (freq <= 7115) return (freq - 5950) / 5;
    return 0;
}
static inline void wiphy_rfkill_stop_polling(struct wiphy *wiphy) { (void)wiphy; }
static inline void ieee80211_beacon_loss(struct ieee80211_vif *vif) { (void)vif; }
static inline void ieee80211_connection_loss(struct ieee80211_vif *vif) { (void)vif; }
static inline void ieee80211_disconnect(struct ieee80211_vif *vif, bool reconnect) { (void)vif; (void)reconnect; }
static inline int ieee80211_start_tx_ba_session(struct ieee80211_sta *sta, u16 tid, u16 timeout) {
    (void)sta; (void)tid; (void)timeout; return -EOPNOTSUPP;
}
static inline void ieee80211_get_key_rx_seq(struct ieee80211_key_conf *keyconf, int tid,
                                            struct ieee80211_key_seq *seq) {
    (void)keyconf; (void)tid; if (seq) memset(seq, 0, sizeof(*seq));
}
static inline void ieee80211_stop_tx_ba_cb_irqsafe(struct ieee80211_vif *vif, const u8 *ra, u16 tid) {
    (void)vif; (void)ra; (void)tid;
}
static inline void ieee80211_sched_scan_results(struct ieee80211_hw *hw) { (void)hw; }
static inline void ieee80211_chswitch_done(struct ieee80211_vif *vif, bool success, unsigned int link_id) {
    (void)vif; (void)success; (void)link_id;
}
static inline struct sk_buff *ieee80211_beacon_get_template(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                            struct ieee80211_mutable_offsets *offs, unsigned int link_id) {
    (void)hw; (void)vif; (void)offs; (void)link_id; return NULL;
}
static inline void ieee80211_free_txskb(struct ieee80211_hw *hw, struct sk_buff *skb) {
    (void)hw; dev_kfree_skb(skb);
}
static inline struct sk_buff *ieee80211_tx_dequeue(struct ieee80211_hw *hw, struct ieee80211_txq *txq) {
    (void)hw; (void)txq; return NULL;
}
static inline void ieee80211_sta_eosp(struct ieee80211_sta *sta) { (void)sta; }
static inline bool ieee80211_beacon_cntdwn_is_complete(struct ieee80211_vif *vif, unsigned int link_id) {
    (void)vif; (void)link_id; return true;
}
static inline void ieee80211_csa_finish(struct ieee80211_vif *vif, unsigned int link_id) {
    (void)vif; (void)link_id;
}
static inline u32 ieee80211_calc_rx_airtime(struct ieee80211_hw *hw, struct ieee80211_rx_status *status, int len) {
    (void)hw; (void)status; (void)len; return 0;
}
static inline struct ieee80211_sta *ieee80211_find_sta(struct ieee80211_vif *vif, const u8 *addr) {
    (void)vif; (void)addr; return NULL;
}
static inline struct ieee80211_sta *ieee80211_find_sta_by_ifaddr(struct ieee80211_hw *hw,
                                                                 const u8 *addr, const u8 *localaddr) {
    (void)hw; (void)addr; (void)localaddr; return NULL;
}
static inline void ieee80211_sta_pspoll(struct ieee80211_sta *sta) { (void)sta; }
static inline void ieee80211_sta_uapsd_trigger(struct ieee80211_sta *sta, u8 tid) { (void)sta; (void)tid; }
static inline void ieee80211_sta_ps_transition(struct ieee80211_sta *sta, bool start) { (void)sta; (void)start; }
static inline struct ieee80211_txq *ieee80211_next_txq(struct ieee80211_hw *hw, u8 ac) {
    (void)hw; (void)ac; return NULL;
}
static inline void ieee80211_return_txq(struct ieee80211_hw *hw, struct ieee80211_txq *txq, bool force) {
    (void)hw; (void)txq; (void)force;
}
static inline void ieee80211_txq_schedule_start(struct ieee80211_hw *hw, u8 ac) { (void)hw; (void)ac; }
static inline void ieee80211_txq_schedule_end(struct ieee80211_hw *hw, u8 ac) { (void)hw; (void)ac; }
static inline void ieee80211_send_bar(struct ieee80211_vif *vif, u8 *ra, u16 tid, u16 ssn) {
    (void)vif; (void)ra; (void)tid; (void)ssn;
}
static inline int ieee80211_emulate_add_chanctx(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx) {
    (void)hw; (void)ctx; return 0;
}
static inline void ieee80211_emulate_remove_chanctx(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx) {
    (void)hw; (void)ctx;
}
static inline void ieee80211_emulate_change_chanctx(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx, u32 changed) {
    (void)hw; (void)ctx; (void)changed;
}
static inline int ieee80211_emulate_switch_vif_chanctx(struct ieee80211_hw *hw,
        struct ieee80211_vif_chanctx_switch *vifs, int n_vifs, enum ieee80211_chanctx_switch_mode mode) {
    (void)hw; (void)vifs; (void)n_vifs; (void)mode; return 0;
}
static inline void ieee80211_cqm_rssi_notify(struct ieee80211_vif *vif,
                                             enum nl80211_cqm_rssi_threshold_event rssi_event,
                                             s32 rssi_level, gfp_t gfp) {
    (void)vif; (void)rssi_event; (void)rssi_level; (void)gfp;
}
static inline const char *ieee80211_create_tpt_led_trigger(struct ieee80211_hw *hw, unsigned int flags,
                                                           const struct ieee80211_tpt_blink *blink_table,
                                                           unsigned int blink_table_len) {
    (void)hw; (void)flags; (void)blink_table; (void)blink_table_len; return NULL;
}
static inline void ieee80211_iterate_active_interfaces(
        struct ieee80211_hw *hw, u32 iter_flags,
        void (*iterator)(void *data, u8 *mac, struct ieee80211_vif *vif), void *data) {
    (void)hw; (void)iter_flags; (void)iterator; (void)data;
}
static inline void ieee80211_iterate_interfaces(
        struct ieee80211_hw *hw, u32 iter_flags,
        void (*iterator)(void *data, u8 *mac, struct ieee80211_vif *vif), void *data) {
    (void)hw; (void)iter_flags; (void)iterator; (void)data;
}
static inline void ieee80211_iterate_stations_atomic(
        struct ieee80211_hw *hw,
        void (*iterator)(void *data, struct ieee80211_sta *sta), void *data) {
    (void)hw; (void)iterator; (void)data;
}
static inline void ieee80211_sta_register_airtime(struct ieee80211_sta *sta, u8 tid, u32 tx_airtime, u32 rx_airtime) {
    (void)sta; (void)tid; (void)tx_airtime; (void)rx_airtime;
}
static inline void ieee80211_refresh_tx_agg_session_timer(struct ieee80211_sta *sta, u16 tid) {
    (void)sta; (void)tid;
}
static inline void ieee80211_get_tx_rates(struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                                          struct sk_buff *skb, struct ieee80211_tx_rate *dest, int max_rates) {
    (void)vif; (void)sta; (void)skb;
    for (int i = 0; i < max_rates; i++) { dest[i].idx = -1; dest[i].count = 0; dest[i].flags = 0; }
}
static inline void ieee80211_iterate_active_interfaces_atomic(
        struct ieee80211_hw *hw, u32 iter_flags,
        void (*iterator)(void *data, u8 *mac, struct ieee80211_vif *vif), void *data) {
    (void)hw; (void)iter_flags; (void)iterator; (void)data;
}

struct ieee80211_hw;

struct ieee80211_ops {
    void (*tx)(struct ieee80211_hw *hw, struct ieee80211_tx_control *control, struct sk_buff *skb);
    int  (*start)(struct ieee80211_hw *hw);
    void (*stop)(struct ieee80211_hw *hw, bool suspend);
    int  (*add_interface)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*remove_interface)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    int  (*config)(struct ieee80211_hw *hw, int radio_idx, u32 changed);
    int  (*conf_tx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                    unsigned int link_id, u16 ac, const struct ieee80211_tx_queue_params *params);
    void (*configure_filter)(struct ieee80211_hw *hw, unsigned int changed_flags,
                             unsigned int *total_flags, u64 multicast);
    void (*bss_info_changed)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct ieee80211_bss_conf *info, u64 changed);
    int  (*start_ap)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_bss_conf *link_conf);
    void (*stop_ap)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_bss_conf *link_conf);
    int  (*sta_add)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    int  (*sta_remove)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    int  (*sta_state)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                      enum ieee80211_sta_state old_state, enum ieee80211_sta_state new_state);
    void (*sta_pre_rcu_remove)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    void (*sta_set_decap_offload)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                  struct ieee80211_sta *sta, bool enabled);
    int  (*set_key)(struct ieee80211_hw *hw, enum set_key_cmd cmd,
                    struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                    struct ieee80211_key_conf *key);
    int  (*ampdu_action)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                         struct ieee80211_ampdu_params *params);
    int  (*set_rts_threshold)(struct ieee80211_hw *hw, int radio_idx, u32 value);
    void (*wake_tx_queue)(struct ieee80211_hw *hw, struct ieee80211_txq *txq);
    void (*release_buffered_frames)(struct ieee80211_hw *hw, struct ieee80211_sta *sta, u16 tids,
                                    int num_frames, enum ieee80211_frame_release_type reason, bool more_data);
    void (*channel_switch_beacon)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                  struct cfg80211_chan_def *chandef);
    int  (*get_txpower)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, unsigned int link_id, int *dbm);
    int  (*get_stats)(struct ieee80211_hw *hw, struct ieee80211_low_level_stats *stats);
    int  (*get_et_sset_count)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, int sset);
    void (*get_et_strings)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, u32 sset, u8 *data);
    void (*get_et_stats)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ethtool_stats *stats, u64 *data);
    u64  (*get_tsf)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*set_tsf)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, u64 tsf);
    int  (*get_survey)(struct ieee80211_hw *hw, int idx, struct survey_info *survey);
    int  (*get_antenna)(struct ieee80211_hw *hw, int radio_idx, u32 *tx_ant, u32 *rx_ant);
    int  (*set_antenna)(struct ieee80211_hw *hw, int radio_idx, u32 tx_ant, u32 rx_ant);
    void (*set_coverage_class)(struct ieee80211_hw *hw, int radio_idx, s16 coverage_class);
    int  (*hw_scan)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_scan_request *req);
    void (*cancel_hw_scan)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*sta_statistics)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                           struct ieee80211_sta *sta, struct station_info *sinfo);
    int  (*sched_scan_start)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct cfg80211_sched_scan_request *req, struct ieee80211_scan_ies *ies);
    int  (*sched_scan_stop)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*flush)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, u32 queues, bool drop);
    int  (*set_sar_specs)(struct ieee80211_hw *hw, const struct cfg80211_sar_specs *sar);
    void (*rfkill_poll)(struct ieee80211_hw *hw);
    int  (*remain_on_channel)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                              struct ieee80211_channel *chan, int duration, enum ieee80211_roc_type type);
    int  (*cancel_remain_on_channel)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    int  (*add_chanctx)(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx);
    void (*remove_chanctx)(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx);
    void (*change_chanctx)(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx, u32 changed);
    int  (*assign_vif_chanctx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                               struct ieee80211_bss_conf *link_conf, struct ieee80211_chanctx_conf *ctx);
    void (*unassign_vif_chanctx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                 struct ieee80211_bss_conf *link_conf, struct ieee80211_chanctx_conf *ctx);
    void (*mgd_prepare_tx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                           struct ieee80211_prep_tx_info *info);
    void (*mgd_complete_tx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                            struct ieee80211_prep_tx_info *info);
    int  (*switch_vif_chanctx)(struct ieee80211_hw *hw, struct ieee80211_vif_chanctx_switch *vifs,
                               int n_vifs, enum ieee80211_chanctx_switch_mode mode);
    int  (*pre_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                               struct ieee80211_channel_switch *ch_switch);
    void (*channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                           struct ieee80211_channel_switch *ch_switch);
    void (*abort_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                 struct ieee80211_bss_conf *link_conf);
    void (*channel_switch_rx_beacon)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                     struct ieee80211_channel_switch *ch_switch);
};

struct ieee80211_hw {
    struct ieee80211_conf conf;
    struct wiphy *wiphy;
    const struct ieee80211_ops *ops;
    void *priv;
    DECLARE_BITMAP(flags, NUM_IEEE80211_HW_FLAGS);
    netdev_features_t netdev_features;
    u16 extra_tx_headroom;
    u16 vif_data_size;
    u16 sta_data_size;
    u16 txq_data_size;
    u16 chanctx_data_size;
    u16 queues;
    u16 max_rates;
    u16 max_report_rates;
    u16 max_rate_tries;
    u16 max_tx_aggregation_subframes;
    u16 max_rx_aggregation_subframes;
    u16 max_tx_fragments;
    u8  offchannel_tx_hw_queue;
    u8  uapsd_queues;
    u8  uapsd_max_sp_len;
    struct {
        u8 units_pos;
        u16 accuracy;
    } radiotap_timestamp;
    bool registered;
};

static inline void _ieee80211_hw_set(struct ieee80211_hw *hw, enum ieee80211_hw_flags flg) {
    set_bit((long)flg, hw->flags);
}
static inline bool _ieee80211_hw_check(struct ieee80211_hw *hw, enum ieee80211_hw_flags flg) {
    return test_bit((long)flg, hw->flags) != 0;
}
#define ieee80211_hw_set(hw, flg)   _ieee80211_hw_set((hw), IEEE80211_HW_##flg)
#define ieee80211_hw_check(hw, flg) _ieee80211_hw_check((hw), IEEE80211_HW_##flg)

#define SET_IEEE80211_DEV(hw, devp) do { (hw)->wiphy->dev.parent = (devp); (hw)->wiphy->hw = (hw); } while (0)
#define SET_IEEE80211_PERM_ADDR(hw, addr) memcpy((hw)->wiphy->perm_addr, (addr), ETH_ALEN)

/* mac80211 driver API */
struct ieee80211_hw *ieee80211_alloc_hw(size_t priv_data_len, const struct ieee80211_ops *ops);
int  ieee80211_register_hw(struct ieee80211_hw *hw);
void ieee80211_unregister_hw(struct ieee80211_hw *hw);
void ieee80211_free_hw(struct ieee80211_hw *hw);
void ieee80211_rx_napi(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                       struct sk_buff *skb, struct napi_struct *napi);
static inline void ieee80211_rx_list(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                                     struct sk_buff *skb, struct list_head *list) {
    (void)list;
    ieee80211_rx_napi(hw, sta, skb, NULL);
}
static inline void ieee80211_rx_irqsafe(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_rx_napi(hw, NULL, skb, NULL);
}
static inline void ieee80211_tx_status(struct ieee80211_hw *hw, struct sk_buff *skb) {
    (void)hw; dev_kfree_skb(skb);
}
static inline void ieee80211_tx_status_ext(struct ieee80211_hw *hw, struct ieee80211_tx_status *status) {
    (void)hw;
    if (status && status->skb) dev_kfree_skb(status->skb);
}
static inline void ieee80211_tx_status_irqsafe(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_tx_status(hw, skb);
}
static inline void ieee80211_queue_work(struct ieee80211_hw *hw, struct work_struct *work) {
    (void)hw; schedule_work(work);
}
static inline void ieee80211_queue_delayed_work(struct ieee80211_hw *hw, struct delayed_work *dwork, unsigned long delay) {
    (void)hw; schedule_delayed_work(dwork, delay);
}
static inline void ieee80211_wake_queues(struct ieee80211_hw *hw) { (void)hw; }
static inline void ieee80211_stop_queues(struct ieee80211_hw *hw) { (void)hw; }

/* Internal hooks between dde_core.c and dde_mac80211.c */
bool    dde_mac80211_has_hw(void);
int32_t dde_mac80211_open(void);
void    dde_mac80211_close(void);
int32_t dde_mac80211_get_mac(uint8_t out_mac[6]);
int32_t dde_mac80211_link_up(void);
int32_t dde_mac80211_tx_eth(const uint8_t *eth_frame, size_t len);
int32_t dde_mac80211_scan(struct dde_wifi_bss *out_bss, size_t max_bss);
int32_t dde_mac80211_connect(const uint8_t *ssid, size_t ssid_len,
                             const uint8_t *pass, size_t pass_len);
int32_t dde_mac80211_disconnect(void);
int32_t dde_mac80211_status(struct dde_wifi_status *out_status);

/* Hook from dde_core.c to deliver decrypted Ethernet frame up to UEFI host */
void dde_host_deliver_rx(const uint8_t *frame, size_t len);
void dde_core_poll_once(void);

#endif /* UEFI_DRIVERS_MAC80211_H */

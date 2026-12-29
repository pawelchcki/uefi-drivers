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
#define IEEE80211_RATE_MANDATORY_A    BIT(1)
#define IEEE80211_RATE_MANDATORY_B    BIT(2)
#define IEEE80211_RATE_MANDATORY_G    BIT(3)
#define IEEE80211_RATE_ERP_G          BIT(4)
#define IEEE80211_RATE_SUPPORTS_5MHZ  BIT(5)
#define IEEE80211_RATE_SUPPORTS_10MHZ BIT(6)
#define IEEE80211_CHAN_DISABLED     BIT(0)
#define IEEE80211_CHAN_NO_IR        BIT(1)
#define IEEE80211_CHAN_RADAR        BIT(3)
#define IEEE80211_CHAN_NO_HT40PLUS  BIT(4)
#define IEEE80211_CHAN_NO_HT40MINUS BIT(5)
#define IEEE80211_CHAN_NO_OFDM      BIT(6)
#define IEEE80211_CHAN_NO_80MHZ     BIT(7)
#define IEEE80211_CHAN_NO_160MHZ    BIT(8)
#define IEEE80211_CHAN_INDOOR_ONLY  BIT(9)
#define IEEE80211_CHAN_IR_CONCURRENT BIT(10)
#define IEEE80211_CHAN_NO_20MHZ     BIT(11)
#define IEEE80211_CHAN_NO_10MHZ     BIT(12)
#define IEEE80211_CHAN_NO_320MHZ    BIT(18)
#define IEEE80211_CHAN_CAN_MONITOR  BIT(19)
#define IEEE80211_CHAN_ALLOW_6GHZ_VLP_AP BIT(20)
#define IEEE80211_CHAN_NO_6GHZ_VLP_CLIENT BIT(21)
#define IEEE80211_CHAN_NO_6GHZ_AFC_CLIENT BIT(22)
#define IEEE80211_CHAN_NO_HT40      (IEEE80211_CHAN_NO_HT40PLUS | IEEE80211_CHAN_NO_HT40MINUS)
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
#define IEEE80211_TX_INTFL_DONT_ENCRYPT BIT(24)
#define IEEE80211_TX_STATUS_ACK_SIGNAL_VALID BIT(0)
#define IEEE80211_TX_INFO_DRIVER_DATA_SIZE 40
#define IEEE80211_MAX_QUEUES         16
#define IEEE80211_TX_CTL_ASSIGN_SEQ  BIT(2)
#define IEEE80211_TX_CTL_NO_PS_BUFFER BIT(3)
#define IEEE80211_TX_CTL_CLEAR_PS_FILT BIT(6)
#define IEEE80211_TX_STAT_AMPDU      BIT(13)
#define IEEE80211_TX_STAT_AMPDU_NO_BACK BIT(14)
#define IEEE80211_TX_CTL_SEND_AFTER_DTIM BIT(15)
#define IEEE80211_TX_RC_USE_RTS_CTS  BIT(0)
#define IEEE80211_TX_RC_USE_CTS_PROTECT BIT(1)
#define IEEE80211_TX_RC_USE_SHORT_PREAMBLE BIT(2)
#define IEEE80211_TX_RC_MCS          BIT(3)
#define IEEE80211_TX_RC_GREEN_FIELD  BIT(4)
#define IEEE80211_TX_RC_40_MHZ_WIDTH BIT(5)
#define IEEE80211_TX_RC_DUP_DATA     BIT(6)
#define IEEE80211_TX_RC_SHORT_GI     BIT(7)
#define IEEE80211_TX_RC_VHT_MCS      BIT(8)
#define IEEE80211_TX_RC_80_MHZ_WIDTH BIT(9)
#define IEEE80211_TX_RC_160_MHZ_WIDTH BIT(10)
#define IEEE80211_OFFLOAD_ENCAP_ENABLED BIT(0)
#define IEEE80211_OFFLOAD_ENCAP_4ADDR   BIT(1)
#define IEEE80211_OFFLOAD_DECAP_ENABLED BIT(2)
#define WIPHY_FLAG_SUPPORTS_MLO      BIT(25)
#define IEEE80211_TX_CTRL_DONT_USE_RATE_MASK BIT(2)
#define IEEE80211_TX_CTRL_HW_80211_ENCAP BIT(3)
#define IEEE80211_TX_CTRL_PORT_CTRL_PROTO BIT(0)
#define IEEE80211_TX_CTRL_PS_RESPONSE BIT(4)
#define IEEE80211_TX_CTRL_RATE_INJECT BIT(5)
#define IEEE80211_TX_CTRL_MLO_LINK   GENMASK(31, 28)
enum ieee80211_smps_mode {
    IEEE80211_SMPS_AUTOMATIC = 0,
    IEEE80211_SMPS_OFF = 1,
    IEEE80211_SMPS_STATIC = 2,
    IEEE80211_SMPS_DYNAMIC = 3,
    IEEE80211_SMPS_NUM_MODES,
};
enum ieee80211_reconfig_type {
    IEEE80211_RECONFIG_TYPE_RESTART = 0,
    IEEE80211_RECONFIG_TYPE_SUSPEND = 1,
};
#define IEEE80211_RC_BW_CHANGED         BIT(0)
#define IEEE80211_RC_SMPS_CHANGED       BIT(1)
#define IEEE80211_RC_SUPP_RATES_CHANGED BIT(2)
#define IEEE80211_RC_NSS_CHANGED        BIT(3)
#define WED_WO_STA_REC               0
#define IEEE80211_CONF_CHANGE_MONITOR BIT(0)
#define IEEE80211_CONF_CHANGE_PS      BIT(1)
#define IEEE80211_CONF_CHANGE_IDLE    BIT(2)
#define IEEE80211_CONF_CHANGE_POWER   BIT(3)
#define IEEE80211_CONF_CHANGE_RETRY_LIMITS BIT(4)
#define IEEE80211_CONF_CHANGE_SMPS    BIT(5)
#define IEEE80211_AMPDU_TX_START_IMMEDIATE 1
#define IEEE80211_AMPDU_TX_START_DELAY_ADDBA 2
#define IEEE80211_VIF_BEACON_FILTER  BIT(0)
#define IEEE80211_VIF_SUPPORTS_CQM_RSSI BIT(1)
#define IEEE80211_VIF_GET_NOA_UPDATE BIT(2)
#define IEEE80211_VIF_SUPPORTS_UAPSD BIT(3)
#define IEEE80211_VIF_EML_ACTIVE     BIT(4)
#define IEEE80211_VIF_REMOVE_AP_AFTER_DISASSOC BIT(5)
#define IEEE80211_VIF_IGNORE_OFDMA_WIDER_BW BIT(6)
#define IEEE80211_INVAL_HW_QUEUE     0xff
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
#define WIPHY_FLAG_AP_PROBE_RESP_OFFLOAD BIT(15)
#define WIPHY_FLAG_HAS_REMAIN_ON_CHANNEL BIT(21)
#define WIPHY_FLAG_SUPPORTS_5_10_MHZ  BIT(22)
#define WIPHY_FLAG_HAS_STATIC_WEP     BIT(23)
#define WIPHY_FLAG_IBSS_RSN           BIT(12)
#define WIPHY_FLAG_4ADDR_AP           BIT(5)
#define WIPHY_FLAG_4ADDR_STATION      BIT(6)
#define WIPHY_FLAG_PS_ON_BY_DEFAULT   BIT(11)
#define WIPHY_FLAG_TDLS_EXTERNAL_SETUP BIT(20)
#define WIPHY_FLAG_SPLIT_SCAN_6GHZ    BIT(24)
#define WIPHY_FLAG_SUPPORTS_EXT_KEK_KCK BIT(26)
#define WIPHY_FLAG_DISABLE_WEXT       BIT(27)
#define REGULATORY_CUSTOM_REG         BIT(0)
#define REGULATORY_STRICT_REG         BIT(1)
#define REGULATORY_DISABLE_BEACON_HINTS BIT(5)
#define REGULATORY_COUNTRY_IE_FOLLOW_POWER BIT(3)
#define REGULATORY_COUNTRY_IE_IGNORE  BIT(6)
#define REGULATORY_WIPHY_SELF_MANAGED BIT(7)
#define REGULATORY_IGNORE_STALE_KICKOFF BIT(8)
#define REGULATORY_ENABLE_RELAX_NO_IR BIT(9)
#define FIF_ALLMULTI                  BIT(1)
#define FIF_FCSFAIL                   BIT(2)
#define FIF_PLCPFAIL                  BIT(3)
#define FIF_BCN_PRBRESP_PROMISC       BIT(4)
#define FIF_CONTROL                   BIT(5)
#define FIF_OTHER_BSS                 BIT(6)
#define FIF_PSPOLL                    BIT(7)
#define FIF_PROBE_REQ                 BIT(8)
#define FIF_MCAST_ACTION              BIT(9)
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
#define IEEE80211_KEY_FLAG_RX_MGMT   BIT(9)
#define IEEE80211_KEY_FLAG_GENERATE_MMIC BIT(10)
#define IEEE80211_KEY_FLAG_SPP_AMSDU     BIT(12)
#define IEEE80211_MAX_PN_LEN             16
#define IEEE80211_KEY_FLAG_PUT_MIC_SPACE_EXTRA BIT(11)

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
    IEEE80211_HW_TX_STATUS_NO_AMPDU_LEN,
    IEEE80211_HW_SUPPORTS_HT_CCK_RATES,
    IEEE80211_HW_CHANCTX_STA_CSA_EXTRA,
    IEEE80211_HW_SUPPORTS_TX_BW_320,
    IEEE80211_HW_STA_MMPDU_TXQ,
    NUM_IEEE80211_HW_FLAGS
};
#define IEEE80211_LINK_UNSPECIFIED   0x0fu
#define IEEE80211_IFACE_ITER_NORMAL  0
#define IEEE80211_IFACE_ITER_RESUME_ALL BIT(1)
#define IEEE80211_IFACE_ITER_ACTIVE  BIT(2)
#define IEEE80211_IFACE_ITER_ATOMIC  BIT(3)
#define IEEE80211_IFACE_SKIP_SDATA_NOT_IN_DRIVER BIT(4)
#define IEEE80211_CHANCTX_CHANGE_WIDTH BIT(0)
#define IEEE80211_CHANCTX_CHANGE_RX_CHAINS BIT(1)
#define IEEE80211_CHANCTX_CHANGE_RADAR BIT(2)
#define IEEE80211_CHANCTX_CHANGE_MIN_WIDTH BIT(3)
#define IEEE80211_CHANCTX_CHANGE_MIN_DEF   IEEE80211_CHANCTX_CHANGE_MIN_WIDTH
#define IEEE80211_CHANCTX_CHANGE_CHANNEL BIT(4)
#define IEEE80211_CHANCTX_CHANGE_PUNCTURING BIT(5)
enum rate_info_bw {
    RATE_INFO_BW_20 = 0,
    RATE_INFO_BW_40 = 1,
    RATE_INFO_BW_80 = 2,
    RATE_INFO_BW_160 = 3,
    RATE_INFO_BW_320 = 4,
    RATE_INFO_BW_5 = 5,
    RATE_INFO_BW_10 = 6,
    RATE_INFO_BW_HE_RU = 7,
    RATE_INFO_BW_EHT_RU = 8,
};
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
static inline int idr_for_each(const struct idr *idr, int (*fn)(int id, void *p, void *data), void *data) {
    if (!idr || !idr->slots || !fn) return 0;
    for (int i = 0; i < idr->cap; i++) {
        if (idr->slots[i]) {
            void *p = idr->slots[i] == (void *)1 ? NULL : idr->slots[i];
            int rc = fn(i, p, data);
            if (rc) return rc;
        }
    }
    return 0;
}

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

/* led_classdev is defined in dde_linux_compat.h */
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
static inline void mtk_wed_device_ppe_check(struct mtk_wed_device *dev, struct sk_buff *skb, u32 reason, u32 hash) {
    (void)dev; (void)skb; (void)reason; (void)hash;
}
#define USB_SPEED_SUPER 5
struct usb_device_id { u16 match_flags; u16 idVendor; u16 idProduct; };
struct usb_device { int speed; };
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
#define DECLARE_KFIFO_PTR(fifo, type) \
    struct { type *buf; unsigned int in, out, mask; } fifo
#define kfifo_alloc(fifo, size, gfp) ({ \
    unsigned int __sz = (unsigned int)roundup_pow_of_two((size) < 2 ? 2 : (size)); \
    (fifo)->buf = kcalloc(__sz, sizeof(*(fifo)->buf), (gfp)); \
    (fifo)->in = (fifo)->out = 0; \
    (fifo)->mask = (fifo)->buf ? (__sz - 1) : 0; \
    (fifo)->buf ? 0 : -ENOMEM; \
})
#define kfifo_init(fifo, buffer, size) ({ \
    unsigned int __cnt = (unsigned int)((size) / sizeof(*(fifo)->buf)); \
    (fifo)->buf = (typeof((fifo)->buf))(buffer); \
    (fifo)->in = (fifo)->out = 0; \
    (fifo)->mask = __cnt ? (__cnt - 1) : 0; \
    0; \
})
#define kfifo_free(fifo) do { kfree((fifo)->buf); (fifo)->buf = NULL; (fifo)->in = (fifo)->out = (fifo)->mask = 0; } while (0)
#define kfifo_len(fifo) ((fifo)->in - (fifo)->out)
#define kfifo_is_empty(fifo) ((fifo)->in == (fifo)->out)
#define kfifo_is_full(fifo) (kfifo_len(fifo) > (fifo)->mask)
#define kfifo_put(fifo, val) ({ \
    int __ok = (!kfifo_is_full(fifo) && (fifo)->buf != NULL); \
    if (__ok) { (fifo)->buf[(fifo)->in & (fifo)->mask] = (val); (fifo)->in++; } \
    __ok; \
})
#define kfifo_get(fifo, val) ({ \
    int __ok = (!kfifo_is_empty(fifo) && (fifo)->buf != NULL); \
    if (__ok) { *(val) = (fifo)->buf[(fifo)->out & (fifo)->mask]; (fifo)->out++; } \
    __ok; \
})
#define kfifo_reset(fifo) do { (fifo)->in = (fifo)->out = 0; } while (0)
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

struct ieee80211_eht_mcs_nss_supp {
    union {
        struct ieee80211_eht_mcs_nss_supp_20mhz_only only_20mhz;
        struct {
            struct ieee80211_eht_mcs_nss_supp_bw _80;
            struct ieee80211_eht_mcs_nss_supp_bw _160;
            struct ieee80211_eht_mcs_nss_supp_bw _320;
        } bw;
    };
};

struct ieee80211_sta_eht_cap {
    bool has_eht;
    struct ieee80211_eht_cap_elem_fixed eht_cap_elem;
    struct ieee80211_eht_mcs_nss_supp eht_mcs_nss_supp;
    u8 eht_ppe_thres[32];
};

struct wiphy_iftype_ext_capab {
    enum nl80211_iftype iftype;
    const u8 *extended_capabilities;
    const u8 *extended_capabilities_mask;
    u8 extended_capabilities_len;
    u16 eml_capabilities;
    u16 mld_capa_and_ops;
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
    struct {
        const u8 *data;
        unsigned int len;
    } vendor_elems;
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

#define MHZ_TO_KHZ(freq) ((freq) * 1000)
#define KHZ_TO_MHZ(freq) ((freq) / 1000)
#define DBI_TO_MBI(gain) ((gain) * 100)
#define MBI_TO_DBI(gain) ((gain) / 100)
#define DBM_TO_MBM(gain) ((gain) * 100)
#define MBM_TO_DBM(gain) ((gain) / 100)

struct ieee80211_freq_range {
    u32 start_freq_khz;
    u32 end_freq_khz;
    u32 max_bandwidth_khz;
};

struct ieee80211_power_rule {
    u32 max_antenna_gain;
    u32 max_eirp;
};

struct ieee80211_wmm_ac {
    u16 cw_min;
    u16 cw_max;
    u16 cot;
    u8 aifsn;
};

struct ieee80211_wmm_rule {
    struct ieee80211_wmm_ac client[IEEE80211_NUM_ACS];
    struct ieee80211_wmm_ac ap[IEEE80211_NUM_ACS];
};

struct ieee80211_reg_rule {
    struct ieee80211_freq_range freq_range;
    struct ieee80211_power_rule power_rule;
    struct ieee80211_wmm_rule wmm_rule;
    u32 flags;
    u32 dfs_cac_ms;
    bool has_wmm;
};

struct ieee80211_regdomain {
    struct rcu_head rcu_head;
    u32 n_reg_rules;
    char alpha2[3];
    enum nl80211_dfs_regions dfs_region;
    struct ieee80211_reg_rule reg_rules[];
};

#define REG_RULE_EXT(start, end, bw, gain, eirp, dfs_cac, reg_flags) { \
    .freq_range.start_freq_khz = MHZ_TO_KHZ(start), \
    .freq_range.end_freq_khz = MHZ_TO_KHZ(end), \
    .freq_range.max_bandwidth_khz = MHZ_TO_KHZ(bw), \
    .power_rule.max_antenna_gain = DBI_TO_MBI(gain), \
    .power_rule.max_eirp = DBM_TO_MBM(eirp), \
    .flags = reg_flags, \
    .dfs_cac_ms = dfs_cac, \
}
#define REG_RULE(start, end, bw, gain, eirp, reg_flags) \
    REG_RULE_EXT(start, end, bw, gain, eirp, 0, reg_flags)

static inline const struct ieee80211_reg_rule *freq_reg_info(struct wiphy *wiphy, u32 center_freq) {
    (void)wiphy; (void)center_freq;
    return ERR_PTR(-EINVAL);
}
static inline const char *reg_initiator_name(enum nl80211_reg_initiator initiator) {
    (void)initiator; return "core";
}
static inline void wiphy_apply_custom_regulatory(struct wiphy *wiphy, const struct ieee80211_regdomain *regd) {
    (void)wiphy; (void)regd;
}
static inline int regulatory_hint(struct wiphy *wiphy, const char *alpha2) {
    (void)wiphy; (void)alpha2; return 0;
}
static inline int regulatory_set_wiphy_regd(struct wiphy *wiphy, struct ieee80211_regdomain *rd) {
    (void)wiphy; (void)rd; return 0;
}
static inline int regulatory_set_wiphy_regd_sync(struct wiphy *wiphy, struct ieee80211_regdomain *rd) {
    (void)wiphy; (void)rd; return 0;
}
static inline void cfg80211_bss_flush(struct wiphy *wiphy) { (void)wiphy; }
#define wiphy_dereference(wiphy, p) ((void)(wiphy), (p))
struct rfkill { int dummy; };
#define RFKILL_HARD_BLOCK_NOT_OWNER BIT(1)
static inline bool rfkill_soft_blocked(struct rfkill *rfkill) { (void)rfkill; return false; }
static inline void wiphy_rfkill_set_hw_state_reason(struct wiphy *wiphy, bool blocked, u32 reason) {
    (void)wiphy; (void)blocked; (void)reason;
}
static inline void cfg80211_shutdown_all_interfaces(struct wiphy *wiphy) { (void)wiphy; }
static inline void cfg80211_rx_unprot_mlme_mgmt(struct net_device *dev, const u8 *buf, size_t len) {
    (void)dev; (void)buf; (void)len;
}

struct cfg80211_ftm_responder_stats {
    u32 filled;
    u32 success_num;
    u32 partial_num;
    u32 failed_num;
    u32 asap_num;
    u32 non_asap_num;
    u64 total_duration_ms;
    u32 unknown_triggers_num;
    u32 reschedule_requests_num;
    u32 out_of_window_triggers_num;
};
struct cfg80211_pmsr_capabilities {
    unsigned int max_peers;
    u8 report_ap_tsf:1, randomize_mac_addr:1;
    struct {
        u32 preambles;
        u32 bandwidths;
        s8 max_bursts_exponent;
        u8 max_ftms_per_burst;
        u8 supported:1, asap:1, non_asap:1, request_lci:1, request_civicloc:1,
           trigger_based:1, non_trigger_based:1;
    } ftm;
};
static inline int reg_query_regdb_wmm(char *alpha2, int freq, struct ieee80211_reg_rule *rule) {
    (void)alpha2; (void)freq; (void)rule; return -ENODATA;
}

/* wiphy_work / wiphy_delayed_work (used by rtw89, iwlwifi, etc.) */
struct wiphy_work;
typedef void (*wiphy_work_func_t)(struct wiphy *wiphy, struct wiphy_work *work);
struct wiphy_work {
    struct work_struct work;
    struct wiphy *wiphy;
    wiphy_work_func_t func;
};
struct wiphy_delayed_work {
    struct wiphy_work work;
    struct timer_list timer;
};
static inline void __dde_wiphy_work_tramp(struct work_struct *w) {
    struct wiphy_work *ww = container_of(w, struct wiphy_work, work);
    if (ww->func) ww->func(ww->wiphy, ww);
}
static inline void wiphy_work_init(struct wiphy_work *work, wiphy_work_func_t func) {
    INIT_WORK(&work->work, __dde_wiphy_work_tramp);
    work->wiphy = NULL;
    work->func = func;
}
static inline void wiphy_delayed_work_init(struct wiphy_delayed_work *dwork, wiphy_work_func_t func) {
    wiphy_work_init(&dwork->work, func);
    memset(&dwork->timer, 0, sizeof(dwork->timer));
}
static inline void wiphy_work_queue(struct wiphy *wiphy, struct wiphy_work *work) {
    work->wiphy = wiphy;
    schedule_work(&work->work);
}
static inline void wiphy_work_cancel(struct wiphy *wiphy, struct wiphy_work *work) {
    (void)wiphy; cancel_work_sync(&work->work);
}
static inline void wiphy_work_flush(struct wiphy *wiphy, struct wiphy_work *work) {
    (void)wiphy; flush_work(&work->work);
}
static inline void __dde_wiphy_dwork_timer(struct timer_list *t) {
    struct wiphy_delayed_work *dw = container_of(t, struct wiphy_delayed_work, timer);
    schedule_work(&dw->work.work);
}
static inline void wiphy_delayed_work_queue(struct wiphy *wiphy, struct wiphy_delayed_work *dwork, unsigned long delay) {
    dwork->work.wiphy = wiphy;
    if (delay == 0) { schedule_work(&dwork->work.work); return; }
    timer_setup(&dwork->timer, __dde_wiphy_dwork_timer, 0);
    mod_timer(&dwork->timer, dde_jiffies() + delay);
}
static inline void wiphy_delayed_work_cancel(struct wiphy *wiphy, struct wiphy_delayed_work *dwork) {
    (void)wiphy;
    del_timer_sync(&dwork->timer);
    cancel_work_sync(&dwork->work.work);
}
static inline void wiphy_delayed_work_flush(struct wiphy *wiphy, struct wiphy_delayed_work *dwork) {
    (void)wiphy;
    del_timer_sync(&dwork->timer);
    flush_work(&dwork->work.work);
}
#define lockdep_assert_wiphy(wiphy) do { (void)(wiphy); } while (0)
static inline void wiphy_lock(struct wiphy *wiphy) { (void)wiphy; }
static inline void wiphy_unlock(struct wiphy *wiphy) { (void)wiphy; }

struct station_info {
    u64 filled;
    u32 tx_packets;
    u32 rx_packets;
    u64 tx_bytes;
    u64 rx_bytes;
    u32 tx_retries;
    u32 tx_failed;
    u64 rx_duration;
    u64 rx_beacon;
    s8  rx_beacon_signal_avg;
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
        struct { u8 seq[16]; u8 seq_len; } hw;
    };
};

struct cfg80211_gtk_rekey_data { const u8 *kek; const u8 *kck; const u8 *replay_ctr; };
struct cfg80211_wowlan { int dummy; };
struct wiphy_wowlan_support {
    u32 flags;
    int n_patterns;
    int pattern_max_len;
    int pattern_min_len;
    int max_pkt_offset;
    int max_nd_match_sets;
};
struct ieee80211_prep_tx_info { u16 duration; u16 subtype; bool success; int link_id; bool was_assoc; };
struct ieee80211_mutable_offsets {
    u16 tim_offset;
    u16 tim_length;
    u16 cntdwn_counter_offs[2];
    u16 mbssid_off;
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

struct cfg80211_tid_cfg {
    u64 mask;
    u8 tids;
    enum nl80211_tid_config noack;
    enum nl80211_tid_config retry_short;
    enum nl80211_tid_config retry_long;
    enum nl80211_tid_config ampdu;
    enum nl80211_tid_config rtscts;
    enum nl80211_tid_config amsdu;
    enum nl80211_tid_config txrate_type;
    struct cfg80211_bitrate_mask txrate_mask;
};
struct cfg80211_tid_config {
    const u8 *peer;
    u32 n_tid_conf;
    struct cfg80211_tid_cfg tid_conf[];
};
struct ieee80211_noa_data {
    u32 next_tsf;
    u32 has_next_tsf;
    u8 absent;
    u8 count[4];
    u32 desc_duration[4];
    u32 desc_interval[4];
    u32 desc_start_time[4];
};
struct cfg80211_ssid {
    u8 ssid[IEEE80211_MAX_SSID_LEN];
    u8 ssid_len;
};
static inline bool cfg80211_ssid_eq(const struct cfg80211_ssid *a, const struct cfg80211_ssid *b) {
    return a->ssid_len == b->ssid_len && memcmp(a->ssid, b->ssid, a->ssid_len) == 0;
}
static inline u32 cfg80211_calculate_bitrate(struct rate_info *rate) {
    if (!rate) return 0;
    return rate->legacy ? rate->legacy : 600;
}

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
    bool scan_6ghz;
    s8   tsf_report_link_id;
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
    struct ieee80211_scan_ies ies;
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
#define BSS_CHANGED_TPE               BIT_ULL(32)

enum sta_notify_cmd {
    STA_NOTIFY_SLEEP = 0,
    STA_NOTIFY_AWAKE = 1,
};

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
    int max_antenna_gain;
    int orig_mpwr;
    u32 orig_flags;
    int beacon_found;
    enum nl80211_dfs_state dfs_state;
    unsigned int dfs_cac_ms;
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
    u32 rts_threshold;
    u32 frag_threshold;
    u32 available_antennas_tx;
    u32 available_antennas_rx;
    u16 interface_modes;
    u16 software_iftypes;
    u32 probe_resp_offload;
    u16 max_ap_assoc_sta;
    u8  max_data_retry_count;
    u32 hw_version;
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
    const struct cfg80211_pmsr_capabilities *pmsr_capa;
    u16 hw_timestamp_max_peers;
    struct mutex mtx;
    struct rfkill *rfkill;
    u32 regulatory_flags;
    void (*reg_notifier)(struct wiphy *wiphy, struct regulatory_request *request);
    u8  addresses_cnt;
    struct mac_address *addresses;
    int n_addresses;
    u8  ext_features[16];
    char fw_version[32];
    u8  mbssid_max_interfaces;
    const struct wiphy_iftype_ext_capab *iftype_ext_capab;
    unsigned int num_iftype_ext_capab;
    struct {
        u64 vif;
        u64 peer;
        u8 max_retry_short;
        u8 max_retry_long;
    } tid_config_support;
    const struct ieee80211_regdomain __rcu *regd;
};

static inline const struct wiphy_iftype_ext_capab *
cfg80211_get_iftype_ext_capa(struct wiphy *wiphy, enum nl80211_iftype type) {
    if (!wiphy || !wiphy->iftype_ext_capab) return NULL;
    for (unsigned int i = 0; i < wiphy->num_iftype_ext_capab; i++) {
        if (wiphy->iftype_ext_capab[i].iftype == type)
            return &wiphy->iftype_ext_capab[i];
    }
    return NULL;
}
static inline __le16
ieee80211_get_he_6ghz_capa(const struct ieee80211_supported_band *sband, enum nl80211_iftype iftype) {
    if (!sband || !sband->iftype_data) return 0;
    for (int i = 0; i < sband->n_iftype_data; i++) {
        if (sband->iftype_data[i].types_mask & BIT(iftype))
            return sband->iftype_data[i].he_6ghz_capa.capa;
    }
    return 0;
}

static inline void wiphy_ext_feature_set(struct wiphy *wiphy, enum nl80211_ext_feature_index ftidx) {
    if (wiphy && (unsigned int)ftidx < 128) wiphy->ext_features[ftidx / 8] |= (u8)(1u << (ftidx % 8));
}
static inline bool wiphy_ext_feature_isset(struct wiphy *wiphy, enum nl80211_ext_feature_index ftidx) {
    if (!wiphy || (unsigned int)ftidx >= 128) return false;
    return (wiphy->ext_features[ftidx / 8] & (1u << (ftidx % 8))) != 0;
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
static inline const struct ieee80211_sta_he_cap *
ieee80211_get_he_iftype_cap_vif(const struct ieee80211_supported_band *sband, struct ieee80211_vif *vif) {
    (void)vif;
    return ieee80211_get_he_iftype_cap(sband, NL80211_IFTYPE_STATION);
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
static inline const struct ieee80211_sta_eht_cap *
ieee80211_get_eht_iftype_cap_vif(const struct ieee80211_supported_band *sband, struct ieee80211_vif *vif) {
    (void)vif;
    return ieee80211_get_eht_iftype_cap(sband, NL80211_IFTYPE_STATION);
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
    u16 punctured;
};

static inline bool cfg80211_chandef_valid(const struct cfg80211_chan_def *chandef) {
    return chandef && chandef->chan != NULL;
}

struct ieee80211_chan_req {
    struct cfg80211_chan_def oper;
    struct cfg80211_chan_def ap;
};

struct ieee80211_channel_switch {
    u64 timestamp;
    u32 device_timestamp;
    bool block_tx;
    struct cfg80211_chan_def chandef;
    u8 count;
    u32 delay;
    unsigned int link_id;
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
    struct cfg80211_chan_def ap;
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
struct wireless_dev {
    struct wiphy *wiphy;
    struct net_device *netdev;
    enum nl80211_iftype iftype;
};
struct cfg80211_bss_ies {
    u64 tsf;
    struct rcu_head rcu_head;
    int len;
    bool from_beacon;
    u8 data[];
};
struct cfg80211_bss {
    struct ieee80211_channel *channel;
    const struct cfg80211_bss_ies __rcu *ies;
    u8 bssid[ETH_ALEN];
};
struct ieee80211_parsed_tpe_eirp {
    s8 power[5];
    u8 count;
    bool valid;
};
struct ieee80211_parsed_tpe_psd {
    s8 power[16];
    u8 count;
    bool valid;
};
struct ieee80211_parsed_tpe {
    struct ieee80211_parsed_tpe_eirp max_local[2];
    struct ieee80211_parsed_tpe_eirp max_reg_client[2];
    struct ieee80211_parsed_tpe_psd psd_local[2];
    struct ieee80211_parsed_tpe_psd psd_reg_client[2];
};
struct cfg80211_he_bss_color {
    u8 color;
    bool enabled;
    bool partial;
};
struct ieee80211_he_obss_pd {
    bool enable;
    u8 sr_ctrl;
    u8 non_srg_max_offset;
    u8 min_offset;
    u8 max_offset;
    u8 bss_color_bitmap[8];
    u8 partial_bssid_bitmap[8];
};
struct ieee80211_fils_discovery {
    u32 min_interval;
    u32 max_interval;
};

struct ieee80211_bss_conf {
    struct ieee80211_vif *vif;
    u8   bssid[ETH_ALEN];
    u8   addr[ETH_ALEN];
    bool assoc;
    bool qos;
    bool csa_active;
    bool color_change_active;
    bool he_support;
    bool eht_support;
    bool use_short_slot;
    bool use_short_preamble;
    bool use_cts_prot;
    u16  ht_operation_mode;
    bool enable_beacon;
    bool hidden_ssid;
    bool ftm_responder;
    bool mu_mimo_owner;
    bool uora_exists;
    u8   uora_ocw_range;
    bool ema_ap;
    u8   profile_periodicity;
    u8   sync_dtim_count;
    u64  sync_tsf;
    u32  sync_device_ts;
    bool twt_requester;
    bool twt_protected;
    bool twt_broadcast;
    struct ieee80211_rate *beacon_rate;
    void *ftmr_params;
    u16  assoc_capability;
    struct ieee80211_chanctx_conf __rcu *chanctx_conf;
    bool nontransmitted;
    bool ht_ldpc;
    bool vht_ldpc;
    bool vht_su_beamformer;
    bool vht_su_beamformee;
    bool vht_mu_beamformer;
    bool vht_mu_beamformee;
    bool he_ldpc;
    bool he_su_beamformer;
    bool he_su_beamformee;
    bool he_mu_beamformer;
    bool he_full_ul_mumimo;
    bool eht_su_beamformer;
    bool eht_su_beamformee;
    bool eht_mu_beamformer;
    struct {
        u8 membership[8];
        u8 position[16];
    } mu_group;
    u16  aid;
    u16  beacon_int;
    int  txpower;
    enum nl80211_tx_power_setting txpower_type;
    u8   transmitter_bssid[ETH_ALEN];
    struct {
        u32 params;
    } he_oper;
    struct ieee80211_parsed_tpe tpe;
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
    struct cfg80211_he_bss_color he_bss_color;
    struct ieee80211_he_obss_pd he_obss_pd;
    struct ieee80211_fils_discovery fils_discovery;
    u32  unsol_bcast_probe_resp_interval;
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
    bool ibss_creator;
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
    bool probe_req_reg;
    u8  addr[ETH_ALEN];
    u32 driver_flags;
    u32 offload_flags;
    u16 valid_links;
    u16 active_links;
    u8  hw_queue[IEEE80211_NUM_ACS];
    u8  cab_queue;
    struct ieee80211_txq *txq;
    struct ieee80211_vif_cfg cfg;
    struct ieee80211_bss_conf bss_conf;
    struct ieee80211_bss_conf __rcu *link_conf[IEEE80211_MLD_MAX_NUM_LINKS];
    u8  drv_priv[512] __aligned(8);
};

static inline enum nl80211_iftype ieee80211_vif_type_p2p(const struct ieee80211_vif *vif) {
    if (!vif) return NL80211_IFTYPE_STATION;
    if (vif->p2p) {
        if (vif->type == NL80211_IFTYPE_STATION) return NL80211_IFTYPE_P2P_CLIENT;
        if (vif->type == NL80211_IFTYPE_AP) return NL80211_IFTYPE_P2P_GO;
    }
    return vif->type;
}
static inline void ieee80211_set_active_links_async(struct ieee80211_vif *vif, u16 active_links) {
    if (vif) vif->active_links = active_links;
}

static inline bool ieee80211_vif_is_mld(const struct ieee80211_vif *vif) {
    return vif && vif->valid_links != 0;
}
static inline bool ieee80211_vif_is_mesh(const struct ieee80211_vif *vif) {
    return vif && vif->type == NL80211_IFTYPE_MESH_POINT;
}
static inline u16 ieee80211_vif_usable_links(const struct ieee80211_vif *vif) {
    return vif ? vif->valid_links : 0;
}

#define link_conf_dereference_protected(vif, link_id) \
    ((link_id) == 0 ? &(vif)->bss_conf : (vif)->link_conf[link_id])
#define link_conf_dereference_check(vif, link_id) link_conf_dereference_protected(vif, link_id)
#define for_each_vif_active_link(vif, link, link_id) \
    for ((link_id) = 0; (link_id) < IEEE80211_MLD_MAX_NUM_LINKS; (link_id)++) \
        if ((((vif)->active_links ? (vif)->active_links : 1u) & BIT(link_id)) && \
            ((link) = link_conf_dereference_protected((vif), (link_id))) != NULL)

struct ieee80211_sta_aggregates {
    u16 max_amsdu_len;
    u16 max_rc_amsdu_len;
    u16 max_tid_amsdu_len[IEEE80211_NUM_TIDS];
};

struct ieee80211_sta_txpwr {
    s16 power;
    enum nl80211_tx_power_setting type;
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
    struct ieee80211_sta_txpwr txpwr;
    enum ieee80211_smps_mode smps_mode;
};

struct ieee80211_sta_rates {
    struct rcu_head rcu_head;
    struct {
        s8 idx;
        u8 count;
        u8 count_cts;
        u8 count_rts;
        u16 flags;
    } rate[IEEE80211_TX_MAX_RATES];
};

struct ieee80211_sta {
    u8   addr[ETH_ALEN];
    u16  aid;
    bool tdls;
    bool tdls_initiator;
    bool wme;
    bool mfp;
    bool mlo;
    u8   uapsd_queues;
    u8   max_sp;
    u8   max_amsdu_subframes;
    u16  valid_links;
    struct ieee80211_sta_aggregates *cur;
    struct ieee80211_sta_rates __rcu *rates;
    struct ieee80211_link_sta deflink;
    struct ieee80211_link_sta __rcu *link[IEEE80211_MLD_MAX_NUM_LINKS];
    struct ieee80211_txq *txq[IEEE80211_NUM_TIDS + 1];
    u8   drv_priv[512] __aligned(8);
};

#define link_sta_dereference_protected(sta, link_id) \
    ((link_id) == 0 ? &(sta)->deflink : (sta)->link[link_id])
#define link_sta_dereference_check(sta, link_id) link_sta_dereference_protected(sta, link_id)
#define for_each_sta_active_link(vif, sta, link_sta, link_id) \
    for ((link_id) = 0; (link_id) < IEEE80211_MLD_MAX_NUM_LINKS; (link_id)++) \
        if ((((vif)->active_links ? (vif)->active_links : 1u) & BIT(link_id)) && \
            ((link_sta) = link_sta_dereference_protected((sta), (link_id))) != NULL)

struct ieee80211_key_conf {
    atomic64_t tx_pn;
    u32 cipher;
    u8  icv_len;
    u8  iv_len;
    u8  hw_key_idx;
    s8  keyidx;
    s8  link_id;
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

static inline void ieee80211_rate_set_vht(struct ieee80211_tx_rate *rate, u8 mcs, u8 nss) {
    rate->idx = (s8)(((nss - 1) << 4) | mcs);
}
static inline u8 ieee80211_rate_get_vht_mcs(const struct ieee80211_tx_rate *rate) {
    return (u8)(rate->idx & 0x0f);
}
static inline u8 ieee80211_rate_get_vht_nss(const struct ieee80211_tx_rate *rate) {
    return (u8)(((rate->idx >> 4) & 0x0f) + 1);
}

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
            u8 antennas;
            u8 use_rts:1;
            u8 use_cts_prot:1;
            u8 short_preamble:1;
            u8 skip_table:1;
            struct ieee80211_tx_rate rates[IEEE80211_TX_MAX_RATES];
        } control;
        struct {
            struct ieee80211_tx_rate rates[IEEE80211_TX_MAX_RATES];
            s32 ack_signal;
            u8 ampdu_ack_len;
            u8 ampdu_len;
            u8 antenna;
            u16 tx_time;
            u8 flags;
            void *status_driver_data[3];
        } status;
        struct {
            void *driver_data[5];
        };
        void *rate_driver_data[5];
    };
};

static inline void ieee80211_tx_info_clear_status(struct ieee80211_tx_info *info) {
    if (!info) return;
    for (int i = 0; i < IEEE80211_TX_MAX_RATES; i++) info->status.rates[i].count = 0;
    info->status.ampdu_ack_len = 0;
    info->status.ampdu_len = 0;
}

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
    u8  zero_length_psdu_type;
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
#define RX_FLAG_MACTIME         (RX_FLAG_MACTIME_START | RX_FLAG_MACTIME_END)
#define RX_FLAG_FAILED_FCS_CRC  BIT(11)
#define RX_FLAG_ALLOW_SAME_PN   BIT(12)
#define RX_FLAG_AMSDU_MORE      BIT(13)
#define RX_FLAG_SKIP_MONITOR    BIT(14)
#define RX_FLAG_ONLY_MONITOR    BIT(15)
#define RX_FLAG_MMIC_ERROR      BIT(16)
#define RX_FLAG_MIC_STRIPPED    BIT(17)
#define RX_FLAG_RADIOTAP_TLV_AT_END BIT(18)
#define RX_FLAG_NO_SIGNAL_VAL   BIT(19)
#define RX_FLAG_NO_PSDU         BIT(20)
#define RX_FLAG_FAILED_PLCP_CRC BIT(21)
#define RX_FLAG_MACTIME_END     BIT(22)
#define RX_FLAG_AMPDU_LAST_KNOWN BIT(23)
#define RX_FLAG_AMPDU_IS_LAST   BIT(24)
#define RX_FLAG_AMPDU_DELIM_CRC_ERROR BIT(25)
#define RX_FLAG_AMPDU_DELIM_CRC_KNOWN BIT(26)
#define RX_FLAG_MACTIME_PLCP_START BIT(27)
#define RX_FLAG_AMPDU_EOF_BIT_KNOWN BIT(28)
#define RX_FLAG_AMPDU_EOF_BIT   BIT(29)
#define RX_FLAG_RADIOTAP_LSIG   BIT(30)
#define RX_FLAG_MACTIME_IS_RTAP_TS64 BIT(31)
#define RX_ENC_FLAG_LDPC        BIT(0)
#define RX_ENC_FLAG_SHORTPRE    BIT(1)
#define RX_ENC_FLAG_SHORT_GI    BIT(2)
#define RX_ENC_FLAG_HT_GF       BIT(3)
#define RX_ENC_FLAG_BF          BIT(6)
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
static inline void ieee80211_hw_restart_disconnect(struct ieee80211_vif *vif) { (void)vif; }
static inline void ieee80211_report_low_ack(struct ieee80211_sta *sta, u32 num_packets) { (void)sta; (void)num_packets; }
static inline void ieee80211_tdls_oper_request(struct ieee80211_vif *vif, const u8 *peer,
                                               enum nl80211_tdls_operation oper, u16 reason_code, gfp_t gfp) {
    (void)vif; (void)peer; (void)oper; (void)reason_code; (void)gfp;
}
static inline void ieee80211_start_rx_ba_session_offl(struct ieee80211_vif *vif, const u8 *addr, u16 tid) {
    (void)vif; (void)addr; (void)tid;
}
static inline void ieee80211_stop_rx_ba_session_offl(struct ieee80211_vif *vif, const u8 *addr, u16 tid) {
    (void)vif; (void)addr; (void)tid;
}
static inline bool ieee80211_txq_may_transmit(struct ieee80211_hw *hw, struct ieee80211_txq *txq) {
    (void)hw; (void)txq; return true;
}
static inline void ieee80211_tx_rate_update(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                                            struct ieee80211_tx_info *info) {
    (void)hw; (void)sta; (void)info;
}
static inline void ieee80211_iter_chan_contexts_atomic(
        struct ieee80211_hw *hw,
        void (*iter)(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *chanctx_conf, void *data),
        void *iter_data) {
    (void)hw; (void)iter; (void)iter_data;
}
static inline u8 ieee80211_beacon_update_cntdwn(struct ieee80211_vif *vif, unsigned int link_id) {
    (void)vif; (void)link_id; return 0;
}
enum ieee80211_bss_type { IEEE80211_BSS_TYPE_ESS = 0, IEEE80211_BSS_TYPE_ANY = 3 };
enum ieee80211_privacy { IEEE80211_PRIVACY_ON = 0, IEEE80211_PRIVACY_OFF = 1, IEEE80211_PRIVACY_ANY = 2 };
static inline struct cfg80211_bss *cfg80211_get_bss(struct wiphy *wiphy, struct ieee80211_channel *channel,
                                                    const u8 *bssid, const u8 *ssid, size_t ssid_len,
                                                    enum ieee80211_bss_type bss_type, enum ieee80211_privacy privacy) {
    (void)wiphy; (void)channel; (void)bssid; (void)ssid; (void)ssid_len; (void)bss_type; (void)privacy; return NULL;
}
static inline void cfg80211_put_bss(struct wiphy *wiphy, struct cfg80211_bss *bss) { (void)wiphy; (void)bss; }
static inline const u8 *ieee80211_bss_get_ie(struct cfg80211_bss *bss, u8 ie) { (void)bss; (void)ie; return NULL; }
static inline const u8 *cfg80211_find_vendor_ie(unsigned int oui, int oui_type, const u8 *ies, unsigned int len) {
    (void)oui; (void)oui_type; (void)ies; (void)len; return NULL;
}
static inline int ieee80211_start_tx_ba_session(struct ieee80211_sta *sta, u16 tid, u16 timeout) {
    (void)sta; (void)tid; (void)timeout; return -EOPNOTSUPP;
}
static inline int ieee80211_stop_tx_ba_session(struct ieee80211_sta *sta, u16 tid) {
    (void)sta; (void)tid; return 0;
}
static inline int ieee80211_set_active_links(struct ieee80211_vif *vif, u16 active_links) {
    if (vif) vif->active_links = active_links;
    return 0;
}
static inline void ieee80211_get_key_rx_seq(struct ieee80211_key_conf *keyconf, int tid,
                                            struct ieee80211_key_seq *seq) {
    (void)keyconf; (void)tid; if (seq) memset(seq, 0, sizeof(*seq));
}
static inline void ieee80211_stop_tx_ba_cb_irqsafe(struct ieee80211_vif *vif, const u8 *ra, u16 tid) {
    (void)vif; (void)ra; (void)tid;
}
static inline void ieee80211_start_tx_ba_cb_irqsafe(struct ieee80211_vif *vif, const u8 *ra, u16 tid) {
    (void)vif; (void)ra; (void)tid;
}
static inline void ieee80211_sched_scan_results(struct ieee80211_hw *hw) { (void)hw; }
static inline void ieee80211_sched_scan_stopped(struct ieee80211_hw *hw) { (void)hw; }
static inline void ieee80211_sta_recalc_aggregates(struct ieee80211_sta *sta) { (void)sta; }
static inline int ieee80211_reserve_tid(struct ieee80211_sta *sta, u8 tid) { (void)sta; (void)tid; return 0; }
static inline void ieee80211_unreserve_tid(struct ieee80211_sta *sta, u8 tid) { (void)sta; (void)tid; }
static inline void ieee80211_cqm_beacon_loss_notify(struct ieee80211_vif *vif, gfp_t gfp) { (void)vif; (void)gfp; }
static inline u8 ieee80211_beacon_set_cntdwn(struct ieee80211_vif *vif, u8 counter) { (void)vif; return counter; }
static inline void ieee80211_channel_switch_disconnect(struct ieee80211_vif *vif) { (void)vif; }
static inline void ieee80211_mark_rx_ba_filtered_frames(struct ieee80211_sta *sta, u8 tid, u32 ssn, u64 bitmap, u16 received_mpdus) {
    (void)sta; (void)tid; (void)ssn; (void)bitmap; (void)received_mpdus;
}
static inline void ieee80211_key_mic_failure(struct ieee80211_key_conf *key) { (void)key; }
static inline void ieee80211_key_replay(struct ieee80211_key_conf *key) { (void)key; }
static inline u8 *ieee80211_tkip_add_iv(u8 *pos, struct ieee80211_key_conf *key, u64 pn) { (void)key; (void)pn; return pos + 8; }
static inline void ieee80211_get_tkip_p2k(struct ieee80211_key_conf *key, struct sk_buff *skb, u8 *p2k) {
    (void)key; (void)skb; memset(p2k, 0, 16);
}
static inline void ieee80211_get_tkip_rx_p1k(struct ieee80211_key_conf *key, const u8 *ta, u32 iv32, u16 *p1k) {
    (void)key; (void)ta; (void)iv32; memset(p1k, 0, 10);
}
static inline void ieee80211_send_eosp_nullfunc(struct ieee80211_sta *sta, int tid) { (void)sta; (void)tid; }
static inline void ieee80211_rx_ba_timer_expired(struct ieee80211_vif *vif, u8 *addr, unsigned int tid) {
    (void)vif; (void)addr; (void)tid;
}
static inline void ieee80211_sta_block_awake(struct ieee80211_hw *hw, struct ieee80211_sta *sta, bool block) {
    (void)hw; (void)sta; (void)block;
}
static inline size_t ieee80211_ie_split(const u8 *ies, size_t ielen, const u8 *ids, int n_ids, size_t offset) {
    (void)ies; (void)ids; (void)n_ids; return offset < ielen ? ielen : offset;
}
static inline const u8 *cfg80211_find_ie_match(u8 eid, const u8 *ies, unsigned int len,
                                               const u8 *match, unsigned int match_len, unsigned int match_offset) {
    (void)eid; (void)ies; (void)len; (void)match; (void)match_len; (void)match_offset; return NULL;
}

enum ieee80211_rssi_event_data { RSSI_EVENT_HIGH = 0, RSSI_EVENT_LOW = 1 };
enum ieee80211_event_type { RSSI_EVENT = 0, MLME_EVENT, BAR_RX_EVENT, BA_FRAME_TIMEOUT };
enum ieee80211_mlme_event_data { AUTH_EVENT = 0, ASSOC_EVENT, DEAUTH_RX_EVENT, DEAUTH_TX_EVENT };
enum ieee80211_mlme_event_status { MLME_SUCCESS = 0, MLME_DENIED, MLME_TIMEOUT };
struct ieee80211_mlme_event {
    enum ieee80211_mlme_event_data data;
    enum ieee80211_mlme_event_status status;
    u16 reason;
};
struct ieee80211_ba_event {
    struct ieee80211_sta *sta;
    u16 tid;
    u16 ssn;
};
struct ieee80211_event {
    enum ieee80211_event_type type;
    union {
        struct ieee80211_mlme_event mlme;
        struct ieee80211_ba_event ba;
    } u;
};
struct cfg80211_set_hw_timestamp {
    const u8 *macaddr;
    bool enable;
};
struct ieee80211_tdls_ch_sw_params {
    struct ieee80211_sta *sta;
    struct cfg80211_chan_def *chandef;
    u8 action_code;
    u32 status;
    u32 timestamp;
    u16 switch_time;
    u16 switch_timeout;
    struct sk_buff *tmpl_skb;
    u32 ch_sw_tm_ie;
};
#define IEEE80211_TTLM_NUM_TIDS 8
enum ieee80211_neg_ttlm_res { NEG_TTLM_RES_ACCEPT = 0, NEG_TTLM_RES_REJECT = 1 };
struct ieee80211_neg_ttlm {
    u16 downlink[IEEE80211_TTLM_NUM_TIDS];
    u16 uplink[IEEE80211_TTLM_NUM_TIDS];
};
struct ieee80211_tx_rate_control {
    struct ieee80211_hw *hw;
    struct ieee80211_supported_band *sband;
    struct ieee80211_bss_conf *bss_conf;
    struct sk_buff *skb;
    bool rts;
    bool short_preamble;
    u8 max_rate_idx;
    u32 rate_idx_mask;
    u8 *rate_idx_mcs_mask;
    struct ieee80211_tx_rate reported_rate;
};
#define RATE_CTRL_CAPA_VHT_EXT_NSS_BW BIT(0)
struct rate_control_ops {
    const char *name;
    void *(*alloc)(struct ieee80211_hw *hw);
    void (*free)(void *priv);
    void *(*alloc_sta)(void *priv, struct ieee80211_sta *sta, gfp_t gfp);
    void (*rate_init)(void *priv, struct ieee80211_supported_band *sband,
                      struct cfg80211_chan_def *chandef, struct ieee80211_sta *sta, void *priv_sta);
    void (*rate_update)(void *priv, struct ieee80211_supported_band *sband,
                        struct cfg80211_chan_def *chandef, struct ieee80211_sta *sta, void *priv_sta, u32 changed);
    void (*free_sta)(void *priv, struct ieee80211_sta *sta, void *priv_sta);
    void (*tx_status)(void *priv, struct ieee80211_supported_band *sband,
                      struct ieee80211_sta *sta, void *priv_sta, struct sk_buff *skb);
    void (*get_rate)(void *priv, struct ieee80211_sta *sta, void *priv_sta,
                     struct ieee80211_tx_rate_control *txrc);
    u32 capa;
};
static inline int ieee80211_rate_control_register(const struct rate_control_ops *ops) { (void)ops; return 0; }
static inline void ieee80211_rate_control_unregister(const struct rate_control_ops *ops) { (void)ops; }
struct cfg80211_pmsr_request;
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
static inline struct sk_buff *ieee80211_tx_dequeue_ni(struct ieee80211_hw *hw, struct ieee80211_txq *txq) {
    return ieee80211_tx_dequeue(hw, txq);
}
static inline struct sk_buff *ieee80211_beacon_get_tim(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                       u16 *tim_offset, u16 *tim_length, unsigned int link_id) {
    (void)hw; (void)vif; (void)link_id;
    if (tim_offset) *tim_offset = 0;
    if (tim_length) *tim_length = 0;
    return NULL;
}
static inline struct sk_buff *ieee80211_pspoll_get(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif; return NULL;
}
static inline struct sk_buff *ieee80211_proberesp_get(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif; return NULL;
}
static inline struct sk_buff *ieee80211_nullfunc_get(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                     int link_id, bool qos_ok) {
    (void)hw; (void)vif; (void)link_id; (void)qos_ok; return NULL;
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
static inline u32 ieee80211_calc_tx_airtime(struct ieee80211_hw *hw, struct ieee80211_tx_info *info, int len) {
    (void)hw; (void)info; (void)len; return 0;
}
static inline void ieee80211_radar_detected(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *ctx) {
    (void)hw; (void)ctx;
}
static inline void ieee80211_sta_set_buffered(struct ieee80211_sta *sta, u8 tid, bool buffered) {
    (void)sta; (void)tid; (void)buffered;
}
static inline struct sk_buff *ieee80211_beacon_get(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                   unsigned int link_id) {
    (void)hw; (void)vif; (void)link_id; return NULL;
}
static inline void ieee80211_tx_status_noskb(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                                             struct ieee80211_tx_info *info) {
    (void)hw; (void)sta; (void)info;
}
static inline struct sk_buff *ieee80211_get_buffered_bc(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif; return NULL;
}
static inline void ieee80211_iter_keys_rcu(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                           void (*iter)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                        struct ieee80211_sta *sta, struct ieee80211_key_conf *key,
                                                        void *data),
                                           void *iter_data) {
    (void)hw; (void)vif; (void)iter; (void)iter_data;
}
static inline void ieee80211_iter_keys(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                       void (*iter)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                    struct ieee80211_sta *sta, struct ieee80211_key_conf *key,
                                                    void *data),
                                       void *iter_data) {
    ieee80211_iter_keys_rcu(hw, vif, iter, iter_data);
}
static inline void ieee80211_restart_hw(struct ieee80211_hw *hw) { (void)hw; }
static inline struct wireless_dev *ieee80211_vif_to_wdev(struct ieee80211_vif *vif) { (void)vif; return NULL; }
static inline void cfg80211_background_radar_event(struct wiphy *wiphy, const struct cfg80211_chan_def *chandef, gfp_t gfp) {
    (void)wiphy; (void)chandef; (void)gfp;
}
static inline void ieee80211_color_change_finish(struct ieee80211_vif *vif, unsigned int link_id) {
    (void)vif; (void)link_id;
}
static inline const struct element *ieee80211_bss_get_elem(struct cfg80211_bss *bss, u8 id) {
    (void)bss; (void)id; return NULL;
}
static inline void cfg80211_bss_iter(struct wiphy *wiphy, struct cfg80211_chan_def *chandef,
                                     void (*iter)(struct wiphy *wiphy, struct cfg80211_bss *bss, void *data),
                                     void *iter_data) {
    (void)wiphy; (void)chandef; (void)iter; (void)iter_data;
}
static inline const u8 *cfg80211_find_ie(u8 eid, const u8 *ies, int len) {
    int off = 0;
    while (off + 2 <= len) {
        u8 id = ies[off], elen = ies[off + 1];
        if (off + 2 + elen > len) break;
        if (id == eid) return ies + off;
        off += 2 + elen;
    }
    return NULL;
}
static inline struct sk_buff *ieee80211_get_fils_discovery_tmpl(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif; return NULL;
}
static inline struct sk_buff *ieee80211_get_unsol_bcast_probe_resp_tmpl(struct ieee80211_hw *hw, struct ieee80211_vif *vif) {
    (void)hw; (void)vif; return NULL;
}
static inline struct ieee80211_channel *ieee80211_get_channel_khz(struct wiphy *wiphy, u32 freq_khz) {
    if (!wiphy) return NULL;
    u32 mhz = freq_khz / 1000;
    for (int b = 0; b < NUM_NL80211_BANDS; b++) {
        struct ieee80211_supported_band *sb = wiphy->bands[b];
        if (!sb) continue;
        for (int i = 0; i < sb->n_channels; i++) {
            if (sb->channels[i].center_freq == mhz) return &sb->channels[i];
        }
    }
    return NULL;
}
static inline struct ieee80211_channel *ieee80211_get_channel(struct wiphy *wiphy, int freq) {
    return ieee80211_get_channel_khz(wiphy, (u32)freq * 1000u);
}
static inline void ieee80211_request_smps(struct ieee80211_vif *vif, unsigned int link_id, enum ieee80211_smps_mode smps) {
    (void)vif; (void)link_id; (void)smps;
}
static inline void ieee80211_txq_get_depth(struct ieee80211_txq *txq, unsigned long *frame_cnt, unsigned long *byte_cnt) {
    (void)txq;
    if (frame_cnt) *frame_cnt = 0;
    if (byte_cnt) *byte_cnt = 0;
}
static inline int cfg80211_get_ies_channel_number(const u8 *ie, size_t ielen, enum nl80211_band band) {
    const u8 *p = cfg80211_find_ie(WLAN_EID_DS_PARAMS, ie, (int)ielen);
    (void)band;
    if (p && p[1] >= 1) return p[2];
    return -1;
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
static inline void ieee80211_schedule_txq(struct ieee80211_hw *hw, struct ieee80211_txq *txq) {
    (void)hw; (void)txq;
}
static inline const struct ieee80211_rate *ieee80211_get_rts_cts_rate(const struct ieee80211_hw *hw,
                                                                      const struct ieee80211_tx_info *c) {
    (void)hw; (void)c; return NULL;
}
static inline const struct element *cfg80211_find_elem(u8 eid, const u8 *ies, int len) {
    return (const struct element *)cfg80211_find_ie(eid, ies, len);
}
static inline bool cfg80211_channel_is_psc(struct ieee80211_channel *chan) {
    if (!chan || chan->band != NL80211_BAND_6GHZ) return false;
    int ch = ieee80211_frequency_to_channel((int)chan->center_freq);
    return ch >= 5 && ((ch - 5) % 16 == 0);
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
static inline void ieee80211_update_mu_groups(struct ieee80211_vif *vif, unsigned int link_id,
                                              const u8 *membership, const u8 *position) {
    (void)vif; (void)link_id; (void)membership; (void)position;
}
static inline bool ieee80211_vif_link_active(const struct ieee80211_vif *vif, unsigned int link_id) {
    return vif && (vif->active_links & BIT(link_id)) != 0;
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
    int  (*change_interface)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             enum nl80211_iftype new_type, bool p2p);
    void (*remove_interface)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    int  (*config)(struct ieee80211_hw *hw, int radio_idx, u32 changed);
    int  (*conf_tx)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                    unsigned int link_id, u16 ac, const struct ieee80211_tx_queue_params *params);
    void (*configure_filter)(struct ieee80211_hw *hw, unsigned int changed_flags,
                             unsigned int *total_flags, u64 multicast);
    void (*bss_info_changed)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct ieee80211_bss_conf *info, u64 changed);
    void (*vif_cfg_changed)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, u64 changed);
    void (*link_info_changed)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                              struct ieee80211_bss_conf *info, u64 changed);
    int  (*change_vif_links)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             u16 old_links, u16 new_links, struct ieee80211_bss_conf *old[IEEE80211_MLD_MAX_NUM_LINKS]);
    int  (*change_sta_links)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct ieee80211_sta *sta, u16 old_links, u16 new_links);
    void (*sw_scan_start)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, const u8 *mac_addr);
    void (*sw_scan_complete)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*sta_rate_tbl_update)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    int  (*set_tim)(struct ieee80211_hw *hw, struct ieee80211_sta *sta, bool set);
    void (*offset_tsf)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, s64 offset);
    void (*set_rekey_data)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct cfg80211_gtk_rekey_data *data);
    int  (*start_ap)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_bss_conf *link_conf);
    void (*stop_ap)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_bss_conf *link_conf);
    int  (*sta_add)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    int  (*sta_remove)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    int  (*sta_state)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                      enum ieee80211_sta_state old_state, enum ieee80211_sta_state new_state);
    void (*sta_pre_rcu_remove)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    void (*sta_notify)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, enum sta_notify_cmd cmd, struct ieee80211_sta *sta);
    void (*reset_tsf)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    bool (*tx_frames_pending)(struct ieee80211_hw *hw);
    int  (*tx_last_beacon)(struct ieee80211_hw *hw);
    int  (*set_tid_config)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                           struct ieee80211_sta *sta, struct cfg80211_tid_config *tid_conf);
    int  (*reset_tid_config)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct ieee80211_sta *sta, u8 tids);
    void (*update_vif_offload)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*set_default_unicast_key)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, int keyidx);
    bool (*can_activate_links)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, u16 active_links);
    void (*sta_rc_update)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta, u32 changed);
    void (*link_sta_rc_update)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_link_sta *link_sta, u32 changed);
    int  (*set_bitrate_mask)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, const struct cfg80211_bitrate_mask *mask);
    int  (*sta_set_txpwr)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    void (*sta_set_4addr)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta, bool enabled);
    void (*add_twt_setup)(struct ieee80211_hw *hw, struct ieee80211_sta *sta, struct ieee80211_twt_setup *twt);
    void (*twt_teardown_request)(struct ieee80211_hw *hw, struct ieee80211_sta *sta, u8 flowid);
    int  (*set_frag_threshold)(struct ieee80211_hw *hw, int radio_idx, u32 value);
    int  (*set_radar_background)(struct ieee80211_hw *hw, struct cfg80211_chan_def *chandef);
    void (*reconfig_complete)(struct ieee80211_hw *hw, enum ieee80211_reconfig_type reconfig_type);
    bool (*can_aggregate_in_amsdu)(struct ieee80211_hw *hw, struct sk_buff *head, struct sk_buff *skb);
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
    int  (*post_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                struct ieee80211_bss_conf *link_conf);
    void (*channel_switch_rx_beacon)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                     struct ieee80211_channel_switch *ch_switch);
    u64  (*prepare_multicast)(struct ieee80211_hw *hw, struct netdev_hw_addr_list *mc_list);
    void (*config_iface_filter)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                unsigned int filter_flags, unsigned int changed_flags);
    void (*allow_buffered_frames)(struct ieee80211_hw *hw, struct ieee80211_sta *sta, u16 tids,
                                  int num_frames, enum ieee80211_frame_release_type reason, bool more_data);
    void (*mgd_protect_tdls_discover)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, unsigned int link_id);
    void (*flush_sta)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    void (*update_tkip_key)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_key_conf *conf,
                            struct ieee80211_sta *sta, u32 iv32, u16 *phase1key);
    int  (*join_ibss)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    void (*leave_ibss)(struct ieee80211_hw *hw, struct ieee80211_vif *vif);
    int  (*tdls_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta,
                                u8 oper_class, struct cfg80211_chan_def *chandef,
                                struct sk_buff *tmpl_skb, u32 ch_sw_tm_ie);
    void (*tdls_cancel_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct ieee80211_sta *sta);
    void (*tdls_recv_channel_switch)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                     struct ieee80211_tdls_ch_sw_params *params);
    void (*event_callback)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, const struct ieee80211_event *event);
    void (*sync_rx_queues)(struct ieee80211_hw *hw);
    int  (*get_ftm_responder_stats)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                    struct cfg80211_ftm_responder_stats *ftm_stats);
    int  (*start_pmsr)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct cfg80211_pmsr_request *request);
    void (*abort_pmsr)(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct cfg80211_pmsr_request *request);
    int  (*set_hw_timestamp)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                             struct cfg80211_set_hw_timestamp *hwts);
    enum ieee80211_neg_ttlm_res (*can_neg_ttlm)(struct ieee80211_hw *hw, struct ieee80211_vif *vif,
                                                struct ieee80211_neg_ttlm *neg_ttlm);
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
    u16 max_listen_interval;
    u8  radiotap_mcs_details;
    u16 radiotap_vht_details;
    u8  offchannel_tx_hw_queue;
    u8  uapsd_queues;
    u8  uapsd_max_sp_len;
    u8  weight_multiplier;
    const char *rate_control_algorithm;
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

static inline void SET_IEEE80211_DEV(struct ieee80211_hw *hw, struct device *dev) {
    hw->wiphy->dev.parent = dev;
    hw->wiphy->hw = hw;
}
#define SET_IEEE80211_PERM_ADDR(hw, addr) memcpy((hw)->wiphy->perm_addr, (addr), ETH_ALEN)

/* mac80211 driver API */
struct ieee80211_hw *ieee80211_alloc_hw(size_t priv_data_len, const struct ieee80211_ops *ops);
int  ieee80211_register_hw(struct ieee80211_hw *hw);
void ieee80211_unregister_hw(struct ieee80211_hw *hw);
void ieee80211_free_hw(struct ieee80211_hw *hw);
void ieee80211_rx_napi(struct ieee80211_hw *hw, struct ieee80211_sta *sta,
                       struct sk_buff *skb, struct napi_struct *napi);
static inline void ieee80211_rx(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_rx_napi(hw, NULL, skb, NULL);
}
static inline void ieee80211_rx_ni(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_rx_napi(hw, NULL, skb, NULL);
}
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
static inline void ieee80211_tx_status_skb(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_tx_status(hw, skb);
}
static inline void ieee80211_tx_status_ni(struct ieee80211_hw *hw, struct sk_buff *skb) {
    ieee80211_tx_status(hw, skb);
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
static inline void ieee80211_wake_queue(struct ieee80211_hw *hw, int queue) { (void)hw; (void)queue; }
static inline void ieee80211_stop_queue(struct ieee80211_hw *hw, int queue) { (void)hw; (void)queue; }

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

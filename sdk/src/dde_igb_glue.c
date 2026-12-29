#include "dde_linux_compat.h"

/* Minimal igb ethtool / PTP / XSK / filter glue for UEFI pre-boot. */
static const struct ethtool_ops dde_igb_ethtool_ops = {
    .get_link = ethtool_op_get_link,
};

struct igb_adapter;
struct igb_q_vector;
struct igb_ring;
struct igb_nfc_filter;

void igb_set_ethtool_ops(struct net_device *netdev) {
    netdev->ethtool_ops = &dde_igb_ethtool_ops;
}

void igb_write_rss_indir_tbl(struct igb_adapter *adapter) { (void)adapter; }

void igb_ptp_init(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_stop(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_reset(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_suspend(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_rx_hang(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_tx_hang(struct igb_adapter *adapter) { (void)adapter; }
void igb_ptp_rx_rgtstamp(struct igb_q_vector *q_vector, struct sk_buff *skb) {
    (void)q_vector; (void)skb;
}
int igb_ptp_rx_pktstamp(struct igb_q_vector *q_vector, void *va, struct sk_buff *skb) {
    (void)q_vector; (void)va; (void)skb; return 0;
}
int igb_ptp_hwtstamp_get(struct net_device *netdev, struct kernel_hwtstamp_config *config) {
    (void)netdev; (void)config; return -EOPNOTSUPP;
}
int igb_ptp_hwtstamp_set(struct net_device *netdev, struct kernel_hwtstamp_config *config,
                         struct netlink_ext_ack *extack) {
    (void)netdev; (void)config; (void)extack; return -EOPNOTSUPP;
}

int igb_add_filter(struct igb_adapter *adapter, struct igb_nfc_filter *input) {
    (void)adapter; (void)input; return -EOPNOTSUPP;
}
int igb_erase_filter(struct igb_adapter *adapter, struct igb_nfc_filter *input) {
    (void)adapter; (void)input; return 0;
}

struct xsk_buff_pool *igb_xsk_pool(struct igb_adapter *adapter, struct igb_ring *ring) {
    (void)adapter; (void)ring; return NULL;
}
int igb_xsk_pool_setup(struct igb_adapter *adapter, struct xsk_buff_pool *pool, u16 qid) {
    (void)adapter; (void)pool; (void)qid; return -EOPNOTSUPP;
}
bool igb_alloc_rx_buffers_zc(struct igb_ring *rx_ring, u16 count) {
    (void)rx_ring; (void)count; return false;
}
void igb_clean_rx_ring_zc(struct igb_ring *rx_ring) { (void)rx_ring; }
int igb_clean_rx_irq_zc(struct igb_q_vector *q_vector, struct xsk_buff_pool *xsk_pool, const int budget) {
    (void)q_vector; (void)xsk_pool; (void)budget; return 0;
}
bool igb_xmit_zc(struct igb_ring *tx_ring, struct xsk_buff_pool *xsk_pool) {
    (void)tx_ring; (void)xsk_pool; return true;
}
int igb_xsk_wakeup(struct net_device *dev, u32 qid, u32 flags) {
    (void)dev; (void)qid; (void)flags; return -EOPNOTSUPP;
}

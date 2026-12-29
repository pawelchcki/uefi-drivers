#include "dde_linux_compat.h"

/* Minimal igc ethtool / PTP / TSN / XDP / dump glue for UEFI pre-boot. */
static const struct ethtool_ops dde_igc_ethtool_ops = {
    .get_link = ethtool_op_get_link,
};

struct igc_adapter;
struct igc_ptp_tx_tstamp;

void igc_ethtool_set_ops(struct net_device *netdev) {
    netdev->ethtool_ops = &dde_igc_ethtool_ops;
}

void igc_write_rss_indir_tbl(struct igc_adapter *adapter) { (void)adapter; }
void igc_rings_dump(struct igc_adapter *adapter) { (void)adapter; }
void igc_regs_dump(struct igc_adapter *adapter) { (void)adapter; }

void igc_ptp_init(struct igc_adapter *adapter) { (void)adapter; }
void igc_ptp_stop(struct igc_adapter *adapter) { (void)adapter; }
void igc_ptp_reset(struct igc_adapter *adapter) { (void)adapter; }
void igc_ptp_suspend(struct igc_adapter *adapter) { (void)adapter; }
void igc_ptp_tx_hang(struct igc_adapter *adapter) { (void)adapter; }
void igc_ptp_read(struct igc_adapter *adapter, struct timespec64 *ts) {
    (void)adapter; if (ts) memset(ts, 0, sizeof(*ts));
}
ktime_t igc_ptp_rx_pktstamp(struct igc_adapter *adapter, __le32 *buf) {
    (void)adapter; (void)buf; return 0;
}
void igc_ptp_tx_tstamp_event(struct igc_adapter *adapter, u32 tsynctxctl) {
    (void)adapter; (void)tsynctxctl;
}
void igc_ptp_clear_xsk_tx_tstamp_queue(struct igc_adapter *adapter, u16 queue) {
    (void)adapter; (void)queue;
}
int igc_ptp_hwtstamp_get(struct net_device *netdev, struct kernel_hwtstamp_config *config) {
    (void)netdev; (void)config; return -EOPNOTSUPP;
}
int igc_ptp_hwtstamp_set(struct net_device *netdev, struct kernel_hwtstamp_config *config,
                         struct netlink_ext_ack *extack) {
    (void)netdev; (void)config; (void)extack; return -EOPNOTSUPP;
}

int  igc_tsn_offload_apply(struct igc_adapter *adapter) { (void)adapter; return 0; }
int  igc_tsn_reset(struct igc_adapter *adapter) { (void)adapter; return 0; }
void igc_tsn_adjust_txtime_offset(struct igc_adapter *adapter) { (void)adapter; }
bool igc_tsn_is_taprio_activated_by_user(struct igc_adapter *adapter) { (void)adapter; return false; }
void igc_fpe_init(struct igc_adapter *adapter) { (void)adapter; }
void igc_fpe_save_preempt_queue(struct igc_adapter *adapter, const struct tc_mqprio_qopt_offload *mqprio) {
    (void)adapter; (void)mqprio;
}
void igc_fpe_clear_preempt_queue(struct igc_adapter *adapter) { (void)adapter; }

int igc_xdp_set_prog(struct igc_adapter *adapter, struct bpf_prog *prog, struct netlink_ext_ack *extack) {
    (void)adapter; (void)prog; (void)extack; return -EOPNOTSUPP;
}
int igc_xdp_setup_pool(struct igc_adapter *adapter, struct xsk_buff_pool *pool, u16 queue_id) {
    (void)adapter; (void)pool; (void)queue_id; return -EOPNOTSUPP;
}

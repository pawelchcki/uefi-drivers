#include "dde_linux_compat.h"

/* Minimal e1000e ethtool + PTP glue for UEFI pre-boot (avoids userspace ioctl/PTP clock code). */
static const struct ethtool_ops dde_e1000e_ethtool_ops = {
    .get_link = ethtool_op_get_link,
};

void e1000e_set_ethtool_ops(struct net_device *netdev) {
    netdev->ethtool_ops = &dde_e1000e_ethtool_ops;
}

struct e1000_adapter;
void e1000e_ptp_init(struct e1000_adapter *adapter) { (void)adapter; }
void e1000e_ptp_remove(struct e1000_adapter *adapter) { (void)adapter; }

#include "dde_linux_compat.h"

/* Minimal vmxnet3 ethtool + XDP glue for UEFI pre-boot. */
static const struct ethtool_ops dde_vmxnet3_ethtool_ops = {
    .get_link = ethtool_op_get_link,
};

void vmxnet3_set_ethtool_ops(struct net_device *netdev) {
    netdev->ethtool_ops = &dde_vmxnet3_ethtool_ops;
}

void vmxnet3_get_stats64(struct net_device *netdev, struct rtnl_link_stats64 *stats) {
    (void)netdev;
    if (stats) memset(stats, 0, sizeof(*stats));
}

netdev_features_t vmxnet3_fix_features(struct net_device *netdev, netdev_features_t features) {
    (void)netdev;
    return features;
}

int vmxnet3_set_features(struct net_device *netdev, netdev_features_t features) {
    (void)netdev; (void)features;
    return 0;
}

netdev_features_t vmxnet3_features_check(struct sk_buff *skb, struct net_device *netdev, netdev_features_t features) {
    (void)skb; (void)netdev;
    return features;
}

int vmxnet3_xdp(struct net_device *netdev, struct netdev_bpf *bpf) {
    (void)netdev; (void)bpf; return -EOPNOTSUPP;
}

int vmxnet3_xdp_xmit(struct net_device *dev, int n, struct xdp_frame **frames, u32 flags) {
    (void)dev; (void)n; (void)frames; (void)flags; return -EOPNOTSUPP;
}

struct vmxnet3_adapter;
struct vmxnet3_rx_queue;
struct Vmxnet3_RxCompDesc;
struct vmxnet3_rx_buf_info;
struct Vmxnet3_RxDesc;

int vmxnet3_process_xdp(struct vmxnet3_adapter *adapter,
                        struct vmxnet3_rx_queue *rq,
                        struct Vmxnet3_RxCompDesc *rcd,
                        struct vmxnet3_rx_buf_info *rbi,
                        struct Vmxnet3_RxDesc *rxd,
                        struct sk_buff **skb_xdp_pass) {
    (void)adapter; (void)rq; (void)rcd; (void)rbi; (void)rxd; (void)skb_xdp_pass;
    return XDP_PASS;
}

int vmxnet3_process_xdp_small(struct vmxnet3_adapter *adapter,
                              struct vmxnet3_rx_queue *rq,
                              void *data, int len,
                              struct sk_buff **skb_xdp_pass) {
    (void)adapter; (void)rq; (void)data; (void)len; (void)skb_xdp_pass;
    return XDP_PASS;
}

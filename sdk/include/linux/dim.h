#ifndef UEFI_DRIVERS_LINUX_DIM_H
#define UEFI_DRIVERS_LINUX_DIM_H

#include "dde_linux_compat.h"

#define DIM_START_MEASURE 0
#define DIM_CQ_PERIOD_MODE_START_FROM_EQE 0
#define DIM_COALESCE_USEC 0
#define DIM_COALESCE_PKTS 1
#define DIM_PROFILE_RX    0
#define DIM_PROFILE_TX    1

struct dim_cq_moder {
    u16 usec;
    u16 pkts;
    u16 comps;
    u8  cq_period_mode;
};

struct dim_sample {
    ktime_t time;
    u32 pkt_ctr;
    u32 byte_ctr;
    u16 event_ctr;
    u32 comp_ctr;
};

struct dim {
    u8 state;
    struct dim_sample start_sample;
    struct dim_sample measuring_sample;
    struct work_struct work;
    void *priv;
    u8 profile_ix;
    u8 mode;
    u8 tune_state;
    u8 steps_right;
    u8 steps_left;
    u8 tired;
};

static inline void dim_update_sample(u16 event_ctr, u64 packets, u64 bytes, struct dim_sample *s) {
    if (!s) return;
    s->time = ktime_get();
    s->pkt_ctr = (u32)packets;
    s->byte_ctr = (u32)bytes;
    s->event_ctr = event_ctr;
}
static inline void net_dim(struct dim *dim, struct dim_sample *end_sample) { (void)dim; (void)end_sample; }
static inline void net_dim_work_cancel(struct dim *dim) { (void)dim; }
static inline int  net_dim_init_irq_moder(struct net_device *dev, u8 profile_flags, u8 coal_flags,
                                          u8 rx_mode, u8 tx_mode, void (*rx_fn)(struct work_struct *),
                                          void (*tx_fn)(struct work_struct *)) {
    (void)dev; (void)profile_flags; (void)coal_flags; (void)rx_mode; (void)tx_mode; (void)rx_fn; (void)tx_fn;
    return 0;
}
static inline void net_dim_free_irq_moder(struct net_device *dev) { (void)dev; }
static inline struct dim_cq_moder net_dim_get_rx_irq_moder(struct net_device *dev, struct dim *dim) {
    struct dim_cq_moder m = { 0 }; (void)dev; (void)dim; return m;
}
static inline void net_dim_setting(struct net_device *dev, struct dim *dim, bool is_tx) {
    (void)dev; (void)dim; (void)is_tx;
}

#endif /* UEFI_DRIVERS_LINUX_DIM_H */

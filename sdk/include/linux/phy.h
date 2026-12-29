#ifndef UEFI_DRIVERS_LINUX_PHY_H
#define UEFI_DRIVERS_LINUX_PHY_H

#include "dde_linux_compat.h"

#define MII_BUS_ID_SIZE 61
#define PHY_MAX_ADDR    32
#define PHY_MAC_INTERRUPT (-1)
#define MDIO_MMD_PCS    3
#define MDIO_MMD_AN     7
#define MDIO_MMD_VEND2  31
#define MDIO_AN_EEE_ADV 60
#define MDIO_AN_EEE_ADV2 62
#define MDIO_AN_EEE_LPABLE 61
#define MDIO_PCS_EEE_ABLE 20
#define MDIO_CTRL1_LPOWER 0x0800
#define MDIO_STAT2      8
#define MDIO_AN_10GBT_CTRL 32
#define MDIO_AN_10GBT_CTRL_ADV2_5G 0x0080
#define MDIO_AN_10GBT_CTRL_ADV5G   0x0100

typedef enum {
    PHY_INTERFACE_MODE_NA = 0,
    PHY_INTERFACE_MODE_MII,
    PHY_INTERFACE_MODE_GMII,
    PHY_INTERFACE_MODE_SGMII,
    PHY_INTERFACE_MODE_RGMII,
    PHY_INTERFACE_MODE_RGMII_ID,
    PHY_INTERFACE_MODE_2500BASEX,
} phy_interface_t;

struct mii_bus;
struct phy_device;

struct mdio_device {
    struct device dev;
    struct mii_bus *bus;
    int addr;
};

struct phy_driver {
    const char *name;
};

struct mii_bus {
    const char *name;
    char id[MII_BUS_ID_SIZE];
    void *priv;
    int (*read)(struct mii_bus *bus, int addr, int regnum);
    int (*write)(struct mii_bus *bus, int addr, int regnum, u16 val);
    int (*read_c45)(struct mii_bus *bus, int addr, int devad, int regnum);
    int (*write_c45)(struct mii_bus *bus, int addr, int devad, int regnum, u16 val);
    int (*reset)(struct mii_bus *bus);
    struct mutex mdio_lock;
    struct device *parent;
    u32 phy_mask;
    int irq[PHY_MAX_ADDR];
    struct phy_device *phy_map[PHY_MAX_ADDR];
};

struct phy_device {
    struct mdio_device mdio;
    const struct phy_driver *drv;
    u32 phy_id;
    int speed;
    int duplex;
    int link;
    int autoneg;
    int pause;
    int asym_pause;
    bool mac_managed_pm;
    bool suspended;
    phy_interface_t interface;
    __ETHTOOL_DECLARE_LINK_MODE_MASK(supported);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(advertising);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(lp_advertising);
    struct net_device *attached_dev;
    void (*adjust_link)(struct net_device *dev);
};

#define phydev_err(phydev, fmt, ...)  dev_err(&(phydev)->mdio.dev, fmt, ##__VA_ARGS__)
#define phydev_warn(phydev, fmt, ...) dev_warn(&(phydev)->mdio.dev, fmt, ##__VA_ARGS__)
#define phydev_info(phydev, fmt, ...) dev_info(&(phydev)->mdio.dev, fmt, ##__VA_ARGS__)

static inline void linkmode_clear_bit(int nr, volatile unsigned long *addr) { clear_bit(nr, addr); }
static inline void linkmode_set_bit(int nr, volatile unsigned long *addr) { set_bit(nr, addr); }
static inline int  linkmode_test_bit(int nr, const volatile unsigned long *addr) { return test_bit(nr, addr); }

static inline struct mii_bus *devm_mdiobus_alloc(struct device *dev) {
    struct mii_bus *bus = (struct mii_bus *)devm_kzalloc(dev, sizeof(*bus), GFP_KERNEL);
    if (bus) {
        bus->parent = dev;
        mutex_init(&bus->mdio_lock);
    }
    return bus;
}

static inline int devm_mdiobus_register(struct device *dev, struct mii_bus *bus) {
    static const struct phy_driver dde_genphy_drv = { .name = "Generic PHY" };
    if (!bus) return -EINVAL;
    for (int i = 0; i < PHY_MAX_ADDR; i++) {
        if (bus->phy_mask & (1U << i)) continue;
        struct phy_device *phy = (struct phy_device *)devm_kzalloc(dev, sizeof(*phy), GFP_KERNEL);
        if (!phy) return -ENOMEM;
        phy->mdio.bus = bus;
        phy->mdio.addr = i;
        phy->drv = &dde_genphy_drv;
        phy->speed = SPEED_1000;
        phy->duplex = DUPLEX_FULL;
        phy->autoneg = AUTONEG_ENABLE;
        if (bus->read) {
            int id1 = bus->read(bus, i, MII_PHYSID1);
            int id2 = bus->read(bus, i, MII_PHYSID2);
            if (id1 >= 0 && id2 >= 0) phy->phy_id = ((u32)id1 << 16) | (u32)id2;
        }
        bus->phy_map[i] = phy;
    }
    return 0;
}

static inline struct phy_device *mdiobus_get_phy(struct mii_bus *bus, int addr) {
    if (!bus || addr < 0 || addr >= PHY_MAX_ADDR) return NULL;
    return bus->phy_map[addr];
}

static inline void phy_lock_mdio_bus(struct phy_device *phydev) {
    if (phydev && phydev->mdio.bus) mutex_lock(&phydev->mdio.bus->mdio_lock);
}
static inline void phy_unlock_mdio_bus(struct phy_device *phydev) {
    if (phydev && phydev->mdio.bus) mutex_unlock(&phydev->mdio.bus->mdio_lock);
}

static inline int __phy_read(struct phy_device *phydev, u32 regnum) {
    if (!phydev || !phydev->mdio.bus || !phydev->mdio.bus->read) return -EIO;
    return phydev->mdio.bus->read(phydev->mdio.bus, phydev->mdio.addr, (int)regnum);
}
static inline int phy_read(struct phy_device *phydev, u32 regnum) { return __phy_read(phydev, regnum); }

static inline int __phy_write(struct phy_device *phydev, u32 regnum, u16 val) {
    if (!phydev || !phydev->mdio.bus || !phydev->mdio.bus->write) return -EIO;
    return phydev->mdio.bus->write(phydev->mdio.bus, phydev->mdio.addr, (int)regnum, val);
}
static inline int phy_write(struct phy_device *phydev, u32 regnum, u16 val) { return __phy_write(phydev, regnum, val); }

static inline int __phy_modify(struct phy_device *phydev, u32 regnum, u16 mask, u16 set) {
    int ret = __phy_read(phydev, regnum);
    if (ret < 0) return ret;
    u16 new_val = (u16)(((u16)ret & ~mask) | set);
    if (new_val == (u16)ret) return 0;
    return __phy_write(phydev, regnum, new_val);
}
static inline int phy_modify(struct phy_device *phydev, u32 regnum, u16 mask, u16 set) {
    return __phy_modify(phydev, regnum, mask, set);
}
static inline int phy_set_bits(struct phy_device *phydev, u32 regnum, u16 val) { return phy_modify(phydev, regnum, 0, val); }
static inline int phy_clear_bits(struct phy_device *phydev, u32 regnum, u16 val) { return phy_modify(phydev, regnum, val, 0); }

static inline int __phy_read_mmd(struct phy_device *phydev, int devad, u32 regnum) {
    if (!phydev || !phydev->mdio.bus) return -EIO;
    if (phydev->mdio.bus->read_c45)
        return phydev->mdio.bus->read_c45(phydev->mdio.bus, phydev->mdio.addr, devad, (int)regnum);
    return 0;
}
static inline int phy_read_mmd(struct phy_device *phydev, int devad, u32 regnum) { return __phy_read_mmd(phydev, devad, regnum); }
static inline int __phy_write_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 val) {
    if (!phydev || !phydev->mdio.bus) return -EIO;
    if (phydev->mdio.bus->write_c45)
        return phydev->mdio.bus->write_c45(phydev->mdio.bus, phydev->mdio.addr, devad, (int)regnum, val);
    return 0;
}
static inline int phy_write_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 val) { return __phy_write_mmd(phydev, devad, regnum, val); }
static inline int __phy_modify_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 mask, u16 set) {
    int ret = __phy_read_mmd(phydev, devad, regnum);
    if (ret < 0) return ret;
    return __phy_write_mmd(phydev, devad, regnum, (u16)(((u16)ret & ~mask) | set));
}
static inline int phy_modify_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 mask, u16 set) {
    return __phy_modify_mmd(phydev, devad, regnum, mask, set);
}
static inline int phy_set_bits_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 val) {
    return phy_modify_mmd(phydev, devad, regnum, 0, val);
}
static inline int phy_clear_bits_mmd(struct phy_device *phydev, int devad, u32 regnum, u16 val) {
    return phy_modify_mmd(phydev, devad, regnum, val, 0);
}

static inline int phy_select_page(struct phy_device *phydev, int page) {
    int old = phy_read(phydev, 0x1f);
    if (old >= 0) phy_write(phydev, 0x1f, (u16)page);
    return old;
}
static inline int phy_restore_page(struct phy_device *phydev, int oldpage, int ret) {
    if (oldpage >= 0) phy_write(phydev, 0x1f, (u16)oldpage);
    return ret;
}
static inline int phy_read_paged(struct phy_device *phydev, int page, u32 regnum) {
    int old = phy_select_page(phydev, page);
    int ret = (old >= 0) ? phy_read(phydev, regnum) : old;
    return phy_restore_page(phydev, old, ret);
}
static inline int phy_write_paged(struct phy_device *phydev, int page, u32 regnum, u16 val) {
    int old = phy_select_page(phydev, page);
    int ret = (old >= 0) ? phy_write(phydev, regnum, val) : old;
    return phy_restore_page(phydev, old, ret);
}
static inline int phy_modify_paged(struct phy_device *phydev, int page, u32 regnum, u16 mask, u16 set) {
    int old = phy_select_page(phydev, page);
    int ret = (old >= 0) ? phy_modify(phydev, regnum, mask, set) : old;
    return phy_restore_page(phydev, old, ret);
}
static inline int phy_modify_paged_changed(struct phy_device *phydev, int page, u32 regnum, u16 mask, u16 set) {
    return phy_modify_paged(phydev, page, regnum, mask, set);
}

#define phy_read_poll_timeout(phydev, regnum, val, cond, sleep_us, timeout_us, sleep_before_read) ({ \
    unsigned long __end = dde_jiffies() + usecs_to_jiffies((timeout_us) ? (timeout_us) : 1000); \
    int __rc = 0; \
    for (;;) { \
        (val) = phy_read((phydev), (regnum)); \
        if ((val) < 0) { __rc = (val); break; } \
        if (cond) break; \
        if (time_after(dde_jiffies(), __end)) { __rc = -ETIMEDOUT; break; } \
        if (sleep_us) udelay(sleep_us); \
    } \
    __rc; \
})

static inline int genphy_soft_reset(struct phy_device *phydev) {
    return phy_modify(phydev, MII_BMCR, 0, BMCR_RESET);
}
static inline int phy_init_hw(struct phy_device *phydev) { (void)phydev; return 0; }
static inline int phy_connect_direct(struct net_device *dev, struct phy_device *phydev,
                                     void (*handler)(struct net_device *), phy_interface_t iface) {
    if (!phydev) return -ENODEV;
    phydev->attached_dev = dev;
    phydev->adjust_link = handler;
    phydev->interface = iface;
    return 0;
}
static inline void phy_disconnect(struct phy_device *phydev) {
    if (phydev) { phydev->attached_dev = NULL; phydev->adjust_link = NULL; }
}
static inline void phy_attached_info(struct phy_device *phydev) { (void)phydev; }
static inline void phy_print_status(struct phy_device *phydev) { (void)phydev; }
static inline void phy_start(struct phy_device *phydev) {
    if (!phydev) return;
    int bmsr = phy_read(phydev, MII_BMSR);
    if (bmsr >= 0) bmsr = phy_read(phydev, MII_BMSR);
    phydev->link = (bmsr >= 0 && (bmsr & BMSR_LSTATUS)) ? 1 : 0;
    if (phydev->attached_dev) {
        if (phydev->link) netif_carrier_on(phydev->attached_dev);
        else netif_carrier_off(phydev->attached_dev);
        if (phydev->adjust_link) phydev->adjust_link(phydev->attached_dev);
    }
}
static inline void phy_stop(struct phy_device *phydev) { if (phydev) phydev->link = 0; }
static inline void phy_mac_interrupt(struct phy_device *phydev) { phy_start(phydev); }
static inline int  phy_start_aneg(struct phy_device *phydev) { (void)phydev; return 0; }
static inline int  phy_suspend(struct phy_device *phydev) { (void)phydev; return 0; }
static inline int  phy_resume(struct phy_device *phydev) { (void)phydev; return 0; }
static inline int  phy_speed_down(struct phy_device *phydev, bool sync) { (void)phydev; (void)sync; return 0; }
static inline int  phy_speed_up(struct phy_device *phydev) { (void)phydev; return 0; }
static inline void phy_set_max_speed(struct phy_device *phydev, u32 max_speed) { (void)phydev; (void)max_speed; }
static inline void phy_support_asym_pause(struct phy_device *phydev) { (void)phydev; }
static inline void phy_support_eee(struct phy_device *phydev) { (void)phydev; }
static inline void phy_disable_eee_mode(struct phy_device *phydev, u32 mode) { (void)phydev; (void)mode; }
static inline void phy_set_asym_pause(struct phy_device *phydev, bool rx, bool tx) { (void)phydev; (void)rx; (void)tx; }
static inline void phy_get_pause(struct phy_device *phydev, bool *tx_pause, bool *rx_pause) {
    (void)phydev; if (tx_pause) *tx_pause = false; if (rx_pause) *rx_pause = false;
}
static inline int  phy_do_ioctl_running(struct net_device *dev, struct ifreq *ifr, int cmd) {
    (void)dev; (void)ifr; (void)cmd; return -EOPNOTSUPP;
}
static inline int  phy_ethtool_get_link_ksettings(struct net_device *ndev, struct ethtool_link_ksettings *cmd) {
    (void)ndev; (void)cmd; return 0;
}
static inline int  phy_ethtool_set_link_ksettings(struct net_device *ndev, const struct ethtool_link_ksettings *cmd) {
    (void)ndev; (void)cmd; return 0;
}
static inline int  phy_ethtool_nway_reset(struct net_device *ndev) { (void)ndev; return 0; }
static inline int  phy_ethtool_get_eee(struct phy_device *phydev, struct ethtool_keee *data) {
    (void)phydev; (void)data; return -EOPNOTSUPP;
}
static inline int  phy_ethtool_set_eee(struct phy_device *phydev, struct ethtool_keee *data) {
    (void)phydev; (void)data; return -EOPNOTSUPP;
}

#endif /* UEFI_DRIVERS_LINUX_PHY_H */

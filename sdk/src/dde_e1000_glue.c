#include "dde_linux_compat.h"

/* e1000_ethtool.c implements userspace ethtool ioctls (diagnostics/led/wol).
 * In UEFI pre-boot we only need the link-status op wired into net_device. */
static int dde_e1000_get_eeprom_len(struct net_device *netdev) { (void)netdev; return 0; }
static int dde_e1000_get_eeprom(struct net_device *netdev, struct ethtool_eeprom *e, u8 *b) {
    (void)netdev; (void)e; (void)b; return 0;
}

static const struct ethtool_ops dde_e1000_ethtool_ops = {
    .get_link = ethtool_op_get_link,
    .get_eeprom_len = dde_e1000_get_eeprom_len,
    .get_eeprom = dde_e1000_get_eeprom,
};

void e1000_set_ethtool_ops(struct net_device *netdev) {
    netdev->ethtool_ops = &dde_e1000_ethtool_ops;
}

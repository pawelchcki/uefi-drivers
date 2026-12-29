#include "dde_mac80211.h"

struct mt792x_dev;

/* Omitted Linux debugfs registration for UEFI freestanding mt7921e.rdrv. */
int mt7921_init_debugfs(struct mt792x_dev *dev) {
    (void)dev;
    return 0;
}

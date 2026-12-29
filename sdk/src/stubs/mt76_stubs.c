#include "dde_mac80211.h"

/* Omitted Linux debugfs registration stubs for freestanding UEFI mt76 drivers. */
struct mt792x_dev;
struct mt7915_phy;
struct mt7615_dev;
struct mt7603_dev;
struct mt76x02_dev;

struct mt7915_dev;
struct mt76_dev;

int mt7921_init_debugfs(struct mt792x_dev *dev) { (void)dev; return 0; }
int mt7925_init_debugfs(struct mt792x_dev *dev) { (void)dev; return 0; }
int mt7915_init_debugfs(struct mt7915_phy *phy) { (void)phy; return 0; }
void mt7915_debugfs_rx_log(struct mt7915_dev *dev, const void *data, int len) { (void)dev; (void)data; (void)len; }
void mt7915_debugfs_rx_fw_monitor(struct mt7915_dev *dev, const void *data, int len) { (void)dev; (void)data; (void)len; }
void mt76_wed_dma_reset(struct mt76_dev *dev) { (void)dev; }
int mt7615_init_debugfs(struct mt7615_dev *dev) { (void)dev; return 0; }
int mt7603_init_debugfs(struct mt7603_dev *dev) { (void)dev; return 0; }
int mt76x02_init_debugfs(struct mt76x02_dev *dev) { (void)dev; return 0; }

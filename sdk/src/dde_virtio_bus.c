#include <linux/virtio.h>
#include <linux/virtio_config.h>
#include <linux/virtio_ring.h>
#include <linux/virtio_features.h>

/* Minimal VirtIO bus implementation for UEFI DDE (replaces Linux drivers/virtio/virtio.c
 * driver-core / sysfs / kobject glue while executing the full VirtIO 1.0 handshake). */

#define MAX_VIRTIO_DRIVERS 4
static struct virtio_driver *g_virtio_drivers[MAX_VIRTIO_DRIVERS];
static int g_num_virtio_drivers = 0;
static struct virtio_device *g_active_vdev = NULL;
static int g_virtio_next_index = 0;

void virtio_add_status(struct virtio_device *dev, unsigned int status) {
    might_sleep();
    dev->config->set_status(dev, dev->config->get_status(dev) | status);
}

void virtio_reset_device(struct virtio_device *dev) {
    if (dev && dev->config && dev->config->reset) {
        dev->config->reset(dev);
    }
}

void virtio_check_driver_offered_feature(const struct virtio_device *vdev, unsigned int fbit) {
    (void)vdev; (void)fbit;
}

void virtio_config_changed(struct virtio_device *dev) {
    if (!dev) return;
    if (!dev->config_core_enabled) {
        dev->config_change_pending = true;
        return;
    }
    struct virtio_driver *drv = dev->dev.driver ? drv_to_virtio(dev->dev.driver) : NULL;
    if (drv && drv->config_changed) {
        drv->config_changed(dev);
    }
}

void virtio_config_driver_disable(struct virtio_device *dev) {
    if (dev) dev->config_core_enabled = false;
}

void virtio_config_driver_enable(struct virtio_device *dev) {
    if (!dev) return;
    dev->config_core_enabled = true;
    if (dev->config_change_pending) {
        dev->config_change_pending = false;
        virtio_config_changed(dev);
    }
}

int virtio_device_reset_prepare(struct virtio_device *dev) { (void)dev; return 0; }
int virtio_device_reset_done(struct virtio_device *dev) { (void)dev; return 0; }

static bool virtio_id_match(const struct virtio_device *dev, const struct virtio_device_id *id) {
    if (id->device != dev->id.device && id->device != VIRTIO_DEV_ANY_ID)
        return false;
    return id->vendor == VIRTIO_DEV_ANY_ID || id->vendor == dev->id.vendor;
}

static struct virtio_driver *find_virtio_driver(const struct virtio_device *dev) {
    for (int i = 0; i < g_num_virtio_drivers; i++) {
        struct virtio_driver *drv = g_virtio_drivers[i];
        if (!drv || !drv->id_table) continue;
        for (const struct virtio_device_id *id = drv->id_table; id->device; id++) {
            if (virtio_id_match(dev, id)) return drv;
        }
    }
    return NULL;
}

static void dde_virtio_get_features(struct virtio_device *dev, u64 *features) {
    virtio_features_zero(features);
    if (dev->config->get_extended_features) {
        dev->config->get_extended_features(dev, features);
    } else if (dev->config->get_features) {
        features[0] = dev->config->get_features(dev);
    }
}

int virtio_finalize_features(struct virtio_device *dev) {
    int ret = dev->config->finalize_features(dev);
    if (ret) return ret;
    if (!virtio_has_feature(dev, VIRTIO_F_VERSION_1)) return 0;
    virtio_add_status(dev, VIRTIO_CONFIG_S_FEATURES_OK);
    u8 status = dev->config->get_status(dev);
    if (!(status & VIRTIO_CONFIG_S_FEATURES_OK)) {
        dev_err(&dev->dev, "virtio: device refuses features: %x\n", status);
        return -ENODEV;
    }
    return 0;
}

int register_virtio_device(struct virtio_device *dev) {
    if (!dev || !dev->config) return -EINVAL;
    dev->index = g_virtio_next_index++;
    spin_lock_init(&dev->config_lock);
    dev->config_core_enabled = false;
    dev->config_change_pending = false;
    INIT_LIST_HEAD(&dev->vqs);
    spin_lock_init(&dev->vqs_list_lock);

    /* Reset device and set ACKNOWLEDGE */
    virtio_reset_device(dev);
    virtio_add_status(dev, VIRTIO_CONFIG_S_ACKNOWLEDGE);

    struct virtio_driver *drv = find_virtio_driver(dev);
    if (!drv) {
        return -ENODEV;
    }

    dev->dev.driver = &drv->driver;
    virtio_add_status(dev, VIRTIO_CONFIG_S_DRIVER);

    u64 device_features[VIRTIO_FEATURES_U64S];
    u64 driver_features[VIRTIO_FEATURES_U64S];
    dde_virtio_get_features(dev, device_features);

    virtio_features_zero(driver_features);
    for (unsigned int i = 0; i < drv->feature_table_size; i++) {
        unsigned int f = drv->feature_table[i];
        if (f < VIRTIO_FEATURES_BITS)
            virtio_features_set_bit(driver_features, f);
    }

    if (virtio_features_test_bit(device_features, VIRTIO_F_VERSION_1)) {
        for (int i = 0; i < VIRTIO_FEATURES_U64S; i++)
            dev->features_array[i] = driver_features[i] & device_features[i];
    } else {
        u64 legacy = driver_features[0];
        if (drv->feature_table_legacy) {
            legacy = 0;
            for (unsigned int i = 0; i < drv->feature_table_size_legacy; i++) {
                unsigned int f = drv->feature_table_legacy[i];
                if (f < 64) legacy |= (1ULL << f);
            }
        }
        virtio_features_from_u64(dev->features_array, legacy & device_features[0]);
    }

    /* Preserve transport features */
    for (unsigned int i = VIRTIO_TRANSPORT_F_START; i < VIRTIO_TRANSPORT_F_END; i++) {
        if (virtio_features_test_bit(device_features, i))
            __virtio_set_bit(dev, i);
    }

    int err = dev->config->finalize_features(dev);
    if (err) goto err_fail;

    if (drv->validate) {
        u64 before[VIRTIO_FEATURES_U64S];
        virtio_features_copy(before, dev->features_array);
        err = drv->validate(dev);
        if (err) goto err_fail;
        if (!virtio_features_equal(before, dev->features_array)) {
            err = dev->config->finalize_features(dev);
            if (err) goto err_fail;
        }
    }

    if (virtio_has_feature(dev, VIRTIO_F_VERSION_1)) {
        virtio_add_status(dev, VIRTIO_CONFIG_S_FEATURES_OK);
        if (!(dev->config->get_status(dev) & VIRTIO_CONFIG_S_FEATURES_OK)) {
            err = -ENODEV;
            goto err_fail;
        }
    }

    err = drv->probe(dev);
    if (err) goto err_fail;

    if (!(dev->config->get_status(dev) & VIRTIO_CONFIG_S_DRIVER_OK)) {
        virtio_device_ready(dev);
    }
    if (drv->scan) drv->scan(dev);
    virtio_config_driver_enable(dev);
    g_active_vdev = dev;
    return 0;

err_fail:
    virtio_add_status(dev, VIRTIO_CONFIG_S_FAILED);
    dev->dev.driver = NULL;
    return err;
}

void unregister_virtio_device(struct virtio_device *dev) {
    if (!dev) return;
    dev->config_core_enabled = false;
    if (dev->dev.driver) {
        struct virtio_driver *drv = drv_to_virtio(dev->dev.driver);
        if (drv && drv->remove) drv->remove(dev);
        dev->dev.driver = NULL;
    }
    if (g_active_vdev == dev) g_active_vdev = NULL;
    if (dev->dev.release) dev->dev.release(&dev->dev);
}

int __register_virtio_driver(struct virtio_driver *drv, struct module *owner) {
    (void)owner;
    if (!drv || g_num_virtio_drivers >= MAX_VIRTIO_DRIVERS) return -ENOMEM;
    g_virtio_drivers[g_num_virtio_drivers++] = drv;
    return 0;
}

void unregister_virtio_driver(struct virtio_driver *drv) {
    for (int i = 0; i < g_num_virtio_drivers; i++) {
        if (g_virtio_drivers[i] == drv) g_virtio_drivers[i] = NULL;
    }
}

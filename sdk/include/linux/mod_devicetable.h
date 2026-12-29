#ifndef UEFI_DRIVERS_LINUX_MOD_DEVICETABLE_H
#define UEFI_DRIVERS_LINUX_MOD_DEVICETABLE_H

#include "dde_linux_compat.h"

#define VIRTIO_DEV_ANY_ID 0xffffffff

struct virtio_device_id {
    __u32 device;
    __u32 vendor;
};

#endif /* UEFI_DRIVERS_LINUX_MOD_DEVICETABLE_H */

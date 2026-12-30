/* SPDX-License-Identifier: MIT OR Apache-2.0
 * UEFI EFI_BLOCK_IO_PROTOCOL / EFI_DISK_IO_PROTOCOL scanner and byte-addressed reader.
 */
#include "uefi_drivers.h"

static const EFI_GUID g_block_io_guid = EFI_BLOCK_IO_PROTOCOL_GUID;
static const EFI_GUID g_disk_io_guid  = EFI_DISK_IO_PROTOCOL_GUID;

size_t udrv_block_find(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle,
                       struct udrv_block_dev *out_devs, size_t max_devs)
{
    if (!bs || !out_devs || max_devs == 0) {
        return 0;
    }
    UINTN num_handles = 0;
    EFI_HANDLE *handles = NULL;
    if (EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_block_io_guid, NULL,
                                         &num_handles, &handles)) || !handles) {
        return 0;
    }

    size_t found = 0;
    for (UINTN i = 0; i < num_handles && found < max_devs; ++i) {
        void *bio_iface = NULL;
        if (EFI_ERROR(bs->OpenProtocol(handles[i], &g_block_io_guid, &bio_iface,
                                       image_handle, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL)) ||
            !bio_iface) {
            continue;
        }
        EFI_BLOCK_IO_PROTOCOL *bio = (EFI_BLOCK_IO_PROTOCOL *)bio_iface;
        if (!bio->Media || !bio->Media->MediaPresent || bio->Media->BlockSize == 0) {
            continue;
        }

        void *dio_iface = NULL;
        (void)bs->OpenProtocol(handles[i], &g_disk_io_guid, &dio_iface,
                               image_handle, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);

        struct udrv_block_dev *d = &out_devs[found++];
        memset(d, 0, sizeof(*d));
        d->handle = handles[i];
        d->block_io = bio;
        d->disk_io = (EFI_DISK_IO_PROTOCOL *)dio_iface;
        d->media_id = bio->Media->MediaId;
        d->block_size = bio->Media->BlockSize;
        d->io_align = bio->Media->IoAlign ? bio->Media->IoAlign : 1u;
        d->is_partition = bio->Media->LogicalPartition ? 1u : 0u;
        d->read_only = bio->Media->ReadOnly ? 1u : 0u;
        d->removable = bio->Media->RemovableMedia ? 1u : 0u;
        d->last_block = bio->Media->LastBlock;
        if (d->last_block < UINT64_MAX &&
            (d->last_block + 1ULL) <= (UINT64_MAX / (uint64_t)d->block_size)) {
            d->byte_size = (d->last_block + 1ULL) * (uint64_t)d->block_size;
        } else {
            d->byte_size = UINT64_MAX;
        }
    }

    bs->FreePool(handles);
    return found;
}

int32_t udrv_block_read(EFI_BOOT_SERVICES *bs, const struct udrv_block_dev *dev,
                        uint64_t byte_offset, void *buf, size_t len)
{
    if (!dev || !dev->block_io || !buf) {
        return -22; /* -EINVAL */
    }
    if (len == 0) {
        return 0;
    }
    if (byte_offset > dev->byte_size || (uint64_t)len > dev->byte_size - byte_offset) {
        return -5; /* -EIO */
    }

    if (dev->disk_io && dev->disk_io->ReadDisk) {
        EFI_STATUS rc = dev->disk_io->ReadDisk(dev->disk_io, dev->media_id,
                                               byte_offset, (UINTN)len, buf);
        return EFI_ERROR(rc) ? -5 : 0;
    }

    uint32_t bsz = dev->block_size;
    if (bsz == 0 || !bs || !dev->block_io->ReadBlocks) {
        return -22;
    }
    uint64_t start_lba = byte_offset / bsz;
    uint64_t end_lba = (byte_offset + (uint64_t)len - 1ULL) / bsz;
    uint64_t total_blocks = end_lba - start_lba + 1ULL;

    /* Fast path when offset, length, and buffer alignment all match BlockIo requirements. */
    uint32_t align = dev->io_align > 1u ? dev->io_align : 1u;
    if ((byte_offset % bsz) == 0 && (len % bsz) == 0 &&
        (((uintptr_t)buf) % align) == 0) {
        EFI_STATUS rc = dev->block_io->ReadBlocks(dev->block_io, dev->media_id,
                                                  start_lba, (UINTN)len, buf);
        return EFI_ERROR(rc) ? -5 : 0;
    }

    /* Aligned chunked bounce buffer (64 KiB or at least 1 block) for arbitrary offsets/lengths. */
    size_t chunk_bytes = 65536u;
    if (chunk_bytes < bsz) {
        chunk_bytes = bsz;
    }
    chunk_bytes = (chunk_bytes / bsz) * bsz;
    size_t extra_align = (align > 4096u || (4096u % align) != 0u) ? (size_t)align : 0u;
    if (extra_align > SIZE_MAX - chunk_bytes || chunk_bytes + extra_align > SIZE_MAX - 4095u) {
        return -12; /* -ENOMEM */
    }
    size_t pages = (chunk_bytes + extra_align + 4095u) / 4096u;
    EFI_PHYSICAL_ADDRESS tmp_addr = 0;
    if (EFI_ERROR(bs->AllocatePages(AllocateAnyPages, EfiBootServicesData,
                                    (UINTN)pages, &tmp_addr))) {
        return -12; /* -ENOMEM */
    }
    uint64_t aligned_addr = (uint64_t)tmp_addr;
    if (extra_align > 0u) {
        uint64_t rem_a = aligned_addr % (uint64_t)align;
        if (rem_a != 0ULL) {
            aligned_addr += (uint64_t)align - rem_a;
        }
    }
    uint8_t *tmp = (uint8_t *)(uintptr_t)aligned_addr;

    uint8_t *dst = (uint8_t *)buf;
    size_t rem = len;
    uint64_t cur_off = byte_offset;
    int32_t ret = 0;

    while (rem > 0) {
        uint64_t lba = cur_off / bsz;
        size_t in_blk = (size_t)(cur_off % bsz);
        uint64_t blocks_left = end_lba - lba + 1ULL;
        uint64_t max_blocks = chunk_bytes / bsz;
        uint64_t nblocks = blocks_left < max_blocks ? blocks_left : max_blocks;
        size_t read_bytes = (size_t)(nblocks * bsz);
        if (EFI_ERROR(dev->block_io->ReadBlocks(dev->block_io, dev->media_id,
                                                lba, (UINTN)read_bytes, tmp))) {
            ret = -5;
            break;
        }
        size_t avail = read_bytes - in_blk;
        size_t take = rem < avail ? rem : avail;
        memcpy(dst, tmp + in_blk, take);
        dst += take;
        cur_off += take;
        rem -= take;
        (void)total_blocks;
    }

    bs->FreePages(tmp_addr, (UINTN)pages);
    return ret;
}

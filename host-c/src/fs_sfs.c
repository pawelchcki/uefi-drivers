/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Optional read-only UEFI EFI_SIMPLE_FILE_SYSTEM_PROTOCOL + EFI_FILE_PROTOCOL
 * bridge over any mounted Linux filesystem (.udrv) handle.
 */
#include "uefi_drivers.h"

#define UDRV_SFS_MAX_PATH 1024u

#ifndef EFI_WARN_DELETE_FAILURE
#define EFI_WARN_DELETE_FAILURE 1ULL
#endif

static const EFI_GUID g_sfs_guid       = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static const EFI_GUID g_file_info_guid = EFI_FILE_INFO_GUID;
static const EFI_GUID g_fs_info_guid   = EFI_FILE_SYSTEM_INFO_GUID;

struct udrv_sfs_instance {
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL proto;
    EFI_BOOT_SERVICES              *bs;
    struct udrv_fs                 *fs;
    EFI_HANDLE                      handle;
    size_t                          open_files;
};

struct udrv_sfs_file {
    EFI_FILE_PROTOCOL        proto;
    struct udrv_sfs_instance *sfs;
    struct dde_fs_stat       stat;
    uint64_t                 pos;
    size_t                   dir_idx;
    char                     path[UDRV_SFS_MAX_PATH];
};

static size_t cstr_len(const char *s)
{
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static int guid_eq(const EFI_GUID *a, const EFI_GUID *b)
{
    return a && b && memcmp(a, b, sizeof(EFI_GUID)) == 0;
}

static void decode_utf8_char(const uint8_t **pp, uint32_t *out_cp)
{
    const uint8_t *p = *pp;
    uint8_t b0 = p[0];
    if (b0 < 0x80u) {
        *out_cp = b0;
        *pp = p + 1;
        return;
    }
    /* 2-byte UTF-8: 0xC2..0xDF (rejects overlong 0xC0..0xC1) */
    if (b0 >= 0xC2u && b0 <= 0xDFu && (p[1] & 0xC0u) == 0x80u) {
        *out_cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
        *pp = p + 2;
        return;
    }
    /* 3-byte UTF-8: reject overlong (< 0x800) and UTF-16 surrogates (0xD800..0xDFFF) */
    if ((b0 & 0xF0u) == 0xE0u &&
        (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) |
                      ((uint32_t)(p[1] & 0x3Fu) << 6) |
                      (uint32_t)(p[2] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
            *out_cp = cp;
            *pp = p + 3;
            return;
        }
        *out_cp = 0xFFFDu;
        *pp = p + 1;
        return;
    }
    /* 4-byte UTF-8: reject overlong (< 0x10000) and > 0x10FFFF; non-BMP maps to U+FFFD in UCS-2 */
    if (b0 >= 0xF0u && b0 <= 0xF4u &&
        (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) |
                      ((uint32_t)(p[1] & 0x3Fu) << 12) |
                      ((uint32_t)(p[2] & 0x3Fu) << 6) |
                      (uint32_t)(p[3] & 0x3Fu);
        if (cp >= 0x10000u && cp <= 0x10FFFFu) {
            *out_cp = 0xFFFDu;
            *pp = p + 4;
            return;
        }
        *out_cp = 0xFFFDu;
        *pp = p + 1;
        return;
    }
    *out_cp = 0xFFFDu;
    *pp = p + 1;
}

static size_t utf8_to_ucs2(const char *src, CHAR16 *dst, size_t max_chars)
{
    size_t out = 0;
    const uint8_t *p = (const uint8_t *)src;
    while (p && *p && out + 1u < max_chars) {
        uint32_t cp = 0;
        decode_utf8_char(&p, &cp);
        dst[out++] = (CHAR16)(cp <= 0xFFFFu ? cp : 0xFFFDu);
    }
    if (max_chars > 0) {
        dst[out] = 0;
    }
    return out;
}

static size_t utf8_ucs2_len(const char *src)
{
    size_t out = 0;
    const uint8_t *p = (const uint8_t *)src;
    while (p && *p) {
        uint32_t cp = 0;
        decode_utf8_char(&p, &cp);
        out++;
    }
    return out;
}

static int normalize_uefi_path(const char *base_dir, const CHAR16 *rel_u16,
                               char *out, size_t out_cap)
{
    char combined[UDRV_SFS_MAX_PATH];
    size_t pos = 0;

    if (!rel_u16 || rel_u16[0] == 0) {
        if (base_dir && base_dir[0]) {
            size_t blen = cstr_len(base_dir);
            if (blen >= out_cap) return -1;
            memcpy(out, base_dir, blen + 1u);
            return 0;
        }
        if (out_cap < 2u) return -1;
        out[0] = '/';
        out[1] = '\0';
        return 0;
    }

    int is_abs = (rel_u16[0] == (CHAR16)'\\' || rel_u16[0] == (CHAR16)'/');
    if (!is_abs && base_dir && base_dir[0]) {
        size_t blen = cstr_len(base_dir);
        if (blen + 2u >= sizeof(combined)) return -1;
        memcpy(combined, base_dir, blen);
        pos = blen;
        if (pos > 0 && combined[pos - 1u] != '/') {
            combined[pos++] = '/';
        }
    } else {
        combined[pos++] = '/';
    }

    for (size_t i = 0; rel_u16[i] != 0; ++i) {
        CHAR16 ch = rel_u16[i];
        if (ch == (CHAR16)'\\') {
            if (pos + 1u >= sizeof(combined)) return -1;
            combined[pos++] = '/';
        } else if (ch < 0x80u) {
            if (pos + 1u >= sizeof(combined)) return -1;
            combined[pos++] = (char)ch;
        } else if (ch < 0x800u) {
            if (pos + 2u >= sizeof(combined)) return -1;
            combined[pos++] = (char)(0xC0u | (ch >> 6));
            combined[pos++] = (char)(0x80u | (ch & 0x3Fu));
        } else if (ch >= 0xD800u && ch <= 0xDFFFu) {
            return -1; /* Reject unpaired UTF-16 surrogates */
        } else {
            if (pos + 3u >= sizeof(combined)) return -1;
            combined[pos++] = (char)(0xE0u | (ch >> 12));
            combined[pos++] = (char)(0x80u | ((ch >> 6) & 0x3Fu));
            combined[pos++] = (char)(0x80u | (ch & 0x3Fu));
        }
    }
    combined[pos] = '\0';

    /* Collapse '//', '.', and '..' segments into canonical POSIX path. */
    size_t seg_starts[64];
    size_t seg_lens[64];
    size_t depth = 0;
    size_t i = 0;
    while (combined[i]) {
        while (combined[i] == '/') i++;
        if (!combined[i]) break;
        size_t s = i;
        while (combined[i] && combined[i] != '/') i++;
        size_t slen = i - s;
        if (slen == 1u && combined[s] == '.') {
            continue;
        }
        if (slen == 2u && combined[s] == '.' && combined[s + 1u] == '.') {
            if (depth > 0) depth--;
            continue;
        }
        if (depth >= 64u) return -1;
        seg_starts[depth] = s;
        seg_lens[depth] = slen;
        depth++;
    }

    if (depth == 0) {
        if (out_cap < 2u) return -1;
        out[0] = '/';
        out[1] = '\0';
        return 0;
    }

    size_t opos = 0;
    for (size_t d = 0; d < depth; ++d) {
        if (opos + 1u + seg_lens[d] >= out_cap) return -1;
        out[opos++] = '/';
        memcpy(out + opos, combined + seg_starts[d], seg_lens[d]);
        opos += seg_lens[d];
    }
    out[opos] = '\0';
    return 0;
}

static const char *path_basename(const char *path)
{
    if (!path || !path[0] || (path[0] == '/' && path[1] == '\0')) {
        return "";
    }
    const char *last = path;
    for (const char *p = path; *p; ++p) {
        if (*p == '/' && p[1] != '\0') {
            last = p + 1;
        }
    }
    return last;
}

static EFI_STATUS fill_efi_file_info(const char *name, uint64_t size, uint32_t type,
                                     UINTN *buf_size, void *buf)
{
    size_t nlen = utf8_ucs2_len(name);
    UINTN needed = (UINTN)(offsetof(EFI_FILE_INFO, FileName) + (nlen + 1u) * sizeof(CHAR16));
    if (*buf_size < needed) {
        *buf_size = needed;
        return EFI_BUFFER_TOO_SMALL;
    }
    if (!buf) {
        return EFI_INVALID_PARAMETER;
    }
    EFI_FILE_INFO *info = (EFI_FILE_INFO *)buf;
    memset(info, 0, needed);
    info->Size = needed;
    info->FileSize = (type == DDE_FS_TYPE_DIR) ? 0ULL : size;
    info->PhysicalSize = info->FileSize;
    info->Attribute = EFI_FILE_READ_ONLY | ((type == DDE_FS_TYPE_DIR) ? EFI_FILE_DIRECTORY : 0ULL);
    utf8_to_ucs2(name, info->FileName, nlen + 1u);
    *buf_size = needed;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_open(EFI_FILE_PROTOCOL *This, EFI_FILE_PROTOCOL **NewHandle,
                                       const CHAR16 *FileName, uint64_t OpenMode,
                                       uint64_t Attributes);
static EFI_STATUS EFIAPI sfs_file_close(EFI_FILE_PROTOCOL *This);
static EFI_STATUS EFIAPI sfs_file_delete(EFI_FILE_PROTOCOL *This);
static EFI_STATUS EFIAPI sfs_file_read(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
static EFI_STATUS EFIAPI sfs_file_write(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
static EFI_STATUS EFIAPI sfs_file_get_pos(EFI_FILE_PROTOCOL *This, uint64_t *Position);
static EFI_STATUS EFIAPI sfs_file_set_pos(EFI_FILE_PROTOCOL *This, uint64_t Position);
static EFI_STATUS EFIAPI sfs_file_get_info(EFI_FILE_PROTOCOL *This, const EFI_GUID *InfoType,
                                           UINTN *BufferSize, void *Buffer);
static EFI_STATUS EFIAPI sfs_file_set_info(EFI_FILE_PROTOCOL *This, const EFI_GUID *InfoType,
                                           UINTN BufferSize, void *Buffer);
static EFI_STATUS EFIAPI sfs_file_flush(EFI_FILE_PROTOCOL *This);

static struct udrv_sfs_file *alloc_sfs_file(struct udrv_sfs_instance *sfs,
                                            const char *path,
                                            const struct dde_fs_stat *st)
{
    void *mem = NULL;
    if (EFI_ERROR(sfs->bs->AllocatePool(EfiBootServicesData, sizeof(struct udrv_sfs_file), &mem)) ||
        !mem) {
        return NULL;
    }
    struct udrv_sfs_file *f = (struct udrv_sfs_file *)mem;
    memset(f, 0, sizeof(*f));
    f->proto.Revision    = EFI_FILE_PROTOCOL_REVISION;
    f->proto.Open        = sfs_file_open;
    f->proto.Close       = sfs_file_close;
    f->proto.Delete      = sfs_file_delete;
    f->proto.Read        = sfs_file_read;
    f->proto.Write       = sfs_file_write;
    f->proto.GetPosition = sfs_file_get_pos;
    f->proto.SetPosition = sfs_file_set_pos;
    f->proto.GetInfo     = sfs_file_get_info;
    f->proto.SetInfo     = sfs_file_set_info;
    f->proto.Flush       = sfs_file_flush;
    f->sfs  = sfs;
    f->stat = *st;
    sfs->open_files++;
    size_t plen = cstr_len(path);
    if (plen >= sizeof(f->path)) plen = sizeof(f->path) - 1u;
    memcpy(f->path, path, plen);
    f->path[plen] = '\0';
    return f;
}

static EFI_STATUS EFIAPI sfs_file_open(EFI_FILE_PROTOCOL *This, EFI_FILE_PROTOCOL **NewHandle,
                                       const CHAR16 *FileName, uint64_t OpenMode,
                                       uint64_t Attributes)
{
    (void)Attributes;
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (!self || !self->sfs || !NewHandle || !FileName) {
        return EFI_INVALID_PARAMETER;
    }
    if (!(OpenMode & EFI_FILE_MODE_READ) ||
        (OpenMode & ~(EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE))) {
        return EFI_INVALID_PARAMETER;
    }
    if (OpenMode & (EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE)) {
        return EFI_WRITE_PROTECTED;
    }
    int is_abs = (FileName[0] == (CHAR16)'\\' || FileName[0] == (CHAR16)'/');
    if (self->stat.type != DDE_FS_TYPE_DIR && !is_abs) {
        return EFI_INVALID_PARAMETER;
    }
    char target[UDRV_SFS_MAX_PATH];
    const char *base = (self->stat.type == DDE_FS_TYPE_DIR) ? self->path : "/";
    if (normalize_uefi_path(base, FileName, target, sizeof(target)) != 0) {
        return EFI_INVALID_PARAMETER;
    }
    struct dde_fs_stat st;
    int32_t rc = udrv_fs_stat(self->sfs->fs, target, &st);
    if (rc != 0) {
        return (rc == -2 || rc == -20) ? EFI_NOT_FOUND : EFI_DEVICE_ERROR;
    }
    struct udrv_sfs_file *nf = alloc_sfs_file(self->sfs, target, &st);
    if (!nf) {
        return EFI_OUT_OF_RESOURCES;
    }
    *NewHandle = &nf->proto;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_close(EFI_FILE_PROTOCOL *This)
{
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (self && self->sfs) {
        if (self->sfs->open_files > 0) {
            self->sfs->open_files--;
        }
        if (self->sfs->bs) {
            self->sfs->bs->FreePool(self);
        }
    }
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_delete(EFI_FILE_PROTOCOL *This)
{
    (void)sfs_file_close(This);
    return EFI_WARN_DELETE_FAILURE;
}

static EFI_STATUS EFIAPI sfs_file_read(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer)
{
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (!self || !self->sfs || !BufferSize) {
        return EFI_INVALID_PARAMETER;
    }
    if (self->stat.type == DDE_FS_TYPE_DIR) {
        struct dde_fs_dirent ent;
        int32_t n = udrv_fs_readdir(self->sfs->fs, self->path, &ent, 1u, self->dir_idx);
        if (n < 0) {
            return EFI_DEVICE_ERROR;
        }
        if (n == 0) {
            *BufferSize = 0;
            return EFI_SUCCESS;
        }
        uint64_t fsize = ent.size;
        uint32_t ftype = ent.type;
        if (ftype == DDE_FS_TYPE_LNK) {
            char child_path[UDRV_SFS_MAX_PATH];
            size_t plen = cstr_len(self->path);
            size_t nlen = cstr_len(ent.name);
            int need_slash = (plen == 0 || self->path[plen - 1u] != '/') ? 1 : 0;
            if (plen + (size_t)need_slash + nlen < sizeof(child_path)) {
                memcpy(child_path, self->path, plen);
                if (need_slash) child_path[plen] = '/';
                memcpy(child_path + plen + (size_t)need_slash, ent.name, nlen + 1u);
                struct dde_fs_stat target_st;
                if (udrv_fs_stat(self->sfs->fs, child_path, &target_st) == 0) {
                    fsize = target_st.size;
                    ftype = target_st.type;
                }
            }
        }
        EFI_STATUS rc = fill_efi_file_info(ent.name, fsize, ftype, BufferSize, Buffer);
        if (!EFI_ERROR(rc)) {
            self->dir_idx++;
        }
        return rc;
    }

    if (*BufferSize == 0 || self->pos >= self->stat.size) {
        *BufferSize = 0;
        return EFI_SUCCESS;
    }
    if (!Buffer) {
        return EFI_INVALID_PARAMETER;
    }
    int64_t got = udrv_fs_read(self->sfs->fs, self->path, self->pos, Buffer, (size_t)*BufferSize);
    if (got < 0) {
        return EFI_DEVICE_ERROR;
    }
    self->pos += (uint64_t)got;
    *BufferSize = (UINTN)got;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_write(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer)
{
    (void)This; (void)BufferSize; (void)Buffer;
    return EFI_WRITE_PROTECTED;
}

static EFI_STATUS EFIAPI sfs_file_get_pos(EFI_FILE_PROTOCOL *This, uint64_t *Position)
{
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (!self || !Position) {
        return EFI_INVALID_PARAMETER;
    }
    if (self->stat.type == DDE_FS_TYPE_DIR) {
        return EFI_UNSUPPORTED;
    }
    *Position = self->pos;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_set_pos(EFI_FILE_PROTOCOL *This, uint64_t Position)
{
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (!self) {
        return EFI_INVALID_PARAMETER;
    }
    if (self->stat.type == DDE_FS_TYPE_DIR) {
        if (Position != 0ULL) {
            return EFI_UNSUPPORTED;
        }
        self->dir_idx = 0;
        return EFI_SUCCESS;
    }
    self->pos = (Position == 0xFFFFFFFFFFFFFFFFULL) ? self->stat.size : Position;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI sfs_file_get_info(EFI_FILE_PROTOCOL *This, const EFI_GUID *InfoType,
                                           UINTN *BufferSize, void *Buffer)
{
    struct udrv_sfs_file *self = (struct udrv_sfs_file *)This;
    if (!self || !self->sfs || !InfoType || !BufferSize) {
        return EFI_INVALID_PARAMETER;
    }
    if (guid_eq(InfoType, &g_file_info_guid)) {
        return fill_efi_file_info(path_basename(self->path), self->stat.size, self->stat.type,
                                  BufferSize, Buffer);
    }
    if (guid_eq(InfoType, &g_fs_info_guid)) {
        const char *label = udrv_fs_name(self->sfs->fs);
        if (!label) label = "linux";
        size_t llen = utf8_ucs2_len(label);
        UINTN needed = (UINTN)(offsetof(EFI_FILE_SYSTEM_INFO, VolumeLabel) +
                               (llen + 1u) * sizeof(CHAR16));
        if (*BufferSize < needed) {
            *BufferSize = needed;
            return EFI_BUFFER_TOO_SMALL;
        }
        if (!Buffer) {
            return EFI_INVALID_PARAMETER;
        }
        EFI_FILE_SYSTEM_INFO *fsi = (EFI_FILE_SYSTEM_INFO *)Buffer;
        memset(fsi, 0, needed);
        fsi->Size = needed;
        fsi->ReadOnly = 1;
        fsi->VolumeSize = udrv_fs_byte_size(self->sfs->fs);
        fsi->FreeSpace = 0;
        fsi->BlockSize = udrv_fs_block_size(self->sfs->fs);
        utf8_to_ucs2(label, fsi->VolumeLabel, llen + 1u);
        *BufferSize = needed;
        return EFI_SUCCESS;
    }
    return EFI_UNSUPPORTED;
}

static EFI_STATUS EFIAPI sfs_file_set_info(EFI_FILE_PROTOCOL *This, const EFI_GUID *InfoType,
                                           UINTN BufferSize, void *Buffer)
{
    (void)This; (void)InfoType; (void)BufferSize; (void)Buffer;
    return EFI_WRITE_PROTECTED;
}

static EFI_STATUS EFIAPI sfs_file_flush(EFI_FILE_PROTOCOL *This)
{
    (void)This;
    return EFI_WRITE_PROTECTED;
}

static EFI_STATUS EFIAPI sfs_open_volume(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *This,
                                         EFI_FILE_PROTOCOL **Root)
{
    struct udrv_sfs_instance *sfs = (struct udrv_sfs_instance *)This;
    if (!sfs || !Root) {
        return EFI_INVALID_PARAMETER;
    }
    struct dde_fs_stat st;
    int32_t rc = udrv_fs_stat(sfs->fs, "/", &st);
    if (rc != 0) {
        return EFI_VOLUME_CORRUPTED;
    }
    struct udrv_sfs_file *root = alloc_sfs_file(sfs, "/", &st);
    if (!root) {
        return EFI_OUT_OF_RESOURCES;
    }
    *Root = &root->proto;
    return EFI_SUCCESS;
}

int32_t udrv_sfs_install_internal(EFI_BOOT_SERVICES *bs, struct udrv_fs *fs,
                                  EFI_HANDLE *inout_handle, void **out_instance)
{
    if (!bs || !fs || !inout_handle || !out_instance || !bs->InstallProtocolInterface) {
        return -22;
    }
    void *mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, sizeof(struct udrv_sfs_instance), &mem)) ||
        !mem) {
        return -12;
    }
    struct udrv_sfs_instance *inst = (struct udrv_sfs_instance *)mem;
    memset(inst, 0, sizeof(*inst));
    inst->proto.Revision   = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_REVISION;
    inst->proto.OpenVolume = sfs_open_volume;
    inst->bs = bs;
    inst->fs = fs;
    inst->handle = *inout_handle;

    EFI_STATUS rc = bs->InstallProtocolInterface(&inst->handle, &g_sfs_guid,
                                                 EFI_NATIVE_INTERFACE, &inst->proto);
    if (EFI_ERROR(rc)) {
        bs->FreePool(inst);
        return -5;
    }
    *inout_handle = inst->handle;
    *out_instance = inst;
    return 0;
}

int32_t udrv_sfs_uninstall_internal(void *instance)
{
    struct udrv_sfs_instance *inst = (struct udrv_sfs_instance *)instance;
    if (!inst) {
        return 0;
    }
    if (inst->open_files > 0) {
        return -16; /* -EBUSY: file handles opened from this SFS instance are still live */
    }
    if (inst->bs && inst->bs->UninstallProtocolInterface && inst->handle) {
        EFI_STATUS rc = inst->bs->UninstallProtocolInterface(inst->handle, &g_sfs_guid, &inst->proto);
        if (EFI_ERROR(rc)) {
            return -16; /* -EBUSY: keep protocol instance live while in use */
        }
    }
    if (inst->bs) {
        inst->bs->FreePool(inst);
    }
    return 0;
}

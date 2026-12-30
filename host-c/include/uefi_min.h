/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Minimal self-contained UEFI 2.x x86_64 C11 definitions (zero libc / zero GNU-EFI).
 * All UEFI protocol callbacks use EFIAPI (__attribute__((ms_abi))).
 */
#ifndef UEFI_MIN_H
#define UEFI_MIN_H

#include <stddef.h>
#include <stdint.h>

#define EFIAPI __attribute__((ms_abi))

typedef uint8_t  BOOLEAN;
typedef uint16_t CHAR16;
typedef uint64_t UINTN;
typedef int64_t  INTN;
typedef UINTN    EFI_STATUS;
typedef void    *EFI_HANDLE;
typedef void    *EFI_EVENT;
typedef uint64_t EFI_PHYSICAL_ADDRESS;

#define EFI_SUCCESS           0ULL
#define EFI_ERR(n)            (0x8000000000000000ULL | (UINTN)(n))
#define EFI_ERROR(status)     (((INTN)(status)) < 0)
#define EFI_LOAD_ERROR        EFI_ERR(1)
#define EFI_INVALID_PARAMETER EFI_ERR(2)
#define EFI_UNSUPPORTED       EFI_ERR(3)
#define EFI_BUFFER_TOO_SMALL  EFI_ERR(5)
#define EFI_NOT_READY         EFI_ERR(6)
#define EFI_DEVICE_ERROR      EFI_ERR(7)
#define EFI_WRITE_PROTECTED   EFI_ERR(8)
#define EFI_OUT_OF_RESOURCES  EFI_ERR(9)
#define EFI_VOLUME_CORRUPTED  EFI_ERR(10)
#define EFI_NO_MEDIA          EFI_ERR(12)
#define EFI_NOT_FOUND         EFI_ERR(14)
#define EFI_ACCESS_DENIED     EFI_ERR(15)

typedef struct {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} EFI_GUID;

typedef struct {
    uint64_t Signature;
    uint32_t Revision;
    uint32_t HeaderSize;
    uint32_t CRC32;
    uint32_t Reserved;
} EFI_TABLE_HEADER;

typedef struct {
    uint16_t Year;
    uint8_t  Month, Day, Hour, Minute, Second, Pad1;
    uint32_t Nanosecond;
    int16_t  TimeZone;
    uint8_t  Daylight, Pad2;
} EFI_TIME;

typedef enum {
    AllocateAnyPages = 0,
    AllocateMaxAddress = 1,
    AllocateAddress = 2
} EFI_ALLOCATE_TYPE;

typedef enum {
    EfiReservedMemoryType = 0,
    EfiLoaderCode = 1,
    EfiLoaderData = 2,
    EfiBootServicesCode = 3,
    EfiBootServicesData = 4
} EFI_MEMORY_TYPE;

typedef enum {
    AllHandles = 0,
    ByRegisterNotify = 1,
    ByProtocol = 2
} EFI_LOCATE_SEARCH_TYPE;

typedef enum {
    EfiResetCold = 0,
    EfiResetWarm = 1,
    EfiResetShutdown = 2
} EFI_RESET_TYPE;

typedef enum {
    EFI_NATIVE_INTERFACE = 0
} EFI_INTERFACE_TYPE;

#define EFI_OPEN_PROTOCOL_GET_PROTOCOL 0x00000002u
#define EFI_OPEN_PROTOCOL_EXCLUSIVE    0x00000020u

typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;
typedef struct _EFI_BOOT_SERVICES EFI_BOOT_SERVICES;
typedef struct _EFI_RUNTIME_SERVICES EFI_RUNTIME_SERVICES;
typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *OutputString)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, const CHAR16 *String);
    void *_rsv[8];
};

struct _EFI_RUNTIME_SERVICES {
    EFI_TABLE_HEADER Hdr;
    void *_rsv0[10];
    void (EFIAPI *ResetSystem)(EFI_RESET_TYPE ResetType, EFI_STATUS ResetStatus,
                               UINTN DataSize, void *ResetData);
    void *_rsv1[3];
};

struct _EFI_BOOT_SERVICES {
    EFI_TABLE_HEADER Hdr;
    void *_rsv_tpl[2];
    EFI_STATUS (EFIAPI *AllocatePages)(EFI_ALLOCATE_TYPE Type, EFI_MEMORY_TYPE MemoryType,
                                       UINTN Pages, EFI_PHYSICAL_ADDRESS *Memory);
    EFI_STATUS (EFIAPI *FreePages)(EFI_PHYSICAL_ADDRESS Memory, UINTN Pages);
    void *_rsv_mmap;
    EFI_STATUS (EFIAPI *AllocatePool)(EFI_MEMORY_TYPE PoolType, UINTN Size, void **Buffer);
    EFI_STATUS (EFIAPI *FreePool)(void *Buffer);
    void *_rsv_evt[6];
    EFI_STATUS (EFIAPI *InstallProtocolInterface)(EFI_HANDLE *Handle,
                                                  const EFI_GUID *Protocol,
                                                  EFI_INTERFACE_TYPE InterfaceType,
                                                  void *Interface);
    void *_rsv_reinstall;
    EFI_STATUS (EFIAPI *UninstallProtocolInterface)(EFI_HANDLE Handle,
                                                    const EFI_GUID *Protocol,
                                                    void *Interface);
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                        void **Interface);
    void *_rsv_proto1[5];
    void *_rsv_img[5];
    void *_rsv_mono;
    EFI_STATUS (EFIAPI *Stall)(UINTN Microseconds);
    EFI_STATUS (EFIAPI *SetWatchdogTimer)(UINTN Timeout, uint64_t WatchdogCode,
                                          UINTN DataSize, CHAR16 *WatchdogData);
    void *_rsv_conn;
    EFI_STATUS (EFIAPI *DisconnectController)(EFI_HANDLE ControllerHandle,
                                              EFI_HANDLE DriverImageHandle,
                                              EFI_HANDLE ChildHandle);
    EFI_STATUS (EFIAPI *OpenProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                      void **Interface, EFI_HANDLE AgentHandle,
                                      EFI_HANDLE ControllerHandle, uint32_t Attributes);
    EFI_STATUS (EFIAPI *CloseProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                       EFI_HANDLE AgentHandle, EFI_HANDLE ControllerHandle);
    void *_rsv_openinfo;
    void *_rsv_pph;
    EFI_STATUS (EFIAPI *LocateHandleBuffer)(EFI_LOCATE_SEARCH_TYPE SearchType,
                                            const EFI_GUID *Protocol, void *SearchKey,
                                            UINTN *NoHandles, EFI_HANDLE **Buffer);
    EFI_STATUS (EFIAPI *LocateProtocol)(const EFI_GUID *Protocol, void *Registration,
                                        void **Interface);
    void *_rsv_tail[3];
    void (EFIAPI *CopyMem)(void *Destination, const void *Source, UINTN Length);
    void (EFIAPI *SetMem)(void *Buffer, UINTN Size, uint8_t Value);
    void *_rsv_evtex;
};

struct _EFI_SYSTEM_TABLE {
    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    uint32_t FirmwareRevision;
    EFI_HANDLE ConsoleInHandle;
    void *ConIn;
    EFI_HANDLE ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE StandardErrorHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    EFI_RUNTIME_SERVICES *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
    UINTN NumberOfTableEntries;
    void *ConfigurationTable;
};

/* EFI_LOADED_IMAGE_PROTOCOL */
#define EFI_LOADED_IMAGE_PROTOCOL_GUID \
    { 0x5B1B31A1u, 0x9562u, 0x11d2u, { 0x8Eu, 0x3Fu, 0x00u, 0xA0u, 0xC9u, 0x69u, 0x72u, 0x3Bu } }

typedef struct {
    uint32_t Revision;
    EFI_HANDLE ParentHandle;
    EFI_SYSTEM_TABLE *SystemTable;
    EFI_HANDLE DeviceHandle;
    void *_rsv0[2];
    uint32_t LoadOptionsSize;
    void *LoadOptions;
    void *ImageBase;
    uint64_t ImageSize;
    EFI_MEMORY_TYPE ImageCodeType;
    EFI_MEMORY_TYPE ImageDataType;
    void *_rsv_unload;
} EFI_LOADED_IMAGE_PROTOCOL;

/* EFI_FILE_PROTOCOL & EFI_SIMPLE_FILE_SYSTEM_PROTOCOL */
#define EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID \
    { 0x0964e5b22u, 0x6459u, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }
#define EFI_FILE_INFO_GUID \
    { 0x09576e92u, 0x6d3fu, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }
#define EFI_FILE_SYSTEM_INFO_GUID \
    { 0x09576e93u, 0x6d3fu, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }

#define EFI_FILE_MODE_READ   0x0000000000000001ULL
#define EFI_FILE_MODE_WRITE  0x0000000000000002ULL
#define EFI_FILE_MODE_CREATE 0x8000000000000000ULL

#define EFI_FILE_READ_ONLY   0x0000000000000001ULL
#define EFI_FILE_DIRECTORY   0x0000000000000010ULL

#define EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_REVISION 0x00010000ULL
#define EFI_FILE_PROTOCOL_REVISION               0x00010000ULL

typedef struct _EFI_FILE_PROTOCOL EFI_FILE_PROTOCOL;
struct _EFI_FILE_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *Open)(EFI_FILE_PROTOCOL *This, EFI_FILE_PROTOCOL **NewHandle,
                              const CHAR16 *FileName, uint64_t OpenMode, uint64_t Attributes);
    EFI_STATUS (EFIAPI *Close)(EFI_FILE_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Delete)(EFI_FILE_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Read)(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *Write)(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *GetPosition)(EFI_FILE_PROTOCOL *This, uint64_t *Position);
    EFI_STATUS (EFIAPI *SetPosition)(EFI_FILE_PROTOCOL *This, uint64_t Position);
    EFI_STATUS (EFIAPI *GetInfo)(EFI_FILE_PROTOCOL *This, const EFI_GUID *InformationType,
                                 UINTN *BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *SetInfo)(EFI_FILE_PROTOCOL *This, const EFI_GUID *InformationType,
                                 UINTN BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *Flush)(EFI_FILE_PROTOCOL *This);
};

typedef struct {
    uint64_t Size, FileSize, PhysicalSize;
    EFI_TIME CreateTime, LastAccessTime, ModificationTime;
    uint64_t Attribute;
    CHAR16   FileName[1];
} EFI_FILE_INFO;

typedef struct {
    uint64_t Size;
    BOOLEAN  ReadOnly;
    uint64_t VolumeSize;
    uint64_t FreeSpace;
    uint32_t BlockSize;
    CHAR16   VolumeLabel[1];
} EFI_FILE_SYSTEM_INFO;

typedef struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;
struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *OpenVolume)(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *This,
                                    EFI_FILE_PROTOCOL **Root);
};

/* EFI_BLOCK_IO_PROTOCOL & EFI_DISK_IO_PROTOCOL */
#define EFI_BLOCK_IO_PROTOCOL_GUID \
    { 0x964e5b21u, 0x6459u, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }
#define EFI_DISK_IO_PROTOCOL_GUID \
    { 0xce345171u, 0xba0bu, 0x11d2u, { 0x8eu, 0x4fu, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }

typedef struct {
    uint32_t MediaId;
    BOOLEAN  RemovableMedia;
    BOOLEAN  MediaPresent;
    BOOLEAN  LogicalPartition;
    BOOLEAN  ReadOnly;
    BOOLEAN  WriteCaching;
    uint32_t BlockSize;
    uint32_t IoAlign;
    uint64_t LastBlock;
} EFI_BLOCK_IO_MEDIA;

typedef struct _EFI_BLOCK_IO_PROTOCOL EFI_BLOCK_IO_PROTOCOL;
struct _EFI_BLOCK_IO_PROTOCOL {
    uint64_t            Revision;
    EFI_BLOCK_IO_MEDIA *Media;
    EFI_STATUS (EFIAPI *Reset)(EFI_BLOCK_IO_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *ReadBlocks)(EFI_BLOCK_IO_PROTOCOL *This, uint32_t MediaId,
                                    uint64_t LBA, UINTN BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *WriteBlocks)(EFI_BLOCK_IO_PROTOCOL *This, uint32_t MediaId,
                                     uint64_t LBA, UINTN BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *FlushBlocks)(EFI_BLOCK_IO_PROTOCOL *This);
};

typedef struct _EFI_DISK_IO_PROTOCOL EFI_DISK_IO_PROTOCOL;
struct _EFI_DISK_IO_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *ReadDisk)(EFI_DISK_IO_PROTOCOL *This, uint32_t MediaId,
                                  uint64_t Offset, UINTN BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *WriteDisk)(EFI_DISK_IO_PROTOCOL *This, uint32_t MediaId,
                                   uint64_t Offset, UINTN BufferSize, void *Buffer);
};

/* EFI_PCI_IO_PROTOCOL */
#define EFI_PCI_IO_PROTOCOL_GUID \
    { 0x4cf5b200u, 0x68b8u, 0x4ca5u, { 0x9eu, 0xecu, 0xb2u, 0x3eu, 0x3fu, 0x50u, 0x02u, 0x9au } }

typedef enum {
    EfiPciIoWidthUint8 = 0,
    EfiPciIoWidthUint16 = 1,
    EfiPciIoWidthUint32 = 2,
    EfiPciIoWidthUint64 = 3
} EFI_PCI_IO_PROTOCOL_WIDTH;

typedef enum {
    EfiPciIoAttributeOperationGet = 0,
    EfiPciIoAttributeOperationSet = 1,
    EfiPciIoAttributeOperationEnable = 2,
    EfiPciIoAttributeOperationDisable = 3,
    EfiPciIoAttributeOperationSupported = 4
} EFI_PCI_IO_PROTOCOL_ATTRIBUTE_OPERATION;

#define EFI_PCI_IO_ATTRIBUTE_MEMORY     0x0002ULL
#define EFI_PCI_IO_ATTRIBUTE_IO         0x0004ULL
#define EFI_PCI_IO_ATTRIBUTE_BUS_MASTER 0x0010ULL

typedef struct _EFI_PCI_IO_PROTOCOL EFI_PCI_IO_PROTOCOL;

typedef struct {
    EFI_STATUS (EFIAPI *Read)(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_WIDTH Width,
                              uint32_t Offset, UINTN Count, void *Buffer);
    EFI_STATUS (EFIAPI *Write)(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_WIDTH Width,
                               uint32_t Offset, UINTN Count, void *Buffer);
} EFI_PCI_IO_PROTOCOL_CONFIG_ACCESS;

typedef enum {
    EfiPciIoOperationBusMasterRead = 0,
    EfiPciIoOperationBusMasterWrite = 1,
    EfiPciIoOperationBusMasterCommonBuffer = 2,
    EfiPciIoOperationMaximum = 3
} EFI_PCI_IO_PROTOCOL_OPERATION;

struct _EFI_PCI_IO_PROTOCOL {
    void *_rsv0[6];
    EFI_PCI_IO_PROTOCOL_CONFIG_ACCESS Pci;
    void *CopyMem;
    EFI_STATUS (EFIAPI *Map)(EFI_PCI_IO_PROTOCOL *This,
                             EFI_PCI_IO_PROTOCOL_OPERATION Operation,
                             void *HostAddress, UINTN *NumberOfBytes,
                             EFI_PHYSICAL_ADDRESS *DeviceAddress,
                             void **Mapping);
    EFI_STATUS (EFIAPI *Unmap)(EFI_PCI_IO_PROTOCOL *This, void *Mapping);
    EFI_STATUS (EFIAPI *AllocateBuffer)(EFI_PCI_IO_PROTOCOL *This,
                                        EFI_ALLOCATE_TYPE Type,
                                        EFI_MEMORY_TYPE MemoryType,
                                        UINTN Pages, void **HostAddress,
                                        uint64_t Attributes);
    EFI_STATUS (EFIAPI *FreeBuffer)(EFI_PCI_IO_PROTOCOL *This,
                                    UINTN Pages, void *HostAddress);
    EFI_STATUS (EFIAPI *Flush)(EFI_PCI_IO_PROTOCOL *This);
    EFI_STATUS (EFIAPI *GetLocation)(EFI_PCI_IO_PROTOCOL *This,
                                     UINTN *SegmentNumber, UINTN *BusNumber,
                                     UINTN *DeviceNumber, UINTN *FunctionNumber);
    EFI_STATUS (EFIAPI *Attributes)(EFI_PCI_IO_PROTOCOL *This,
                                    EFI_PCI_IO_PROTOCOL_ATTRIBUTE_OPERATION Operation,
                                    uint64_t Attributes, uint64_t *Result);
    EFI_STATUS (EFIAPI *GetBarAttributes)(EFI_PCI_IO_PROTOCOL *This,
                                          uint8_t BarIndex,
                                          uint64_t *Supports,
                                          void **Resources);
    void *_rsv2[3];
};

/* EFI_SIMPLE_NETWORK_PROTOCOL */
#define EFI_SIMPLE_NETWORK_PROTOCOL_GUID \
    { 0xA19832B9u, 0xAC25u, 0x11D3u, { 0x9Au, 0x2Du, 0x00u, 0x90u, 0x27u, 0x3Fu, 0xC1u, 0x4Du } }

#define EFI_SIMPLE_NETWORK_RECEIVE_UNICAST     0x01u
#define EFI_SIMPLE_NETWORK_RECEIVE_BROADCAST   0x04u

typedef struct { uint8_t Addr[32]; } EFI_MAC_ADDRESS;

typedef struct {
    uint32_t        State;
    uint32_t        _rsv0[9];
    EFI_MAC_ADDRESS _rsv_mc[16];
    EFI_MAC_ADDRESS CurrentAddress;
    EFI_MAC_ADDRESS BroadcastAddress;
    EFI_MAC_ADDRESS PermanentAddress;
    uint8_t         IfType;
    BOOLEAN         MacAddressChangeable;
    BOOLEAN         MultipleTxSupported;
    BOOLEAN         MediaPresentSupported;
    BOOLEAN         MediaPresent;
} EFI_SIMPLE_NETWORK_MODE;

typedef struct _EFI_SIMPLE_NETWORK_PROTOCOL EFI_SIMPLE_NETWORK_PROTOCOL;
struct _EFI_SIMPLE_NETWORK_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *Start)(EFI_SIMPLE_NETWORK_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Stop)(EFI_SIMPLE_NETWORK_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Initialize)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                    UINTN ExtraRxBufferSize, UINTN ExtraTxBufferSize);
    void *_rsv_rs[2];
    EFI_STATUS (EFIAPI *ReceiveFilters)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                        uint32_t Enable, uint32_t Disable,
                                        BOOLEAN ResetMCastFilter,
                                        UINTN MCastFilterCnt, EFI_MAC_ADDRESS *MCastFilter);
    void *_rsv_mid[4];
    EFI_STATUS (EFIAPI *GetStatus)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                   uint32_t *InterruptStatus, void **TxBuf);
    EFI_STATUS (EFIAPI *Transmit)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                  UINTN HeaderSize, UINTN BufferSize, void *Buffer,
                                  EFI_MAC_ADDRESS *SrcAddr, EFI_MAC_ADDRESS *DestAddr,
                                  uint16_t *Protocol);
    EFI_STATUS (EFIAPI *Receive)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                 UINTN *HeaderSize, UINTN *BufferSize, void *Buffer,
                                 EFI_MAC_ADDRESS *SrcAddr, EFI_MAC_ADDRESS *DestAddr,
                                 uint16_t *Protocol);
    EFI_EVENT WaitForPacket;
    EFI_SIMPLE_NETWORK_MODE *Mode;
};

/* Compile-time ABI offset checks against UEFI 2.x x86_64 spec */
_Static_assert(sizeof(EFI_GUID) == 16 && sizeof(EFI_TABLE_HEADER) == 24 && sizeof(EFI_TIME) == 16, "UEFI base sizes");
_Static_assert(offsetof(EFI_RUNTIME_SERVICES, ResetSystem) == 104, "RS.ResetSystem");
_Static_assert(offsetof(EFI_BOOT_SERVICES, AllocatePages) == 40 && offsetof(EFI_BOOT_SERVICES, AllocatePool) == 64, "BS.Alloc");
_Static_assert(offsetof(EFI_BOOT_SERVICES, HandleProtocol) == 152 && offsetof(EFI_BOOT_SERVICES, Stall) == 248, "BS.Handle/Stall");
_Static_assert(offsetof(EFI_BOOT_SERVICES, DisconnectController) == 272 && offsetof(EFI_BOOT_SERVICES, OpenProtocol) == 280, "BS.Disconnect/Open");
_Static_assert(offsetof(EFI_BOOT_SERVICES, LocateHandleBuffer) == 312 && offsetof(EFI_BOOT_SERVICES, CopyMem) == 352, "BS.Locate/Copy");
_Static_assert(offsetof(EFI_SYSTEM_TABLE, RuntimeServices) == 88 && offsetof(EFI_SYSTEM_TABLE, BootServices) == 96, "ST.Services");
_Static_assert(offsetof(EFI_LOADED_IMAGE_PROTOCOL, DeviceHandle) == 24 && offsetof(EFI_FILE_INFO, FileSize) == 8, "LI/FileInfo");
_Static_assert(offsetof(EFI_PCI_IO_PROTOCOL, Pci) == 48 && offsetof(EFI_PCI_IO_PROTOCOL, GetLocation) == 112 && offsetof(EFI_PCI_IO_PROTOCOL, Attributes) == 120, "PCI_IO");
_Static_assert(offsetof(EFI_SIMPLE_NETWORK_MODE, CurrentAddress) == 552 && offsetof(EFI_SIMPLE_NETWORK_PROTOCOL, Mode) == 120, "SNP");

/* Freestanding memory primitives (provided by host-c/src/mem.c or Rust compiler_builtins) */
void  *memcpy(void *dst, const void *src, size_t n);
void  *memmove(void *dst, const void *src, size_t n);
void  *memset(void *dst, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);

#endif /* UEFI_MIN_H */

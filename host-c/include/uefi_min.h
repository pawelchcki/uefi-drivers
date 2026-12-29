/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Minimal self-contained UEFI 2.x x86_64 C11 definitions (zero libc / zero GNU-EFI).
 *
 * Host code is compiled with standard SysV AMD64 ABI so abi/uefi_drivers_abi.h
 * works verbatim; all UEFI entry points and protocol callbacks are annotated
 * with EFIAPI (__attribute__((ms_abi))).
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
typedef uint64_t EFI_LBA;
typedef uint64_t EFI_PHYSICAL_ADDRESS;
typedef uint64_t EFI_VIRTUAL_ADDRESS;

#define EFI_SUCCESS              0ULL
#define EFI_ERR(n)               (0x8000000000000000ULL | (UINTN)(n))
#define EFI_ERROR(status)        (((INTN)(status)) < 0)

#define EFI_LOAD_ERROR           EFI_ERR(1)
#define EFI_INVALID_PARAMETER    EFI_ERR(2)
#define EFI_UNSUPPORTED          EFI_ERR(3)
#define EFI_BAD_BUFFER_SIZE      EFI_ERR(4)
#define EFI_BUFFER_TOO_SMALL     EFI_ERR(5)
#define EFI_NOT_READY            EFI_ERR(6)
#define EFI_DEVICE_ERROR         EFI_ERR(7)
#define EFI_OUT_OF_RESOURCES     EFI_ERR(9)
#define EFI_NOT_FOUND            EFI_ERR(14)

typedef struct {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} EFI_GUID;

_Static_assert(sizeof(EFI_GUID) == 16, "EFI_GUID must be 16 bytes");

typedef struct {
    uint64_t Signature;
    uint32_t Revision;
    uint32_t HeaderSize;
    uint32_t CRC32;
    uint32_t Reserved;
} EFI_TABLE_HEADER;

_Static_assert(sizeof(EFI_TABLE_HEADER) == 24, "EFI_TABLE_HEADER must be 24 bytes");

typedef struct {
    uint16_t Year;
    uint8_t  Month;
    uint8_t  Day;
    uint8_t  Hour;
    uint8_t  Minute;
    uint8_t  Second;
    uint8_t  Pad1;
    uint32_t Nanosecond;
    int16_t  TimeZone;
    uint8_t  Daylight;
    uint8_t  Pad2;
} EFI_TIME;

_Static_assert(sizeof(EFI_TIME) == 16, "EFI_TIME must be 16 bytes");

typedef enum {
    AllocateAnyPages = 0,
    AllocateMaxAddress = 1,
    AllocateAddress = 2,
    MaxAllocateType = 3
} EFI_ALLOCATE_TYPE;

typedef enum {
    EfiReservedMemoryType = 0,
    EfiLoaderCode = 1,
    EfiLoaderData = 2,
    EfiBootServicesCode = 3,
    EfiBootServicesData = 4,
    EfiRuntimeServicesCode = 5,
    EfiRuntimeServicesData = 6,
    EfiConventionalMemory = 7,
    EfiUnusableMemory = 8,
    EfiACPIReclaimMemory = 9,
    EfiACPIMemoryNVS = 10,
    EfiMemoryMappedIO = 11,
    EfiMemoryMappedIOPortSpace = 12,
    EfiPalCode = 13,
    EfiPersistentMemory = 14,
    EfiMaxMemoryType = 15
} EFI_MEMORY_TYPE;

typedef enum {
    AllHandles = 0,
    ByRegisterNotify = 1,
    ByProtocol = 2
} EFI_LOCATE_SEARCH_TYPE;

typedef enum {
    EfiResetCold = 0,
    EfiResetWarm = 1,
    EfiResetShutdown = 2,
    EfiResetPlatformSpecific = 3
} EFI_RESET_TYPE;

#define EFI_OPEN_PROTOCOL_BY_HANDLE_PROTOCOL  0x00000001u
#define EFI_OPEN_PROTOCOL_GET_PROTOCOL        0x00000002u
#define EFI_OPEN_PROTOCOL_TEST_PROTOCOL       0x00000004u
#define EFI_OPEN_PROTOCOL_BY_CHILD_CONTROLLER 0x00000008u
#define EFI_OPEN_PROTOCOL_BY_DRIVER           0x00000010u
#define EFI_OPEN_PROTOCOL_EXCLUSIVE           0x00000020u

/* Forward declarations */
typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;
typedef struct _EFI_BOOT_SERVICES EFI_BOOT_SERVICES;
typedef struct _EFI_RUNTIME_SERVICES EFI_RUNTIME_SERVICES;
typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *OutputString)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, const CHAR16 *String);
    void *TestString;
    void *QueryMode;
    void *SetMode;
    void *SetAttribute;
    EFI_STATUS (EFIAPI *ClearScreen)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This);
    void *SetCursorPosition;
    void *EnableCursor;
    void *Mode;
};

struct _EFI_RUNTIME_SERVICES {
    EFI_TABLE_HEADER Hdr;

    /* Time Services */
    void *GetTime;
    void *SetTime;
    void *GetWakeupTime;
    void *SetWakeupTime;

    /* Virtual Memory Services */
    void *SetVirtualAddressMap;
    void *ConvertPointer;

    /* Variable Services */
    void *GetVariable;
    void *GetNextVariableName;
    void *SetVariable;

    /* Miscellaneous Services */
    void *GetNextHighMonotonicCount;
    void (EFIAPI *ResetSystem)(EFI_RESET_TYPE ResetType, EFI_STATUS ResetStatus,
                               UINTN DataSize, void *ResetData);

    /* UEFI 2.0 Capsule Services */
    void *UpdateCapsule;
    void *QueryCapsuleCapabilities;
    void *QueryVariableInfo;
};

_Static_assert(offsetof(EFI_RUNTIME_SERVICES, ResetSystem) == 104,
               "EFI_RUNTIME_SERVICES.ResetSystem offset mismatch");

struct _EFI_BOOT_SERVICES {
    EFI_TABLE_HEADER Hdr;

    /* Task Priority Services */
    void *RaiseTPL;
    void *RestoreTPL;

    /* Memory Services */
    EFI_STATUS (EFIAPI *AllocatePages)(EFI_ALLOCATE_TYPE Type, EFI_MEMORY_TYPE MemoryType,
                                       UINTN Pages, EFI_PHYSICAL_ADDRESS *Memory);
    EFI_STATUS (EFIAPI *FreePages)(EFI_PHYSICAL_ADDRESS Memory, UINTN Pages);
    void *GetMemoryMap;
    EFI_STATUS (EFIAPI *AllocatePool)(EFI_MEMORY_TYPE PoolType, UINTN Size, void **Buffer);
    EFI_STATUS (EFIAPI *FreePool)(void *Buffer);

    /* Event & Timer Services */
    void *CreateEvent;
    void *SetTimer;
    void *WaitForEvent;
    void *SignalEvent;
    void *CloseEvent;
    void *CheckEvent;

    /* Protocol Handler Services */
    void *InstallProtocolInterface;
    void *ReinstallProtocolInterface;
    void *UninstallProtocolInterface;
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                        void **Interface);
    void *Reserved;
    void *RegisterProtocolNotify;
    void *LocateHandle;
    void *LocateDevicePath;
    void *InstallConfigurationTable;

    /* Image Services */
    void *LoadImage;
    void *StartImage;
    void *Exit;
    void *UnloadImage;
    void *ExitBootServices;

    /* Miscellaneous Services */
    void *GetNextMonotonicCount;
    EFI_STATUS (EFIAPI *Stall)(UINTN Microseconds);
    EFI_STATUS (EFIAPI *SetWatchdogTimer)(UINTN Timeout, uint64_t WatchdogCode,
                                          UINTN DataSize, CHAR16 *WatchdogData);

    /* DriverSupport Services */
    void *ConnectController;
    EFI_STATUS (EFIAPI *DisconnectController)(EFI_HANDLE ControllerHandle,
                                              EFI_HANDLE DriverImageHandle,
                                              EFI_HANDLE ChildHandle);

    /* Open and Close Protocol Services */
    EFI_STATUS (EFIAPI *OpenProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                      void **Interface, EFI_HANDLE AgentHandle,
                                      EFI_HANDLE ControllerHandle, uint32_t Attributes);
    EFI_STATUS (EFIAPI *CloseProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol,
                                       EFI_HANDLE AgentHandle, EFI_HANDLE ControllerHandle);
    void *OpenProtocolInformation;

    /* Library Services */
    void *ProtocolsPerHandle;
    EFI_STATUS (EFIAPI *LocateHandleBuffer)(EFI_LOCATE_SEARCH_TYPE SearchType,
                                            const EFI_GUID *Protocol, void *SearchKey,
                                            UINTN *NoHandles, EFI_HANDLE **Buffer);
    EFI_STATUS (EFIAPI *LocateProtocol)(const EFI_GUID *Protocol, void *Registration,
                                        void **Interface);
    void *InstallMultipleProtocolInterfaces;
    void *UninstallMultipleProtocolInterfaces;

    /* 32-bit CRC Services */
    void *CalculateCrc32;

    /* Miscellaneous Services */
    void (EFIAPI *CopyMem)(void *Destination, const void *Source, UINTN Length);
    void (EFIAPI *SetMem)(void *Buffer, UINTN Size, uint8_t Value);
    void *CreateEventEx;
};

_Static_assert(offsetof(EFI_BOOT_SERVICES, AllocatePages) == 40, "BS.AllocatePages offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, FreePages) == 48, "BS.FreePages offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, AllocatePool) == 64, "BS.AllocatePool offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, FreePool) == 72, "BS.FreePool offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, HandleProtocol) == 152, "BS.HandleProtocol offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, Stall) == 248, "BS.Stall offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, SetWatchdogTimer) == 256, "BS.SetWatchdogTimer offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, OpenProtocol) == 280, "BS.OpenProtocol offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, LocateHandleBuffer) == 312, "BS.LocateHandleBuffer offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, CopyMem) == 352, "BS.CopyMem offset");
_Static_assert(offsetof(EFI_BOOT_SERVICES, SetMem) == 360, "BS.SetMem offset");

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

_Static_assert(offsetof(EFI_SYSTEM_TABLE, ConOut) == 64, "ST.ConOut offset");
_Static_assert(offsetof(EFI_SYSTEM_TABLE, RuntimeServices) == 88, "ST.RuntimeServices offset");
_Static_assert(offsetof(EFI_SYSTEM_TABLE, BootServices) == 96, "ST.BootServices offset");

/* EFI_LOADED_IMAGE_PROTOCOL */
#define EFI_LOADED_IMAGE_PROTOCOL_GUID \
    { 0x5B1B31A1u, 0x9562u, 0x11d2u, { 0x8Eu, 0x3Fu, 0x00u, 0xA0u, 0xC9u, 0x69u, 0x72u, 0x3Bu } }

typedef struct {
    uint32_t Revision;
    EFI_HANDLE ParentHandle;
    EFI_SYSTEM_TABLE *SystemTable;
    EFI_HANDLE DeviceHandle;
    void *FilePath;
    void *Reserved;
    uint32_t LoadOptionsSize;
    void *LoadOptions;
    void *ImageBase;
    uint64_t ImageSize;
    EFI_MEMORY_TYPE ImageCodeType;
    EFI_MEMORY_TYPE ImageDataType;
    EFI_STATUS (EFIAPI *Unload)(EFI_HANDLE ImageHandle);
} EFI_LOADED_IMAGE_PROTOCOL;

_Static_assert(offsetof(EFI_LOADED_IMAGE_PROTOCOL, DeviceHandle) == 24,
               "LOADED_IMAGE.DeviceHandle offset");
_Static_assert(offsetof(EFI_LOADED_IMAGE_PROTOCOL, ImageBase) == 64,
               "LOADED_IMAGE.ImageBase offset");

/* EFI_FILE_PROTOCOL & EFI_SIMPLE_FILE_SYSTEM_PROTOCOL */
#define EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID \
    { 0x0964e5b22u, 0x6459u, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }

#define EFI_FILE_INFO_GUID \
    { 0x09576e92u, 0x6d3fu, 0x11d2u, { 0x8eu, 0x39u, 0x00u, 0xa0u, 0xc9u, 0x69u, 0x72u, 0x3bu } }

#define EFI_FILE_MODE_READ   0x0000000000000001ULL
#define EFI_FILE_MODE_WRITE  0x0000000000000002ULL
#define EFI_FILE_MODE_CREATE 0x8000000000000000ULL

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
    void *SetInfo;
    EFI_STATUS (EFIAPI *Flush)(EFI_FILE_PROTOCOL *This);
};

_Static_assert(offsetof(EFI_FILE_PROTOCOL, Open) == 8, "FILE.Open offset");
_Static_assert(offsetof(EFI_FILE_PROTOCOL, Read) == 32, "FILE.Read offset");
_Static_assert(offsetof(EFI_FILE_PROTOCOL, GetInfo) == 64, "FILE.GetInfo offset");

typedef struct {
    uint64_t Size;
    uint64_t FileSize;
    uint64_t PhysicalSize;
    EFI_TIME CreateTime;
    EFI_TIME LastAccessTime;
    EFI_TIME ModificationTime;
    uint64_t Attribute;
    CHAR16   FileName[1];
} EFI_FILE_INFO;

_Static_assert(offsetof(EFI_FILE_INFO, FileSize) == 8, "FILE_INFO.FileSize offset");
_Static_assert(offsetof(EFI_FILE_INFO, Attribute) == 72, "FILE_INFO.Attribute offset");
_Static_assert(offsetof(EFI_FILE_INFO, FileName) == 80, "FILE_INFO.FileName offset");

typedef struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;

struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *OpenVolume)(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *This,
                                    EFI_FILE_PROTOCOL **Root);
};

_Static_assert(offsetof(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL, OpenVolume) == 8,
               "SFS.OpenVolume offset");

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
                              uint8_t BarIndex, uint64_t Offset, UINTN Count, void *Buffer);
    EFI_STATUS (EFIAPI *Write)(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_WIDTH Width,
                               uint8_t BarIndex, uint64_t Offset, UINTN Count, void *Buffer);
} EFI_PCI_IO_PROTOCOL_ACCESS;

typedef struct {
    EFI_STATUS (EFIAPI *Read)(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_WIDTH Width,
                              uint32_t Offset, UINTN Count, void *Buffer);
    EFI_STATUS (EFIAPI *Write)(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_WIDTH Width,
                               uint32_t Offset, UINTN Count, void *Buffer);
} EFI_PCI_IO_PROTOCOL_CONFIG_ACCESS;

struct _EFI_PCI_IO_PROTOCOL {
    void *PollMem;
    void *PollIo;
    EFI_PCI_IO_PROTOCOL_ACCESS Mem;
    EFI_PCI_IO_PROTOCOL_ACCESS Io;
    EFI_PCI_IO_PROTOCOL_CONFIG_ACCESS Pci;
    void *CopyMem;
    void *Map;
    void *Unmap;
    void *AllocateBuffer;
    void *FreeBuffer;
    void *Flush;
    EFI_STATUS (EFIAPI *GetLocation)(EFI_PCI_IO_PROTOCOL *This,
                                     UINTN *SegmentNumber, UINTN *BusNumber,
                                     UINTN *DeviceNumber, UINTN *FunctionNumber);
    EFI_STATUS (EFIAPI *Attributes)(EFI_PCI_IO_PROTOCOL *This,
                                    EFI_PCI_IO_PROTOCOL_ATTRIBUTE_OPERATION Operation,
                                    uint64_t Attributes, uint64_t *Result);
    void *GetBarAttributes;
    void *SetBarAttributes;
    uint64_t RomSize;
    void *RomImage;
};

_Static_assert(offsetof(EFI_PCI_IO_PROTOCOL, Pci) == 48, "PCI_IO.Pci offset");
_Static_assert(offsetof(EFI_PCI_IO_PROTOCOL, GetLocation) == 112, "PCI_IO.GetLocation offset");
_Static_assert(offsetof(EFI_PCI_IO_PROTOCOL, Attributes) == 120, "PCI_IO.Attributes offset");

/* EFI_SIMPLE_NETWORK_PROTOCOL */
#define EFI_SIMPLE_NETWORK_PROTOCOL_GUID \
    { 0xA19832B9u, 0xAC25u, 0x11D3u, { 0x9Au, 0x2Du, 0x00u, 0x90u, 0x27u, 0x3Fu, 0xC1u, 0x4Du } }

#define EFI_SIMPLE_NETWORK_RECEIVE_UNICAST               0x01u
#define EFI_SIMPLE_NETWORK_RECEIVE_MULTICAST             0x02u
#define EFI_SIMPLE_NETWORK_RECEIVE_BROADCAST             0x04u
#define EFI_SIMPLE_NETWORK_RECEIVE_PROMISCUOUS           0x08u

typedef struct {
    uint8_t Addr[32];
} EFI_MAC_ADDRESS;

typedef struct {
    uint32_t        State;
    uint32_t        HwAddressSize;
    uint32_t        MediaHeaderSize;
    uint32_t        MaxPacketSize;
    uint32_t        NvRamSize;
    uint32_t        NvRamAccessSize;
    uint32_t        ReceiveFilterMask;
    uint32_t        ReceiveFilterSetting;
    uint32_t        MaxMCastFilterCount;
    uint32_t        MCastFilterCount;
    EFI_MAC_ADDRESS MCastFilter[16];
    EFI_MAC_ADDRESS CurrentAddress;
    EFI_MAC_ADDRESS BroadcastAddress;
    EFI_MAC_ADDRESS PermanentAddress;
    uint8_t         IfType;
    BOOLEAN         MacAddressChangeable;
    BOOLEAN         MultipleTxSupported;
    BOOLEAN         MediaPresentSupported;
    BOOLEAN         MediaPresent;
} EFI_SIMPLE_NETWORK_MODE;

_Static_assert(offsetof(EFI_SIMPLE_NETWORK_MODE, CurrentAddress) == 552,
               "SNP_MODE.CurrentAddress offset");

typedef struct _EFI_SIMPLE_NETWORK_PROTOCOL EFI_SIMPLE_NETWORK_PROTOCOL;

struct _EFI_SIMPLE_NETWORK_PROTOCOL {
    uint64_t Revision;
    EFI_STATUS (EFIAPI *Start)(EFI_SIMPLE_NETWORK_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Stop)(EFI_SIMPLE_NETWORK_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Initialize)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                    UINTN ExtraRxBufferSize,
                                    UINTN ExtraTxBufferSize);
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                               BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *Shutdown)(EFI_SIMPLE_NETWORK_PROTOCOL *This);
    EFI_STATUS (EFIAPI *ReceiveFilters)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                        uint32_t Enable,
                                        uint32_t Disable,
                                        BOOLEAN ResetMCastFilter,
                                        UINTN MCastFilterCnt,
                                        EFI_MAC_ADDRESS *MCastFilter);
    void *StationAddress;
    void *Statistics;
    void *MCastIpToMac;
    void *NvData;
    EFI_STATUS (EFIAPI *GetStatus)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                   uint32_t *InterruptStatus,
                                   void **TxBuf);
    EFI_STATUS (EFIAPI *Transmit)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                  UINTN HeaderSize,
                                  UINTN BufferSize,
                                  void *Buffer,
                                  EFI_MAC_ADDRESS *SrcAddr,
                                  EFI_MAC_ADDRESS *DestAddr,
                                  uint16_t *Protocol);
    EFI_STATUS (EFIAPI *Receive)(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                 UINTN *HeaderSize,
                                 UINTN *BufferSize,
                                 void *Buffer,
                                 EFI_MAC_ADDRESS *SrcAddr,
                                 EFI_MAC_ADDRESS *DestAddr,
                                 uint16_t *Protocol);
    EFI_EVENT WaitForPacket;
    EFI_SIMPLE_NETWORK_MODE *Mode;
};

_Static_assert(offsetof(EFI_SIMPLE_NETWORK_PROTOCOL, WaitForPacket) == 112,
               "SNP.WaitForPacket offset");
_Static_assert(offsetof(EFI_SIMPLE_NETWORK_PROTOCOL, Mode) == 120,
               "SNP.Mode offset");

#endif /* UEFI_MIN_H */

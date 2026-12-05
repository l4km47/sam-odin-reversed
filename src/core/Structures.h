#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace odin {

// ODIN / LOKE Protocol Request IDs (first DWORD of 1024-byte command packet)
enum OdinRequestId : int32_t {
    RQT_SESSION = 100, // Session setup, packet size, total bytes, flash lock, erase, RTN
    RQT_PIT     = 101, // PIT read/write (subcommands: 0=Init, 1=Dump, 2=Part/Size, 3=End)
    RQT_XMIT    = 102, // Partition transfer (0..3=Raw, 5..7=LZ4/Compressed)
    RQT_CLOSE   = 103, // Close session (0=End, 1=Reboot, 2=RebootOdin)
    RQT_DEVINFO = 105  // Device Info verification (0=QueryLen, 1=ReadChunk, 2=End)
};

// ODIN Protocol Status Events
enum OdinPortEvent : int32_t {
    ODIN_EVT_ADDED   = 100,
    ODIN_EVT_REMOVED = 101,
    ODIN_EVT_RESET   = 102
};

// Binary Firmware Slot Indices
enum OdinSlotIndex : int32_t {
    SLOT_BL       = 0,
    SLOT_AP       = 1,
    SLOT_CP       = 2,
    SLOT_CSC      = 3,
    SLOT_USERDATA = 4,
    SLOT_COUNT    = 5
};

// Core Engine Error Codes (mapped to Win32 string resources by UI observer)
enum class OdinErrorCode : int32_t {
    None            = 0,
    OpenCom         = 102,
    OpenFile        = 103,
    NoPit           = 104,
    WriteFail       = 105,
    RepartitionFail = 106,
    CableDisconnect = 107,
    NoMemory        = 108,
    InvalidMd5      = 109,
    LockFail        = 110,
    FailDeviceInfo  = 112,
    FailExt4        = 113,
    FailSize        = 114,
    FailAuth        = 115,
    FailWrite       = 116,
    FailErase       = 117,
    FailWp          = 118,
    RequestFail     = 99
};

// ODIN 1024-byte Command Packet (wire format)
#pragma pack(push, 1)
struct OdinCommandPacket {
    int32_t requestId;     // +0x000
    int32_t subCommand;    // +0x004
    int32_t args[9];       // +0x008 .. +0x02B
    char    strArg1[128];  // +0x02C
    char    strArg2[32];   // +0x0AC
    uint8_t reserved[820]; // +0x0CC .. +0x3FF
};
static_assert(sizeof(OdinCommandPacket) == 1024, "OdinCommandPacket must be 1024 bytes");

// 8-byte ODIN Response Packet (wire format)
struct OdinResponsePacket {
    int32_t requestId; // +0x00 (echoed requestId or -1 on error)
    int32_t result;    // +0x04 (status / length / error code)
};
static_assert(sizeof(OdinResponsePacket) == 8, "OdinResponsePacket must be 8 bytes");

// 132-byte Raw PIT Entry (file & wire format)
struct PitRawEntry {
    int32_t binaryType;        // +0x00
    int32_t deviceType;        // +0x04
    int32_t partitionId;       // +0x08
    int32_t attributes;        // +0x0C
    int32_t updateAttributes;  // +0x10
    int32_t blockSizeOrOffset; // +0x14
    int32_t blockCount;        // +0x18
    int32_t fileOffset;        // +0x1C
    int32_t fileSize;          // +0x20
    char    partitionName[32]; // +0x24
    char    flashFilename[32]; // +0x44
    char    fotaFilename[32];  // +0x64
};
static_assert(sizeof(PitRawEntry) == 132, "PitRawEntry must be 132 bytes");

// 28-byte PIT File Header (file & wire format)
struct PitFileHeader {
    uint32_t magic;       // +0x00 (0x12349876)
    int32_t  entryCount;  // +0x04
    uint32_t reserved[5]; // +0x08..+0x1B
};
static_assert(sizeof(PitFileHeader) == 28, "PitFileHeader must be 28 bytes");

// 512-byte POSIX USTAR / GNU TAR Header
struct TarHeader {
    char name[100];    // +0x000
    char mode[8];      // +0x064
    char uid[8];       // +0x06C
    char gid[8];       // +0x074
    char size[12];     // +0x07C (octal ASCII or GNU base-256)
    char mtime[12];    // +0x088
    char chksum[8];    // +0x094
    char typeflag;     // +0x09C
    char linkname[100];// +0x09D
    char magic[6];     // +0x101
    char version[2];   // +0x107
    char uname[32];    // +0x109
    char gname[32];    // +0x129
    char devmajor[8];  // +0x149
    char devminor[8];  // +0x151
    char prefix[155];  // +0x159
    char padding[12];  // +0x1F4
};
static_assert(sizeof(TarHeader) == 512, "TarHeader must be 512 bytes");

// One-Click Downloader (.ock) Slot Descriptor embedded in 1544-byte trailer
struct OckSlotInfo {
    uint64_t offset;        // +0x00
    uint64_t size;          // +0x08
    uint16_t type;          // +0x10 (1 = .tar, 3 = .tar.md5, 4 = raw/stream)
    char     filename[260]; // +0x12
};
static_assert(sizeof(OckSlotInfo) == 278, "OckSlotInfo must be 278 bytes");

// DeviceInfo header returned by RQT_DEVINFO
struct OdinDeviceInfoHeader {
    uint32_t magic;      // +0x00: 0x12345678
    int32_t  entryCount; // +0x04
};
static_assert(sizeof(OdinDeviceInfoHeader) == 8, "OdinDeviceInfoHeader must be 8 bytes");

struct OdinDeviceInfoEntry {
    int32_t type;       // +0x00: 0 = Model name, 3 = Carrier/CSC code
    int32_t dataOffset; // +0x04: Offset relative to base + 8
    int32_t reserved;   // +0x08
};
static_assert(sizeof(OdinDeviceInfoEntry) == 12, "OdinDeviceInfoEntry must be 12 bytes");
#pragma pack(pop)

// LZ4 Frame Metadata
struct Lz4FrameInfo {
    uint16_t headerSize{ 0 };
    bool     hasBlockChecksum{ false };
    bool     hasIndependentBlocks{ true };
    uint32_t maxBlockSize{ 0 };
    uint64_t contentSize{ 0 };
};

class Lz4Frame;

// Firmware Image / Partition Item (architecture-independent C++ representation)
struct OdinPartitionItem {
    int32_t                   binaryType{ 0 };
    int32_t                   deviceType{ 0 };
    int32_t                   partitionId{ static_cast<int32_t>(0x80000000u) };
    int32_t                   attributes{ 0 };
    int32_t                   updateAttributes{ 0 };
    int32_t                   blockSizeOrOffset{ 0 };
    int32_t                   blockCount{ 0 };
    uint64_t                  tarDataOffset{ 0 };
    uint64_t                  rawFileSize{ 0 };
    uint64_t                  uncompressedSize{ 0 };
    bool                      isLz4{ false };
    std::unique_ptr<Lz4Frame> lz4Info;
    std::string               partitionName;
    std::string               flashFilename;
    std::string               fotaFilename;
};

// Download Job Configuration (replaces raw 0xE7C-byte OdinDownloadParams)
struct OdinDownloadConfig {
    bool                                  isStartMode{ true };
    bool                                  flashLock{ false };
    bool                                  rtnForSprint{ false };
    bool                                  rePartition{ false };
    bool                                  autoReboot{ true };
    bool                                  fResetTime{ true };
    bool                                  deviceInfoOnly{ false };
    bool                                  nandErase{ false };
    bool                                  eraseAll{ false };
    bool                                  decompressData{ false };
    bool                                  strictVerification{ false }; // Default false = 3B_PatcheD compatibility
    std::array<bool, SLOT_COUNT>          enableSlot{};
    std::array<std::filesystem::path, SLOT_COUNT> slotPaths{};
    std::filesystem::path                 pitPath;
    std::array<uint8_t, 90>               modelBypassMarker{};
    int32_t                               factoryResetTimeSec{ 1 };
    int32_t                               packetSize{ 1048576 };
};

} // namespace odin

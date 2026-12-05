#pragma once

#include "IOdinObserver.h"
#include "ISerialTransport.h"
#include "Lz4Frame.h"
#include "Structures.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <string>
#include <vector>

namespace odin {

class DownloadEngine {
public:
    DownloadEngine(
        ISerialTransport& transport,
        IOdinObserver& observer,
        int comPort,
        std::filesystem::path exePath = {});
    ~DownloadEngine() = default;

    void SetDownloadConfig(const OdinDownloadConfig& config);
    void SetInterStepDelayMs(uint32_t delayMs) { m_interStepDelayMs = delayMs; }
    bool RunSequence();
    bool SendRebootOdin(int comPort);

    // Publicly testable file/manifest/PIT helpers
    bool AnalyzeFiles();
    bool ParsePitMapping(const uint8_t* pitBuf, size_t pitSize);

    // Verifies a standalone .tar.md5 file against its trailing MD5 line.
    // Static so UI drag-and-drop and unit tests can reuse the exact same logic.
    static bool VerifyTarMd5File(const std::filesystem::path& filePath, std::string* outError = nullptr);

    static uint32_t ComputeChunkSize(const OdinPartitionItem& item);
    static void     ParseTarOctal32(const char* field, uint32_t* outVal);
    static void     ParseTarSize64(const uint8_t* field, uint64_t* outVal);

    const std::vector<OdinPartitionItem>& GetSlotPartitions(int slotIdx) const {
        return m_slotPartitions[slotIdx];
    }
    uint64_t GetTotalBytes() const { return m_totalBytes; }
    bool IsOneClickMode() const { return m_oneClickMode; }

private:
    void LogFormatted(const wchar_t* format, ...);
    void ReportError(OdinErrorCode code, const wchar_t* fallbackMsg, int param1 = 0, int param2 = 0);

    // Firmware / TAR / MD5 / LZ4 / PIT parsers
    bool ParseOckStream(const std::filesystem::path& filePath, int slotIdx);
    bool ParseTarFile(const std::filesystem::path& filePath, int slotIdx);
    bool ParseTarMd5File(const std::filesystem::path& filePath, int slotIdx);
    bool VerifyFileMd5Stream(std::istream& stream, const std::filesystem::path& filePath, uint64_t streamBase, uint64_t totalSize);
    bool VerifyTarManifest(int slotIdx);
    bool VerifyOckManifest(int slotIdx);

    // Protocol steps (executed in order by RunSequence)
    bool StepSetupConnection();
    bool StepInitializeSession();
    bool StepVerifyDeviceInfo();
    bool StepSetPit();
    bool StepGetPitForMapping();
    bool StepFlashPartitions();
    bool StepCloseAndReboot();

    // Low-level protocol packet & data helpers
    int32_t SendCommand(int32_t reqId, int32_t subCmd, const int32_t* args, int argCount,
                        const char* str1, const char* str2, bool waitAck);
    bool    TransmitPacketWithAck(const void* data, uint32_t len);
    bool    StreamRawPartition(std::istream& stream, uint32_t size, const std::wstring& label);
    bool    StreamLz4Partition(Lz4Frame* lz4, std::istream& stream, uint32_t size, const std::wstring& label);
    bool    SendCompressedPartition(std::istream& stream, OdinPartitionItem& item);
    bool    SendSlotPartitions(std::istream& stream, std::vector<OdinPartitionItem>& items);

    // PIT & DeviceInfo helpers
    static bool BindPitEntryToSlot(std::vector<OdinPartitionItem>& items, const OdinPartitionItem& pitInfo);
    static void CopyPitRawToItem(const PitRawEntry& src, OdinPartitionItem& dst);
    bool ValidateDeviceInfo(const uint8_t* devInfoBuf, size_t devInfoSize);
    bool ReportXmitFailure(int32_t code);

private:
    ISerialTransport&              m_transport;
    IOdinObserver&                 m_observer;
    int32_t                        m_comPort{ 0 };
    uint32_t                       m_interStepDelayMs{ 100 };
    uint64_t                       m_bytesTransferred{ 0 };
    uint64_t                       m_totalBytes{ 0 };
    OdinDownloadConfig             m_config{};
    int32_t                        m_protoMajor{ 0 };
    int32_t                        m_protoMinor{ 0 };
    int32_t                        m_rebootDelaySec{ 1 };
    int32_t                        m_eraseSectorCount{ 0 };
    std::vector<OdinPartitionItem> m_slotPartitions[SLOT_COUNT];
    std::string                    m_downloadList;
    std::string                    m_blacklist;
    std::string                    m_modelName;
    bool                           m_checkDevInfo{ true };
    std::filesystem::path          m_exeOrOckPath;
    uint8_t                        m_ockTrailer[1544]{};
    uint64_t                       m_ockPitOffset{ 0 };
    uint64_t                       m_ockPitSize{ 0 };
    OckSlotInfo                    m_ockSlots[SLOT_COUNT]{};
    std::ifstream                  m_ockFile;
    bool                           m_oneClickMode{ false };
    bool                           m_pitFromTar{ false };
    std::filesystem::path          m_pitTarPath;
    uint32_t                       m_tarPitSize{ 0 };
    uint64_t                       m_tarPitOffset{ 0 };
    uint32_t                       m_packetSize{ 0x20000 };
    int32_t                        m_protocolVersion{ 0 };
    bool                           m_supportsCompressedXmit{ false };
    bool                           m_useDelay{ false };
};

} // namespace odin

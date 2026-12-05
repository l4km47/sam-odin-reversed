#include "DownloadEngine.h"
#include "Constants.h"
#include "MD5.h"
#include "ManifestVerifier.h"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <sstream>
#include <windows.h>

namespace odin {

namespace {

std::wstring AsciiToWide(const std::string& s) {
    if (s.empty()) {
        return {};
    }
    int needed = ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) {
        return std::wstring(s.begin(), s.end());
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

bool EqualsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool EndsWithIgnoreCase(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) {
        return false;
    }
    return EqualsIgnoreCase(s.substr(s.size() - suffix.size()), suffix);
}

bool EndsWithIgnoreCaseW(const std::wstring& s, const std::wstring& suffix) {
    if (s.size() < suffix.size()) {
        return false;
    }
    size_t off = s.size() - suffix.size();
    return ::_wcsnicmp(s.c_str() + off, suffix.c_str(), suffix.size()) == 0;
}

std::string SafeCString(const char* buf, size_t maxLen) {
    return std::string(buf, ::strnlen(buf, maxLen));
}

bool ExtractTarMd5PayloadLength(std::istream& stream, uint64_t baseOffset, uint64_t totalSize,
                                uint64_t& outPayloadLen, std::string& outStoredHex) {
    // Standard .tar.md5 trailer is "<32-hex>  <filename>.tar\n" (typically <= 300 bytes)
    if (totalSize < 34) {
        return false;
    }
    const uint64_t tailScan = std::min<uint64_t>(totalSize, 512);
    std::string tail(static_cast<size_t>(tailScan), '\0');
    stream.clear();
    stream.seekg(static_cast<std::streamoff>(baseOffset + totalSize - tailScan), std::ios::beg);
    if (!stream.read(tail.data(), static_cast<std::streamsize>(tailScan))) {
        return false;
    }

    // Strip trailing \r / \n / \0 to find the start of the last line
    size_t endPos = tail.size();
    while (endPos > 0 && (tail[endPos - 1] == '\n' || tail[endPos - 1] == '\r' || tail[endPos - 1] == '\0')) {
        --endPos;
    }
    if (endPos < 34) {
        return false;
    }

    size_t lineStart = endPos;
    while (lineStart > 0 && tail[lineStart - 1] != '\n' && tail[lineStart - 1] != '\r' && tail[lineStart - 1] != '\0') {
        --lineStart;
    }
    if (endPos - lineStart < 34) {
        return false;
    }

    std::string candidateHex = tail.substr(lineStart, 32);
    for (char c : candidateHex) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    if (tail[lineStart + 32] != ' ' || tail[lineStart + 33] != ' ') {
        return false;
    }

    outStoredHex = std::move(candidateHex);
    outPayloadLen = totalSize - (tailScan - lineStart);
    return true;
}

} // namespace

// 0x42DBE0
DownloadEngine::DownloadEngine(
    ISerialTransport& transport,
    IOdinObserver& observer,
    int comPort,
    std::filesystem::path exePath)
    : m_transport(transport)
    , m_observer(observer)
    , m_comPort(comPort)
    , m_exeOrOckPath(std::move(exePath)) {
    LogFormatted(L"Odin engine v(ID:%.4f)..", kOdinVersion);

    if (m_exeOrOckPath.empty()) {
        return;
    }

    std::ifstream exeStream(m_exeOrOckPath, std::ios::binary | std::ios::ate);
    if (!exeStream.is_open()) {
        return;
    }

    constexpr uint64_t kTrailerSize = sizeof(m_ockTrailer); // 1544 bytes
    const std::streamoff exeSize = exeStream.tellg();
    if (exeSize < static_cast<std::streamoff>(kTrailerSize)) {
        return;
    }

    std::memset(m_ockTrailer, 0, sizeof(m_ockTrailer));
    exeStream.seekg(exeSize - static_cast<std::streamoff>(kTrailerSize), std::ios::beg);
    if (!exeStream.read(reinterpret_cast<char*>(m_ockTrailer), kTrailerSize)) {
        return;
    }

    // Check One-Click Downloader trailer signature at +1468 bytes within trailer
    const wchar_t* sigPtr = reinterpret_cast<const wchar_t*>(m_ockTrailer + (5940 - 4472));
    if (::wcsncmp(sigPtr, L"Odin3 One Click Download", 24) == 0) {
        std::filesystem::path ockPath = m_exeOrOckPath;
        ockPath.replace_extension(L".ock");
        exeStream.close();

        m_ockFile.open(ockPath, std::ios::binary | std::ios::ate);
        if (!m_ockFile.is_open()) {
            m_observer.OnAlert(L"Odin Downloader", L"Error. Fail to open .ock File");
            return;
        }

        const std::streamoff ockSize = m_ockFile.tellg();
        if (ockSize < static_cast<std::streamoff>(kTrailerSize)) {
            m_observer.OnAlert(L"Odin Downloader", L"Error. Fail to open .ock File");
            m_ockFile.close();
            return;
        }

        uint8_t ockCompare[1544]{};
        m_ockFile.seekg(ockSize - static_cast<std::streamoff>(kTrailerSize), std::ios::beg);
        m_ockFile.read(reinterpret_cast<char*>(ockCompare), kTrailerSize);
        if (std::memcmp(ockCompare, m_ockTrailer, kTrailerSize) != 0) {
            m_observer.OnAlert(L"Odin Downloader", L"Error. Fail to open .ock File");
            m_ockFile.close();
            return;
        }

        std::memcpy(&m_ockPitOffset, m_ockTrailer, sizeof(m_ockPitOffset));
        std::memcpy(&m_ockPitSize, m_ockTrailer + 8, sizeof(m_ockPitSize));
        std::memcpy(m_ockSlots, m_ockTrailer + 16, sizeof(m_ockSlots));
        m_exeOrOckPath = std::move(ockPath);
        m_oneClickMode = true;
        m_observer.OnLogMessage(m_comPort, L"One Click Downloader Mode\n");
    }
}

void DownloadEngine::LogFormatted(const wchar_t* format, ...) {
    wchar_t buffer[256]{};
    if (format) {
        va_list args;
        va_start(args, format);
        _vsnwprintf_s(buffer, sizeof(buffer) / sizeof(wchar_t), _TRUNCATE, format, args);
        va_end(args);
    }
    m_observer.OnLogMessage(m_comPort, buffer);
}

void DownloadEngine::ReportError(OdinErrorCode code, const wchar_t* fallbackMsg, int param1, int param2) {
    m_observer.OnPortError(m_comPort, code, fallbackMsg ? fallbackMsg : L"FAIL!", param1, param2);
}

bool DownloadEngine::VerifyTarMd5File(const std::filesystem::path& filePath, std::string* outError) {
    std::ifstream ifs(filePath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        if (outError) *outError = "Cannot open file";
        return false;
    }

    const uint64_t totalSize = static_cast<uint64_t>(ifs.tellg());
    uint64_t payloadLen = 0;
    std::string storedHex;
    if (!ExtractTarMd5PayloadLength(ifs, 0, totalSize, payloadLen, storedHex)) {
        if (outError) *outError = "Invalid .tar.md5 trailer";
        return false;
    }

    ifs.clear();
    ifs.seekg(0, std::ios::beg);
    std::string computed = MD5::ComputeStreamMD5(ifs, payloadLen, 0x100000);
    if (computed.empty() || !EqualsIgnoreCase(computed, storedHex)) {
        if (outError) *outError = "MD5 hash value is invalid";
        return false;
    }

    return true;
}

// 0x42E3C0
void DownloadEngine::SetDownloadConfig(const OdinDownloadConfig& config) {
    m_config = config;
    if (m_oneClickMode) {
        m_config.autoReboot = (m_config.factoryResetTimeSec != 0);
        m_config.fResetTime = true;
        m_config.rePartition = false;
        m_config.nandErase = false;
        m_config.rtnForSprint = false;
        m_config.isStartMode = true;
        m_config.enableSlot.fill(false);
    }
}

// 0x42E470
bool DownloadEngine::RunSequence() {
    using StepFn = bool (DownloadEngine::*)();

    const StepFn fullSteps[8] = {
        &DownloadEngine::AnalyzeFiles,
        &DownloadEngine::StepSetupConnection,
        &DownloadEngine::StepInitializeSession,
        &DownloadEngine::StepVerifyDeviceInfo,
        &DownloadEngine::StepSetPit,
        &DownloadEngine::StepGetPitForMapping,
        &DownloadEngine::StepFlashPartitions,
        &DownloadEngine::StepCloseAndReboot
    };

    const StepFn devInfoSteps[4] = {
        &DownloadEngine::StepSetupConnection,
        &DownloadEngine::StepInitializeSession,
        &DownloadEngine::StepVerifyDeviceInfo,
        &DownloadEngine::StepCloseAndReboot
    };

    const int count = m_config.deviceInfoOnly ? 4 : 8;
    const StepFn* steps = m_config.deviceInfoOnly ? devInfoSteps : fullSteps;

    for (int i = 0; i < count; ++i) {
        if (!(this->*steps[i])()) {
            if (m_oneClickMode && m_ockFile.is_open()) {
                m_ockFile.close();
            }
            return false;
        }
        if (m_interStepDelayMs > 0) {
            ::Sleep(m_interStepDelayMs);
        }
    }

    if (m_oneClickMode && m_ockFile.is_open()) {
        m_ockFile.close();
    }
    return true;
}

// 0x436970
bool DownloadEngine::SendRebootOdin(int comPort) {
    if (!m_transport.OpenPort(comPort)) {
        LogFormatted(L"FAIL open(COM:%d)", comPort);
        return false;
    }
    LogFormatted(L"send REBOOT_ODIN command (COM:%d)", comPort);
    SendCommand(RQT_CLOSE, 2, nullptr, 0, nullptr, nullptr, true);
    m_transport.ClosePort();
    return true;
}

// 0x436440
void DownloadEngine::ParseTarOctal32(const char* field, uint32_t* outVal) {
    uint32_t val = 0;
    for (int i = 0; i < 12; ++i) {
        if (field[i] == '\0' || field[i] == ' ') {
            break;
        }
        if (field[i] >= '0' && field[i] <= '7') {
            val = (val * 8u) + static_cast<uint32_t>(field[i] - '0');
        }
    }
    *outVal = val;
}

// 0x4364B0
void DownloadEngine::ParseTarSize64(const uint8_t* field, uint64_t* outVal) {
    uint64_t val = 0;
    if (field[0] < 0x80u) {
        for (int i = 0; i < 12 && field[i] != 0 && field[i] != ' '; ++i) {
            if (field[i] >= '0' && field[i] <= '7') {
                val = (val * 8ull) + static_cast<uint64_t>(field[i] - '0');
            }
        }
    } else {
        for (int j = 8; j > 0; --j) {
            val = (val << 8) | field[12 - j];
        }
    }
    *outVal = val;
}

// 0x436380
uint32_t DownloadEngine::ComputeChunkSize(const OdinPartitionItem& item) {
    switch (item.deviceType) {
        case 0: {
            int32_t blkDiv = item.blockSizeOrOffset >> 7;
            if (blkDiv <= 0) {
                return 0x100000u;
            }
            int32_t blkSize = item.blockSizeOrOffset;
            if (item.attributes == 1) {
                blkSize += 4 * blkDiv;
            }
            return static_cast<uint32_t>((800 / blkDiv) * (blkSize << 10));
        }
        case 1:
        case 2:
        case 8:
            return 31457280u; // 30 MB
        case 6:
            return 0x400000u; // 4 MB
        case 7:
            return 0x100000u; // 1 MB
        default:
            return 0u;
    }
}

// 0x4324D0
int32_t DownloadEngine::SendCommand(int32_t reqId, int32_t subCmd, const int32_t* args, int argCount,
                                    const char* str1, const char* str2, bool waitAck) {
    OdinCommandPacket pkt{};
    pkt.requestId = reqId;
    pkt.subCommand = subCmd;
    int safeArgs = std::min(argCount, 9);
    for (int i = 0; i < safeArgs; ++i) {
        pkt.args[i] = args[i];
    }
    if (str1) {
        strncpy_s(pkt.strArg1, sizeof(pkt.strArg1), str1, _TRUNCATE);
    }
    if (str2) {
        strncpy_s(pkt.strArg2, sizeof(pkt.strArg2), str2, _TRUNCATE);
    }

    if (!m_transport.Write(&pkt, sizeof(pkt), nullptr, m_useDelay)) {
        return static_cast<int32_t>(0x80000000u);
    }

    OdinResponsePacket resp{};
    if (!waitAck) {
        return resp.result;
    }

    if (!m_transport.Read(&resp, sizeof(resp), nullptr, m_useDelay)) {
        return static_cast<int32_t>(0x80000000u);
    }

    if (resp.requestId != -1 && resp.requestId == reqId) {
        return resp.result;
    }

    if (resp.requestId == -1 && reqId == RQT_XMIT && (subCmd == 3 || subCmd == 7)) {
        ReportXmitFailure(resp.result);
    }

    wchar_t errBuf[128]{};
    swprintf_s(errBuf, 128, L"Rqt ID: %d Fail. (Res: 0x%08X)", reqId, static_cast<uint32_t>(resp.requestId));
    ReportError(OdinErrorCode::RequestFail, errBuf, 99, 0);
    return static_cast<int32_t>(0x80000000u);
}

// 0x4326C0
bool DownloadEngine::TransmitPacketWithAck(const void* data, uint32_t len) {
    if (!m_transport.Write(data, len, nullptr, m_useDelay)) {
        m_transport.ClosePort();
        m_observer.OnLogMessage(m_comPort, L"__XmitData_Write");
        return false;
    }

    OdinResponsePacket resp{};
    if (!m_transport.Read(&resp, sizeof(resp), nullptr, m_useDelay)) {
        m_transport.ClosePort();
        m_observer.OnLogMessage(m_comPort, L"__XmitData_Read");
        return false;
    }
    return true;
}

// 0x4327A0
bool DownloadEngine::StreamRawPartition(std::istream& stream, uint32_t size, const std::wstring& label) {
    std::vector<uint8_t> buf(m_packetSize, 0);
    uint32_t sent = 0;

    while (sent < size) {
        uint32_t toRead = (size - sent >= m_packetSize) ? m_packetSize : (size - sent);
        std::fill(buf.begin(), buf.end(), 0);
        if (!stream.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(toRead))) {
            return false;
        }
        if (!TransmitPacketWithAck(buf.data(), m_packetSize)) {
            return false;
        }
        sent += toRead;
        m_bytesTransferred += toRead;
        m_observer.OnPortProgress(m_comPort, label, m_bytesTransferred);
    }

    return true;
}

// 0x4328C0
bool DownloadEngine::StreamLz4Partition(Lz4Frame* lz4, std::istream& stream, uint32_t size, const std::wstring& label) {
    if (!lz4) {
        return false;
    }
    std::vector<uint8_t> buf(m_packetSize, 0);
    uint32_t sent = 0;

    while (sent < size) {
        uint32_t chunk = (size - sent >= m_packetSize) ? m_packetSize : (size - sent);
        std::fill(buf.begin(), buf.end(), 0);
        if (!lz4->DecompressChunk(stream, buf.data(), chunk)) {
            return false;
        }
        if (!TransmitPacketWithAck(buf.data(), m_packetSize)) {
            return false;
        }
        sent += chunk;
        m_bytesTransferred += chunk;
        m_observer.OnPortProgress(m_comPort, label, m_bytesTransferred);
    }

    return true;
}

// 0x432B70
void DownloadEngine::CopyPitRawToItem(const PitRawEntry& src, OdinPartitionItem& dst) {
    dst.binaryType = src.binaryType;
    dst.deviceType = src.deviceType;
    dst.partitionId = src.partitionId;
    dst.attributes = src.attributes;
    dst.updateAttributes = src.updateAttributes;
    dst.blockSizeOrOffset = src.blockSizeOrOffset;
    dst.blockCount = src.blockCount;
    dst.partitionName = SafeCString(src.partitionName, sizeof(src.partitionName));
    dst.flashFilename = SafeCString(src.flashFilename, sizeof(src.flashFilename));
    dst.fotaFilename  = SafeCString(src.fotaFilename, sizeof(src.fotaFilename));
}

// 0x4329E0
bool DownloadEngine::BindPitEntryToSlot(std::vector<OdinPartitionItem>& items, const OdinPartitionItem& pitInfo) {
    for (OdinPartitionItem& item : items) {
        if (item.partitionId < 0 && EqualsIgnoreCase(item.flashFilename, pitInfo.flashFilename)) {
            item.binaryType = pitInfo.binaryType;
            item.deviceType = pitInfo.deviceType;
            item.partitionId = pitInfo.partitionId;
            item.attributes = pitInfo.attributes;
            item.updateAttributes = pitInfo.updateAttributes;
            item.blockSizeOrOffset = pitInfo.blockSizeOrOffset;
            item.blockCount = pitInfo.blockCount;
            item.partitionName = pitInfo.partitionName;
            item.fotaFilename = pitInfo.fotaFilename;
            return true;
        }
    }
    return false;
}

// 0x432C10
bool DownloadEngine::ParsePitMapping(const uint8_t* pitBuf, size_t pitSize) {
    if (!pitBuf || pitSize < sizeof(PitFileHeader)) {
        return false;
    }

    PitFileHeader hdr{};
    std::memcpy(&hdr, pitBuf, sizeof(hdr));
    if (hdr.magic != 0x12349876u || hdr.entryCount < 0) {
        return false;
    }

    const size_t maxEntries = (pitSize - sizeof(PitFileHeader)) / sizeof(PitRawEntry);
    if (static_cast<size_t>(hdr.entryCount) > maxEntries) {
        return false;
    }

    const uint8_t* entriesPtr = pitBuf + sizeof(PitFileHeader);
    for (int i = 0; i < hdr.entryCount; ++i) {
        PitRawEntry raw{};
        std::memcpy(&raw, entriesPtr + static_cast<size_t>(i) * sizeof(PitRawEntry), sizeof(raw));
        OdinPartitionItem item{};
        CopyPitRawToItem(raw, item);
        for (int s = 0; s < SLOT_COUNT; ++s) {
            BindPitEntryToSlot(m_slotPartitions[s], item);
        }
    }

    if (m_config.nandErase && m_eraseSectorCount > 0) {
        for (int j = 0; j < hdr.entryCount; ++j) {
            PitRawEntry raw{};
            std::memcpy(&raw, entriesPtr + static_cast<size_t>(j) * sizeof(PitRawEntry), sizeof(raw));
            std::string partName = SafeCString(raw.partitionName, sizeof(raw.partitionName));
            if (EqualsIgnoreCase(partName, "userdata") || EqualsIgnoreCase(partName, "user")) {
                if (m_eraseSectorCount == raw.blockSizeOrOffset) {
                    LogFormatted(L"ERASE_OK");
                } else {
                    LogFormatted(L"ERASE_ERROR: ERASE NOT MATCH USERDATA");
                }
                return true;
            }
        }
    }

    return true;
}

// 0x432EE0
bool DownloadEngine::ValidateDeviceInfo(const uint8_t* devInfoBuf, size_t devInfoSize) {
    if (!devInfoBuf || devInfoSize < sizeof(OdinDeviceInfoHeader)) {
        return false;
    }

    OdinDeviceInfoHeader hdr{};
    std::memcpy(&hdr, devInfoBuf, sizeof(hdr));

    if (hdr.magic != 0x12345678u) {
        LogFormatted(L"Invalid Data : %08X", hdr.magic);
        return false;
    }

    if (!m_checkDevInfo) {
        for (int s = 0; s < SLOT_COUNT; ++s) {
            if (m_config.enableSlot[s]) {
                for (const OdinPartitionItem& item : m_slotPartitions[s]) {
                    if (!ManifestVerifier::MatchesPartitionBypassMarker(
                            reinterpret_cast<const uint8_t*>(item.flashFilename.data()),
                            item.flashFilename.size())) {
                        m_checkDevInfo = false;
                        s = SLOT_COUNT;
                        break;
                    }
                    m_checkDevInfo = true;
                }
            }
        }
        if (!m_config.strictVerification || !m_checkDevInfo) {
            return true;
        }
    }

    if (hdr.entryCount < 0 ||
        sizeof(OdinDeviceInfoHeader) + static_cast<size_t>(hdr.entryCount) * sizeof(OdinDeviceInfoEntry) > devInfoSize) {
        return false;
    }

    bool modelMatched = false;
    bool carrierBlocked = false;
    const auto* entries = reinterpret_cast<const OdinDeviceInfoEntry*>(devInfoBuf + sizeof(OdinDeviceInfoHeader));
    const char* baseBytes = reinterpret_cast<const char*>(devInfoBuf);

    // Trim model suffix at first '_'
    std::string expectedModel = m_modelName;
    size_t underscore = expectedModel.find('_');
    if (underscore != std::string::npos) {
        expectedModel.resize(underscore);
    }

    for (int i = 0; i < hdr.entryCount; ++i) {
        if (entries[i].dataOffset < 0 ||
            static_cast<size_t>(entries[i].dataOffset) + sizeof(OdinDeviceInfoHeader) >= devInfoSize) {
            continue;
        }
        const size_t valueOff = static_cast<size_t>(entries[i].dataOffset) + sizeof(OdinDeviceInfoHeader);
        const char* valuePtr = baseBytes + valueOff;
        const size_t maxValLen = devInfoSize - valueOff;
        std::string valueStr = SafeCString(valuePtr, maxValLen);

        if (entries[i].type == 0) {
            if (m_config.strictVerification) {
                if (!expectedModel.empty() && EqualsIgnoreCase(valueStr, expectedModel)) {
                    modelMatched = true;
                }
            } else {
                modelMatched = true;
            }
        } else if (entries[i].type == 3) {
            if (m_config.strictVerification && !m_blacklist.empty()) {
                std::string token = "_" + m_blacklist + "_";
                if (valueStr.find(token) != std::string::npos) {
                    carrierBlocked = true;
                }
            }
        }
    }

    if (m_protocolVersion == 5) {
        if (modelMatched && !carrierBlocked) {
            return true;
        }
    } else if (m_protocolVersion == 4 && modelMatched) {
        return true;
    } else if (!m_config.strictVerification) {
        return true;
    }

    m_observer.OnLogMessage(m_comPort, L"FAIL! Invalid DEVINFO");
    return false;
}

// 0x433E90
bool DownloadEngine::ReportXmitFailure(int32_t code) {
    switch (code) {
        case -7: ReportError(OdinErrorCode::FailExt4, L"FAIL! (Ext4)", -7, -1); return false;
        case -6: ReportError(OdinErrorCode::FailSize, L"FAIL! (Size)", -6, -1); return false;
        case -5: ReportError(OdinErrorCode::FailAuth, L"FAIL! (Auth)", -5, -1); return false;
        case -4: ReportError(OdinErrorCode::FailWrite, L"FAIL! (Write)", -4, -1); return false;
        case -3: ReportError(OdinErrorCode::FailErase, L"FAIL! (Erase)", -3, -1); return false;
        case -2: ReportError(OdinErrorCode::FailWp, L"FAIL! (WP)", -2, -1); return false;
        case static_cast<int32_t>(0x80000000u):
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        default:
            ReportError(OdinErrorCode::None, L"FAIL!", 0, 0);
            return false;
    }
}

// 0x433380
bool DownloadEngine::SendCompressedPartition(std::istream& stream, OdinPartitionItem& item) {
    uint64_t sentUncompressed = 0;
    std::wstring fileNameW = AsciiToWide(item.flashFilename);
    m_observer.OnLogMessage(m_comPort, fileNameW);

    if (item.partitionName.empty()) {
        m_observer.OnLogMessage(m_comPort, L"Unassigned file");
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    uint32_t maxChunk = ComputeChunkSize(item);
    if (maxChunk == 0) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    while (sentUncompressed < item.uncompressedSize) {
        uint32_t chunkUncompressed = (item.uncompressedSize - sentUncompressed >= maxChunk)
                                         ? maxChunk
                                         : static_cast<uint32_t>(item.uncompressedSize - sentUncompressed);

        if (SendCommand(RQT_XMIT, 5, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }

        int64_t compressedLen64 = item.lz4Info->MeasureCompressedChunk(stream, chunkUncompressed);
        if (compressedLen64 <= 0) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
        uint32_t compressedLen = static_cast<uint32_t>(compressedLen64);

        int32_t xmitStartArgs[2] = {
            static_cast<int32_t>(compressedLen),
            static_cast<int32_t>(chunkUncompressed)
        };
        if (SendCommand(RQT_XMIT, 6, xmitStartArgs, 2, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }

        m_bytesTransferred += static_cast<uint64_t>(chunkUncompressed) - compressedLen;
        if (!StreamRawPartition(stream, compressedLen, fileNameW)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 3, 0);
            return false;
        }

        sentUncompressed += chunkUncompressed;

        int32_t endArgs[8] = {
            0,
            static_cast<int32_t>(chunkUncompressed),
            item.binaryType,
            item.deviceType,
            item.partitionId,
            (sentUncompressed == item.uncompressedSize) ? 1 : 0,
            0,
            0
        };
        if (SendCommand(RQT_XMIT, 7, endArgs, 8, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
    }

    return true;
}

// 0x433880
bool DownloadEngine::SendSlotPartitions(std::istream& stream, std::vector<OdinPartitionItem>& items) {
    for (OdinPartitionItem& item : items) {
        stream.clear();
        stream.seekg(static_cast<std::streamoff>(item.tarDataOffset), std::ios::beg);
        if (!stream.good()) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }

        if (item.isLz4) {
            if (!item.lz4Info) {
                return false;
            }
            stream.seekg(static_cast<std::streamoff>(item.lz4Info->GetHeaderSize()), std::ios::cur);
            if (m_supportsCompressedXmit && !m_config.decompressData) {
                if (!SendCompressedPartition(stream, item)) {
                    return false;
                }
                continue;
            }
        }

        uint64_t sent = 0;
        std::wstring fileNameW = AsciiToWide(item.flashFilename);
        m_observer.OnLogMessage(m_comPort, fileNameW);

        if (item.partitionName.empty()) {
            m_observer.OnLogMessage(m_comPort, L"Unassigned file");
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }

        uint32_t maxChunk = ComputeChunkSize(item);
        if (maxChunk == 0) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }

        while (sent < item.uncompressedSize) {
            uint32_t chunk = (item.uncompressedSize - sent >= maxChunk)
                                 ? maxChunk
                                 : static_cast<uint32_t>(item.uncompressedSize - sent);

            if (SendCommand(RQT_XMIT, 0, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
                ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
                return false;
            }

            int32_t alignedSize = static_cast<int32_t>((((chunk - 1u) >> 17) + 1u) << 17);
            if (SendCommand(RQT_XMIT, 2, &alignedSize, 1, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
                ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
                return false;
            }

            bool ok = item.isLz4
                          ? StreamLz4Partition(item.lz4Info.get(), stream, chunk, fileNameW)
                          : StreamRawPartition(stream, chunk, fileNameW);
            if (!ok) {
                ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 3, 0);
                return false;
            }

            sent += chunk;
            int32_t endArgs[8] = {
                0,
                static_cast<int32_t>(chunk),
                item.binaryType,
                item.deviceType,
                item.partitionId,
                (sent == item.uncompressedSize) ? 1 : 0,
                0,
                0
            };
            if (SendCommand(RQT_XMIT, 3, endArgs, 8, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
                ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
                return false;
            }
        }
    }
    return true;
}

// 0x4365B0
bool DownloadEngine::VerifyTarManifest(int slotIdx) {
    if (m_oneClickMode) {
        return true;
    }
    ManifestVerifier verifier(m_config.slotPaths[slotIdx]);
    if (!verifier.VerifyTarFile(0)) {
        return false;
    }
    verifier.CheckOrAppendBlacklist(m_blacklist);
    return verifier.CheckOrGetVersion(m_modelName);
}

// 0x436750
bool DownloadEngine::VerifyOckManifest(int slotIdx) {
    if (!m_oneClickMode) {
        return true;
    }
    ManifestVerifier verifier(m_exeOrOckPath);
    if (!verifier.VerifyOckTarStream(static_cast<int64_t>(m_ockSlots[slotIdx].offset))) {
        return false;
    }
    return verifier.CheckOrGetVersion(m_modelName);
}

bool DownloadEngine::VerifyFileMd5Stream(std::istream& stream, const std::filesystem::path& /*filePath*/,
                                         uint64_t streamBase, uint64_t totalSize) {
    static std::mutex s_md5Mutex;
    std::lock_guard<std::mutex> lock(s_md5Mutex);

    m_observer.OnLogMessage(m_comPort, L"Enter CS for MD5..");

    uint64_t payloadLen = 0;
    std::string storedHex;
    if (!ExtractTarMd5PayloadLength(stream, streamBase, totalSize, payloadLen, storedHex)) {
        ReportError(OdinErrorCode::InvalidMd5, L"MD5 hash value is invalid.", 6, 0);
        return false;
    }

    m_observer.OnLogMessage(m_comPort, L"Check MD5.. Do not unplug the cable..");
    m_observer.OnLogMessage(m_comPort, L" Please wait..");

    stream.clear();
    stream.seekg(static_cast<std::streamoff>(streamBase), std::ios::beg);
    std::string computed = MD5::ComputeStreamMD5(stream, payloadLen, 0x100000);
    if (computed.empty()) {
        ReportError(OdinErrorCode::InvalidMd5, L"MD5 hash value is invalid.", 6, 0);
        return false;
    }
    m_observer.OnLogMessage(m_comPort, L"Checking MD5 finished Sucessfully..");

    if (!EqualsIgnoreCase(computed, storedHex)) {
        ReportError(OdinErrorCode::InvalidMd5, L"MD5 hash value is invalid.", 6, 0);
        return false;
    }

    stream.clear();
    stream.seekg(static_cast<std::streamoff>(streamBase), std::ios::beg);
    m_observer.OnLogMessage(m_comPort, L"Leave CS..");
    return true;
}

// 0x42E5B0
bool DownloadEngine::ParseOckStream(const std::filesystem::path& filePath, int slotIdx) {
    if (slotIdx < 0 || slotIdx >= SLOT_COUNT) {
        return false;
    }

    const uint64_t baseOff = m_ockSlots[slotIdx].offset;
    const uint64_t slotLen = m_ockSlots[slotIdx].size;

    m_ockFile.clear();
    m_ockFile.seekg(static_cast<std::streamoff>(baseOff), std::ios::beg);
    uint64_t cursor = baseOff;

    while (cursor < baseOff + slotLen) {
        TarHeader hdr{};
        if (!m_ockFile.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) {
            break;
        }
        if (hdr.name[0] == '\0') {
            break;
        }

        std::string entryName = SafeCString(hdr.name, sizeof(hdr.name));
        if (ManifestVerifier::IsMetaDataPath(entryName)) {
            uint32_t entrySize = 0;
            ParseTarOctal32(hdr.size, &entrySize);
            uint64_t blocks = (entrySize >> 9) + ((entrySize % 512) ? 1 : 0);
            if (EndsWithIgnoreCase(entryName, "download-list.txt")) {
                m_downloadList.resize(entrySize);
                m_ockFile.read(m_downloadList.data(), static_cast<std::streamsize>(entrySize));
                size_t got = static_cast<size_t>(m_ockFile.gcount());
                m_downloadList.resize(got);
                m_ockFile.seekg(static_cast<std::streamoff>((blocks << 9) - got), std::ios::cur);
            } else {
                m_ockFile.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
            }
            cursor = static_cast<uint64_t>(m_ockFile.tellg());
            continue;
        }

        if (EndsWithIgnoreCase(entryName, "PIT")) {
            m_pitFromTar = true;
            m_config.rePartition = true;
            m_pitTarPath = filePath;
            m_tarPitOffset = static_cast<uint64_t>(m_ockFile.tellg());
            ParseTarOctal32(hdr.size, &m_tarPitSize);
            uint64_t blocks = (m_tarPitSize >> 9) + ((m_tarPitSize % 512) ? 1 : 0);
            m_ockFile.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
            cursor = static_cast<uint64_t>(m_ockFile.tellg());
            m_ockPitSize = m_tarPitSize;
            m_ockPitOffset = m_tarPitOffset;
        } else {
            OdinPartitionItem item{};
            item.tarDataOffset = static_cast<uint64_t>(m_ockFile.tellg());
            ParseTarSize64(reinterpret_cast<const uint8_t*>(hdr.size), &item.rawFileSize);
            item.uncompressedSize = item.rawFileSize;
            item.flashFilename = entryName;

            m_totalBytes += item.uncompressedSize;
            m_slotPartitions[slotIdx].push_back(std::move(item));

            uint64_t blocks = (item.rawFileSize / 512ull) + ((item.rawFileSize % 512ull) ? 1ull : 0ull);
            m_ockFile.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
            cursor = static_cast<uint64_t>(m_ockFile.tellg());
        }
    }
    return true;
}

// 0x42EF40
bool DownloadEngine::ParseTarFile(const std::filesystem::path& filePath, int slotIdx) {
    if (slotIdx < 0 || slotIdx >= SLOT_COUNT) {
        return false;
    }

    auto processTarStream = [&](std::istream& file, uint64_t startOff, uint64_t endOff) -> bool {
        file.clear();
        file.seekg(static_cast<std::streamoff>(startOff), std::ios::beg);
        uint64_t pos = startOff;

        while (pos < endOff) {
            TarHeader hdr{};
            if (!file.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) {
                break;
            }
            if (hdr.name[0] == '\0') {
                break;
            }

            std::string entryName = SafeCString(hdr.name, sizeof(hdr.name));
            if (ManifestVerifier::IsMetaDataPath(entryName)) {
                uint32_t entrySize = 0;
                ParseTarOctal32(hdr.size, &entrySize);
                uint64_t blocks = (entrySize >> 9) + ((entrySize % 512) ? 1 : 0);
                if (EndsWithIgnoreCase(entryName, "download-list.txt")) {
                    m_downloadList.resize(entrySize);
                    file.read(m_downloadList.data(), static_cast<std::streamsize>(entrySize));
                    size_t got = static_cast<size_t>(file.gcount());
                    m_downloadList.resize(got);
                    file.seekg(static_cast<std::streamoff>((blocks << 9) - got), std::ios::cur);
                } else {
                    file.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
                }
                pos = static_cast<uint64_t>(file.tellg());
                continue;
            }

            if (EndsWithIgnoreCase(entryName, "PIT")) {
                m_pitFromTar = true;
                m_config.rePartition = true;
                m_pitTarPath = filePath;
                m_tarPitOffset = static_cast<uint64_t>(file.tellg());
                ParseTarOctal32(hdr.size, &m_tarPitSize);
                uint64_t blocks = (m_tarPitSize >> 9) + ((m_tarPitSize % 512) ? 1 : 0);
                file.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
                pos = static_cast<uint64_t>(file.tellg());
                m_ockPitSize = m_tarPitSize;
                m_ockPitOffset = m_tarPitOffset;
            } else {
                OdinPartitionItem item{};
                item.tarDataOffset = static_cast<uint64_t>(file.tellg());
                ParseTarSize64(reinterpret_cast<const uint8_t*>(hdr.size), &item.rawFileSize);

                if (EndsWithIgnoreCase(entryName, ".lz4")) {
                    auto lz4 = std::make_unique<Lz4Frame>();
                    if (!lz4->ParseHeader(file)) {
                        m_observer.OnLogMessage(m_comPort, L"FAIL! LZ4 is invalid");
                        return false;
                    }
                    item.isLz4 = true;
                    item.uncompressedSize = lz4->GetContentSize();
                    item.lz4Info = std::move(lz4);
                    entryName.resize(entryName.size() - 4);
                } else {
                    item.isLz4 = false;
                    item.uncompressedSize = item.rawFileSize;
                }

                item.flashFilename = entryName;
                const uint64_t rawSize = item.rawFileSize;

                if (EqualsIgnoreCase(entryName, "UFS_Header.bin")) {
                    m_observer.OnLogMessage(m_comPort, L"Ignore UFS_Header.bin");
                } else {
                    m_totalBytes += item.uncompressedSize;
                    m_slotPartitions[slotIdx].push_back(std::move(item));
                }

                uint64_t blocks = (rawSize / 512ull) + ((rawSize % 512ull) ? 1ull : 0ull);
                file.seekg(static_cast<std::streamoff>(blocks << 9), std::ios::cur);
                pos = static_cast<uint64_t>(file.tellg());
            }
        }
        return true;
    };

    if (m_oneClickMode) {
        return processTarStream(
            m_ockFile,
            m_ockSlots[slotIdx].offset,
            m_ockSlots[slotIdx].offset + m_ockSlots[slotIdx].size);
    }

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
        return false;
    }

    const uint64_t fileLen = static_cast<uint64_t>(file.tellg());
    return processTarStream(file, 0, fileLen);
}

// 0x430460
bool DownloadEngine::ParseTarMd5File(const std::filesystem::path& filePath, int slotIdx) {
    if (m_oneClickMode) {
        if (slotIdx < 0 || slotIdx >= SLOT_COUNT) {
            return false;
        }
        if (!m_config.isStartMode) {
            if (!VerifyFileMd5Stream(m_ockFile, filePath, m_ockSlots[slotIdx].offset, m_ockSlots[slotIdx].size)) {
                return false;
            }
        }
        return ParseTarFile(filePath, slotIdx);
    }

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
        return false;
    }

    const uint64_t totalSize = static_cast<uint64_t>(file.tellg());
    if (!m_config.isStartMode) {
        if (!VerifyFileMd5Stream(file, filePath, 0, totalSize)) {
            return false;
        }
    }
    file.close();
    return ParseTarFile(filePath, slotIdx);
}

// 0x434170
bool DownloadEngine::AnalyzeFiles() {
    m_observer.OnLogMessage(m_comPort, L"File analysis..");
    m_modelName.clear();
    m_blacklist.clear();
    m_downloadList.clear();
    m_totalBytes = 0;
    m_bytesTransferred = 0;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        m_slotPartitions[s].clear();
    }

    m_checkDevInfo = true;
    if (ManifestVerifier::MatchesModelBypassMarker(
            m_config.modelBypassMarker.data(),
            m_config.modelBypassMarker.size())) {
        m_checkDevInfo = false;
    }

    if (m_oneClickMode) {
        for (int s = 0; s < SLOT_COUNT; ++s) {
            if (m_ockSlots[s].size != 0) {
                if (m_checkDevInfo && !VerifyOckManifest(s)) {
                    if (m_config.strictVerification) {
                        m_observer.OnLogMessage(m_comPort, L"FAIL! Manifest verification failed");
                        return false;
                    }
                    m_checkDevInfo = false;
                }
                bool ok = false;
                switch (m_ockSlots[s].type) {
                    case 1: ok = ParseTarFile(m_exeOrOckPath, s); break;
                    case 3: ok = ParseTarMd5File(m_exeOrOckPath, s); break;
                    case 4: ok = ParseOckStream(m_exeOrOckPath, s); break;
                    default: break;
                }
                if (!ok) {
                    return false;
                }
                m_config.enableSlot[s] = true;
            }
        }
    } else {
        for (int i = 0; i < SLOT_COUNT; ++i) {
            if (!m_config.enableSlot[i]) {
                continue;
            }
            const std::filesystem::path& path = m_config.slotPaths[i];
            std::wstring pathW = path.wstring();

            if (m_checkDevInfo && !VerifyTarManifest(i)) {
                if (m_config.strictVerification) {
                    m_observer.OnLogMessage(m_comPort, L"FAIL! Manifest verification failed");
                    return false;
                }
                m_checkDevInfo = false;
            }

            bool ok = false;
            if (EndsWithIgnoreCaseW(pathW, L".tar")) {
                ok = ParseTarFile(path, i);
            } else if (EndsWithIgnoreCaseW(pathW, L".md5")) {
                ok = ParseTarMd5File(path, i);
            } else {
                return false;
            }
            if (!ok) {
                return false;
            }
        }
    }

    if (!m_downloadList.empty()) {
        std::vector<std::string> allowList;
        std::istringstream iss(m_downloadList);
        std::string tok;
        while (std::getline(iss, tok)) {
            while (!tok.empty() && (tok.back() == '\r' || tok.back() == ' ')) {
                tok.pop_back();
            }
            if (!tok.empty()) {
                allowList.push_back(std::move(tok));
            }
        }
        m_observer.OnLogMessage(m_comPort, L"skip file list for home binary");

        for (int s = 0; s < SLOT_COUNT; ++s) {
            if (!m_config.enableSlot[s]) {
                continue;
            }
            auto& vec = m_slotPartitions[s];
            for (auto it = vec.begin(); it != vec.end();) {
                bool keep = it->flashFilename.empty();
                for (const std::string& allowed : allowList) {
                    if (it->flashFilename == allowed) {
                        keep = true;
                        break;
                    }
                }
                if (!keep) {
                    m_totalBytes -= it->uncompressedSize;
                    m_observer.OnLogMessage(m_comPort, AsciiToWide(it->flashFilename));
                    it = vec.erase(it);
                } else {
                    ++it;
                }
            }
        }
        m_observer.OnLogMessage(m_comPort, L"Home Binary Download");
    }

    LogFormatted(L"Total Binary size: %llu M", static_cast<unsigned long long>(m_totalBytes / 0x100000ull));
    return true;
}

// 0x434D50
bool DownloadEngine::StepSetupConnection() {
    m_observer.OnLogMessage(m_comPort, L"SetupConnection..");
    if (!m_transport.OpenPort(m_comPort)) {
        ReportError(OdinErrorCode::OpenCom, L"Can't open the serial(COM) port.", 0, 0);
        return false;
    }

    if (!m_transport.Write("ODIN", 5, nullptr, m_useDelay)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    char reply[8]{};
    if (!m_transport.Read(reply, 4, nullptr, m_useDelay)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }
    return std::strcmp("LOKE", reply) == 0;
}

// 0x434FB0
bool DownloadEngine::StepInitializeSession() {
    m_observer.OnLogMessage(m_comPort, L"Initialzation..");

    m_protocolVersion = 5;
    int32_t sessionRes = SendCommand(RQT_SESSION, 0, &m_protocolVersion, 1, nullptr, nullptr, true);
    if (sessionRes == static_cast<int32_t>(0x80000000u)) {
        return false;
    }

    m_protoMajor = (sessionRes & 0xFF00) >> 8;
    m_protoMinor = sessionRes & 0xFF;
    m_protocolVersion = (sessionRes & 0xFFFF0000) >> 16;

    if (m_protocolVersion >= 2) {
        m_packetSize = (m_config.packetSize < 0x20000) ? 0x100000u : static_cast<uint32_t>(m_config.packetSize);
        int32_t pktArg = static_cast<int32_t>(m_packetSize);
        if (SendCommand(RQT_SESSION, 5, &pktArg, 1, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            return false;
        }
        if (m_protocolVersion >= 3 && (sessionRes & 0x8000) != 0) {
            m_supportsCompressedXmit = true;
        }
    }

    m_rebootDelaySec = m_config.fResetTime ? m_config.factoryResetTimeSec : 1;

    if (!m_config.deviceInfoOnly) {
        int32_t totalArgs[2] = {
            static_cast<int32_t>(m_totalBytes & 0xFFFFFFFFull),
            static_cast<int32_t>(m_totalBytes >> 32)
        };
        if (SendCommand(RQT_SESSION, 2, totalArgs, 2, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            return false;
        }
    }

    if (m_config.flashLock) {
        int32_t lockArg = 1;
        m_observer.OnLogMessage(m_comPort, L"Send lock information..");
        if (SendCommand(RQT_SESSION, 3, &lockArg, 1, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::LockFail, L"Lock operation failed.", 8, 0);
            return false;
        }
    }

    return true;
}

// 0x435AD0
bool DownloadEngine::StepVerifyDeviceInfo() {
    if (m_protocolVersion < 4) {
        return true;
    }
    if (ManifestVerifier::MatchesModelBypassMarker(
            m_config.modelBypassMarker.data(),
            m_config.modelBypassMarker.size())) {
        return true;
    }

    int32_t devInfoLen = SendCommand(RQT_DEVINFO, 0, nullptr, 0, nullptr, nullptr, true);
    if (devInfoLen <= 0 || devInfoLen > 16 * 1024 * 1024 || (devInfoLen % 500) != 0) {
        ReportError(OdinErrorCode::FailDeviceInfo, L"FAIL! (DeviceInfo)", 12, 0);
        return false;
    }

    std::vector<uint8_t> devInfoBuf(static_cast<size_t>(devInfoLen));
    int chunks = devInfoLen / 500;
    for (int32_t i = 0; i < chunks; ++i) {
        if (SendCommand(RQT_DEVINFO, 1, &i, 1, nullptr, nullptr, false) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
        if (!m_transport.Read(devInfoBuf.data() + static_cast<size_t>(500) * i, 500, nullptr, m_useDelay)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
    }

    if (SendCommand(RQT_DEVINFO, 2, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    return ValidateDeviceInfo(devInfoBuf.data(), devInfoBuf.size());
}

// 0x435240
bool DownloadEngine::StepSetPit() {
    if (!m_config.rePartition) {
        return true;
    }

    m_observer.OnPortProgress(m_comPort, L"Set Partition", m_bytesTransferred);
    std::vector<uint8_t> pitBuf;

    m_observer.OnLogMessage(m_comPort, L"Set PIT file..");
    m_observer.OnLogMessage(m_comPort, L"DO NOT TURN OFF TARGET!!");

    if (m_oneClickMode) {
        pitBuf.resize(static_cast<size_t>(m_ockPitSize));
        m_ockFile.clear();
        m_ockFile.seekg(static_cast<std::streamoff>(m_ockPitOffset), std::ios::beg);
        if (!m_ockFile.read(reinterpret_cast<char*>(pitBuf.data()), static_cast<std::streamsize>(m_ockPitSize))) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }
    } else if (!m_config.pitPath.empty()) {
        std::ifstream file(m_config.pitPath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }
        std::streamoff len = file.tellg();
        pitBuf.resize(static_cast<size_t>(len));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(pitBuf.data()), len)) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }
    } else if (m_pitFromTar) {
        std::ifstream file(m_pitTarPath, std::ios::binary);
        if (!file.is_open()) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }
        pitBuf.resize(m_tarPitSize);
        file.seekg(static_cast<std::streamoff>(m_tarPitOffset), std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(pitBuf.data()), static_cast<std::streamsize>(m_tarPitSize))) {
            ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
            return false;
        }
    } else {
        ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
        return false;
    }

    if (SendCommand(RQT_PIT, 0, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    int32_t pitLenArg = static_cast<int32_t>(pitBuf.size());
    if (SendCommand(RQT_PIT, 2, &pitLenArg, 1, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    if (!TransmitPacketWithAck(pitBuf.data(), static_cast<uint32_t>(pitBuf.size()))) {
        ReportError(OdinErrorCode::RepartitionFail, L"Re-Partition operation failed.", 4, 0);
        return false;
    }

    if (SendCommand(RQT_PIT, 3, &pitLenArg, 1, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::RepartitionFail, L"Re-Partition operation failed.", 4, 0);
        return false;
    }
    return true;
}

// 0x435750
bool DownloadEngine::StepGetPitForMapping() {
    if (m_config.nandErase) {
        m_observer.OnLogMessage(m_comPort, L"Erase...");
        int32_t eraseSectors = SendCommand(RQT_SESSION, 7, nullptr, 0, nullptr, nullptr, true);
        if (eraseSectors == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 9, 0);
            return false;
        }
        m_eraseSectorCount = eraseSectors;
        LogFormatted(L"ERASE_SECTOR: %d", m_eraseSectorCount);
    }

    m_observer.OnLogMessage(m_comPort, L"Get PIT for mapping..");
    int32_t pitSize = SendCommand(RQT_PIT, 1, nullptr, 0, nullptr, nullptr, true);
    if (pitSize <= 0 || pitSize > 16 * 1024 * 1024) {
        ReportError(OdinErrorCode::NoPit, L"There is no PIT partition.", 7, 0);
        return false;
    }

    std::vector<uint8_t> pitBuf(static_cast<size_t>(pitSize));
    int chunks = (pitSize - 1) / 500 + 1;
    for (int32_t i = 0; i < chunks; ++i) {
        if (SendCommand(RQT_PIT, 2, &i, 1, nullptr, nullptr, false) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
        uint32_t toRead = (pitSize - 500 * i <= 500) ? static_cast<uint32_t>(pitSize - 500 * i) : 500u;
        if (!m_transport.Read(pitBuf.data() + static_cast<size_t>(500) * i, toRead, nullptr, m_useDelay)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
            return false;
        }
    }

    if (SendCommand(RQT_PIT, 3, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    return ParsePitMapping(pitBuf.data(), pitBuf.size());
}

// 0x435DE0
bool DownloadEngine::StepFlashPartitions() {
    m_observer.OnPortStart(m_comPort, L"Firmware update start..", m_totalBytes);
    m_observer.OnPortStart(m_comPort, L"NAND Write Start!! ", m_totalBytes);

    if (!m_useDelay) {
        m_observer.OnLogMessage(m_comPort, L"SingleDownload.");
    }

    if (m_oneClickMode) {
        for (int s = 0; s < SLOT_COUNT; ++s) {
            if (m_ockSlots[s].size != 0) {
                if (!SendSlotPartitions(m_ockFile, m_slotPartitions[s])) {
                    return false;
                }
            }
        }
    } else {
        for (int i = 0; i < SLOT_COUNT; ++i) {
            if (!m_config.enableSlot[i]) {
                continue;
            }
            std::ifstream file(m_config.slotPaths[i], std::ios::binary);
            if (!file.is_open()) {
                ReportError(OdinErrorCode::OpenFile, L"Can't open the specified file.", 1, 0);
                return false;
            }
            if (!SendSlotPartitions(file, m_slotPartitions[i])) {
                return false;
            }
        }
    }
    return true;
}

// 0x436180
bool DownloadEngine::StepCloseAndReboot() {
    if (m_config.rtnForSprint) {
        if (m_interStepDelayMs > 0) {
            ::Sleep(2000);
        }
        m_observer.OnLogMessage(m_comPort, L"RTN for Sprint");
        if (SendCommand(RQT_SESSION, 10, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
            ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 13, 0);
            return false;
        }
        if (m_interStepDelayMs > 0) {
            ::Sleep(1000);
        }
    }

    m_observer.OnLogMessage(m_comPort, L"RQT_CLOSE !!");
    if (SendCommand(RQT_CLOSE, 0, nullptr, 0, nullptr, nullptr, true) == static_cast<int32_t>(0x80000000u)) {
        ReportError(OdinErrorCode::WriteFail, L"Complete(Write) operation failed.", 2, 0);
        return false;
    }

    m_observer.OnLogMessage(m_comPort, L"RES OK !!");
    m_observer.OnPortEvent(m_comPort, ODIN_EVT_RESET, {});

    if (m_config.autoReboot) {
        SendCommand(RQT_CLOSE, 1, nullptr, 0, nullptr, nullptr, true);
    }

    m_transport.ClosePort();
    if (m_interStepDelayMs > 0) {
        ::Sleep(static_cast<DWORD>(1000 * m_rebootDelaySec));
    }
    m_observer.OnPortComplete(m_comPort, L"Completed..");
    return true;
}

} // namespace odin

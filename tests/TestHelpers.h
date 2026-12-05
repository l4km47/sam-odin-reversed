#pragma once

#include "IOdinObserver.h"
#include "ISerialTransport.h"
#include "MD5.h"
#include "Structures.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <lz4.h>
#include <string>
#include <vector>
#include <windows.h>
#include <zlib.h>

namespace odin::test {

class TempDir {
public:
    TempDir() {
        static std::atomic<uint64_t> counter{ 0 };
        auto base = std::filesystem::temp_directory_path();
        auto pid = static_cast<uint64_t>(::GetCurrentProcessId());
        auto id = ++counter;
        m_path = base / ("sam_odin_test_" + std::to_string(pid) + "_" + std::to_string(id));
        std::filesystem::create_directories(m_path);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(m_path, ec);
    }

    const std::filesystem::path& Path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

struct TarEntryInput {
    std::string          name;
    std::vector<uint8_t> data;
};

inline std::vector<uint8_t> BuildTarBytes(const std::vector<TarEntryInput>& entries) {
    std::vector<uint8_t> out;
    for (const auto& entry : entries) {
        TarHeader hdr{};
        std::strncpy(hdr.name, entry.name.c_str(), sizeof(hdr.name) - 1);
        std::snprintf(hdr.mode, sizeof(hdr.mode), "%07o", 0644);
        std::snprintf(hdr.uid, sizeof(hdr.uid), "%07o", 0);
        std::snprintf(hdr.gid, sizeof(hdr.gid), "%07o", 0);
        std::snprintf(hdr.size, sizeof(hdr.size), "%011llo", static_cast<unsigned long long>(entry.data.size()));
        std::snprintf(hdr.mtime, sizeof(hdr.mtime), "%011o", 0);
        std::memset(hdr.chksum, ' ', sizeof(hdr.chksum));
        hdr.typeflag = '0';
        std::memcpy(hdr.magic, "ustar ", 6);
        hdr.version[0] = ' ';
        hdr.version[1] = '\0';

        uint32_t sum = 0;
        const uint8_t* raw = reinterpret_cast<const uint8_t*>(&hdr);
        for (size_t i = 0; i < sizeof(hdr); ++i) {
            sum += raw[i];
        }
        std::snprintf(hdr.chksum, sizeof(hdr.chksum), "%06o", sum);
        hdr.chksum[7] = ' ';

        out.insert(out.end(), raw, raw + sizeof(hdr));
        out.insert(out.end(), entry.data.begin(), entry.data.end());
        size_t rem = entry.data.size() % 512;
        if (rem != 0) {
            out.insert(out.end(), 512 - rem, 0);
        }
    }
    // Two 512-byte zero blocks for TAR EOF
    out.insert(out.end(), 1024, 0);
    return out;
}

inline void WriteBytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

inline std::vector<uint8_t> ReadBytes(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    auto sz = static_cast<size_t>(ifs.tellg());
    std::vector<uint8_t> out(sz);
    ifs.seekg(0, std::ios::beg);
    if (sz > 0) {
        ifs.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(sz));
    }
    return out;
}

inline std::filesystem::path WriteTarMd5File(
    const std::filesystem::path& dir,
    const std::string& filename,
    const std::vector<TarEntryInput>& entries) {
    std::vector<uint8_t> tarBytes = BuildTarBytes(entries);
    std::string hex = MD5::ComputeBufferMD5(tarBytes.data(), tarBytes.size());
    for (char& c : hex) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    std::string baseTarName = filename;
    if (baseTarName.size() > 4 && baseTarName.substr(baseTarName.size() - 4) == ".md5") {
        baseTarName.resize(baseTarName.size() - 4);
    }
    std::string trailer = hex + "  " + baseTarName + "\n";

    std::vector<uint8_t> combined = std::move(tarBytes);
    combined.insert(combined.end(), trailer.begin(), trailer.end());

    auto fullPath = dir / filename;
    WriteBytes(fullPath, combined);
    return fullPath;
}

// Builds a minimal Odin-compatible LZ4 frame (FLG = 0x68: version 01, B.Indep=1, C.Size=1; BD = 0x40 = 64KB)
inline std::vector<uint8_t> BuildOdinLz4Frame(const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> frame;
    const uint32_t magic = 0x184D2204u;
    const uint8_t flg = 0x68u; // B.Indep(0x20) | C.Size(0x08) | Version 01(0x40)
    const uint8_t bd = '@';    // 0x40 -> 64 KB
    const uint64_t contentSize = payload.size();
    const uint8_t hc = 0;

    auto pushBytes = [&](const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        frame.insert(frame.end(), b, b + n);
    };
    pushBytes(&magic, 4);
    frame.push_back(flg);
    frame.push_back(bd);
    pushBytes(&contentSize, 8);
    frame.push_back(hc);

    size_t offset = 0;
    constexpr size_t kBlockCap = 0x10000u;
    while (offset < payload.size()) {
        size_t chunk = std::min(kBlockCap, payload.size() - offset);
        std::vector<char> comp(static_cast<size_t>(LZ4_compressBound(static_cast<int>(chunk))));
        int compLen = LZ4_compress_default(
            reinterpret_cast<const char*>(payload.data() + offset),
            comp.data(),
            static_cast<int>(chunk),
            static_cast<int>(comp.size()));
        uint32_t blkSize = static_cast<uint32_t>(compLen);
        pushBytes(&blkSize, 4);
        pushBytes(comp.data(), static_cast<size_t>(compLen));
        offset += chunk;
    }

    const uint32_t endMark = 0;
    pushBytes(&endMark, 4);
    return frame;
}

inline std::vector<uint8_t> BuildGzipBytes(const std::vector<uint8_t>& payload) {
    z_stream strm{};
    deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY);

    std::vector<uint8_t> out(payload.size() + 128);
    strm.next_in = const_cast<Bytef*>(payload.data());
    strm.avail_in = static_cast<uInt>(payload.size());
    strm.next_out = out.data();
    strm.avail_out = static_cast<uInt>(out.size());
    deflate(&strm, Z_FINISH);
    out.resize(strm.total_out);
    deflateEnd(&strm);
    return out;
}

inline std::vector<uint8_t> BuildPitBytes(const std::vector<PitRawEntry>& entries) {
    PitFileHeader hdr{};
    hdr.magic = 0x12349876u;
    hdr.entryCount = static_cast<int32_t>(entries.size());

    std::vector<uint8_t> out(sizeof(PitFileHeader) + entries.size() * sizeof(PitRawEntry), 0);
    std::memcpy(out.data(), &hdr, sizeof(hdr));
    if (!entries.empty()) {
        std::memcpy(out.data() + sizeof(PitFileHeader), entries.data(), entries.size() * sizeof(PitRawEntry));
    }
    return out;
}

class RecordingObserver : public IOdinObserver {
public:
    void OnPortStart(int comPort, const std::wstring& message, uint64_t totalBytes) override {
        logs.push_back(message);
        startedPorts.push_back({ comPort, totalBytes });
    }
    void OnPortProgress(int, const std::wstring& partitionLabel, uint64_t bytesTransferred) override {
        progressUpdates.push_back({ partitionLabel, bytesTransferred });
    }
    void OnPortError(int, OdinErrorCode code, const std::wstring& message, int, int) override {
        errors.push_back({ code, message });
    }
    void OnPortComplete(int comPort, const std::wstring& message) override {
        completedPorts.push_back(comPort);
        logs.push_back(message);
    }
    void OnPortEvent(int, OdinPortEvent eventCode, const std::wstring&) override {
        events.push_back(eventCode);
    }
    void OnLogMessage(int, const std::wstring& message) override {
        logs.push_back(message);
    }
    void OnAlert(const std::wstring&, const std::wstring& message) override {
        alerts.push_back(message);
    }

    std::vector<std::wstring>                          logs;
    std::vector<std::pair<int, uint64_t>>              startedPorts;
    std::vector<std::pair<std::wstring, uint64_t>>     progressUpdates;
    std::vector<std::pair<OdinErrorCode, std::wstring>> errors;
    std::vector<int>                                   completedPorts;
    std::vector<OdinPortEvent>                         events;
    std::vector<std::wstring>                          alerts;
};

class MockSerialTransport : public ISerialTransport {
public:
    using WriteHandler = std::function<void(const std::vector<uint8_t>& written, std::deque<uint8_t>& rxQueue)>;

    explicit MockSerialTransport(WriteHandler handler)
        : m_handler(std::move(handler)) {}

    bool OpenPort(int comPort) override {
        m_openedPort = comPort;
        m_open = true;
        return true;
    }

    bool ClosePort() override {
        m_open = false;
        return true;
    }

    bool IsOpen() const override { return m_open; }

    bool Write(const void* data, uint32_t len, uint32_t* /*outErr*/, bool /*delay5ms*/) override {
        if (!m_open) {
            return false;
        }
        const auto* ptr = static_cast<const uint8_t*>(data);
        std::vector<uint8_t> pkt(ptr, ptr + len);
        sentWrites.push_back(pkt);
        if (m_handler) {
            m_handler(pkt, m_rxQueue);
        }
        return true;
    }

    bool Read(void* data, uint32_t len, uint32_t* outBytesRead, bool /*delay10ms*/) override {
        if (!m_open || m_rxQueue.size() < len) {
            return false;
        }
        auto* dst = static_cast<uint8_t*>(data);
        for (uint32_t i = 0; i < len; ++i) {
            dst[i] = m_rxQueue.front();
            m_rxQueue.pop_front();
        }
        if (outBytesRead) {
            *outBytesRead = len;
        }
        return true;
    }

    int                               m_openedPort{ 0 };
    bool                              m_open{ false };
    std::deque<uint8_t>               m_rxQueue;
    std::vector<std::vector<uint8_t>> sentWrites;
    WriteHandler                      m_handler;
};

} // namespace odin::test

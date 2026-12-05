#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>
#include <zlib.h>

namespace odin {

class GunzipJob {
public:
    using ProgressCallback = std::function<void(int percent)>;

    GunzipJob() = default;

    // Decompresses a .gz or .Z file to `outPath`. Returns true on success.
    bool Decompress(
        const std::filesystem::path& inPath,
        const std::filesystem::path& outPath,
        const ProgressCallback& onProgress = {},
        std::atomic<bool>* cancelFlag = nullptr,
        bool deleteInputOnSuccess = false);

private:
    struct InputState {
        GunzipJob* job{ nullptr };
        int        fd{ -1 };
        uint8_t*   buffer{ nullptr };
    };

    struct OutputState {
        int      fd{ -1 };
        int      doCrc{ 0 };
        uint32_t crc{ 0 };
        uint32_t totalOut{ 0 };
    };

    void ResetProgress();
    void UpdateProgress(uint64_t bytesReadDelta);
    static unsigned ReadChunk(void* inDesc, unsigned char** outBuf);
    static int      WriteChunk(void* outDesc, unsigned char* buf, unsigned len);
    int NextByte(unsigned& availIn, const uint8_t*& nextIn, InputState* inState);
    int UnLzw(unsigned availIn, const uint8_t* nextIn, InputState* inState, int outFd, z_stream* strm);
    int Lunpipe(z_stream* strm, int inFd, int outFd);

    uint64_t              m_fileSize{ 0 };
    uint64_t              m_bytesRead{ 0 };
    int                   m_lastPercent{ -1 };
    ProgressCallback      m_onProgress;
    std::atomic<bool>*    m_cancelFlag{ nullptr };
    std::vector<uint8_t>  m_strBuf;
    std::vector<uint8_t>  m_suffix;
    std::vector<uint16_t> m_prefix;
    std::vector<uint8_t>  m_outBuf;
    std::vector<uint8_t>  m_inBuf;
    std::vector<uint8_t>  m_window;
};

} // namespace odin

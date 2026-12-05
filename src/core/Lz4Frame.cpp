#include "Lz4Frame.h"

#include <cstring>
#include <lz4.h>
#include <memory>
#include <vector>

namespace odin {

// 0x404AF0
bool Lz4Frame::ParseHeader(std::istream& stream) {
#pragma pack(push, 1)
    struct RawLz4Header {
        uint32_t magic;
        uint8_t  flg;
        uint8_t  bd;
        uint64_t contentSize;
        uint8_t  reserved[5];
    };
#pragma pack(pop)

    std::streampos origPos = stream.tellg();
    RawLz4Header raw{};
    if (!stream.read(reinterpret_cast<char*>(&raw), sizeof(raw))) {
        stream.clear();
        stream.seekg(origPos);
        return false;
    }
    stream.seekg(origPos);

    if (raw.magic != 0x184D2204u) {
        return false;
    }

    // Odin requires the Content Size flag (bit 3) to be present in LZ4 frames
    if ((raw.flg & 0x08u) == 0) {
        return false;
    }

    uint32_t maxBlock = 0;
    switch (raw.bd) {
        case '@': maxBlock = 0x10000u;  break; // 64 KB (BD=0x40)
        case 'P': maxBlock = 0x40000u;  break; // 256 KB (BD=0x50)
        case '`': maxBlock = 0x100000u; break; // 1 MB (BD=0x60)
        default:  return false;
    }

    m_info.headerSize = 7 + 8; // magic(4) + FLG(1) + BD(1) + HC(1) + contentSize(8)
    if ((raw.flg & 0x01u) != 0) {
        m_info.headerSize += 4; // DictID
    }
    m_info.hasBlockChecksum = (raw.flg & 0x10u) != 0;
    m_info.hasIndependentBlocks = (raw.flg & 0x20u) != 0;
    m_info.maxBlockSize = maxBlock;
    m_info.contentSize = raw.contentSize;
    return true;
}

// 0x404C30
bool Lz4Frame::DecompressChunk(std::istream& stream, void* dst, uint32_t dstLen) {
    if (!dst && dstLen > 0) {
        return false;
    }
    if (m_info.maxBlockSize == 0 || m_info.maxBlockSize > 0x400000u) {
        return false;
    }

    // Worst-case compressed block bound plus room for block headers
    const int maxCompressedCap = LZ4_compressBound(static_cast<int>(m_info.maxBlockSize));
    std::vector<char> tempBuf(static_cast<size_t>(maxCompressedCap));
    char* outPtr = static_cast<char*>(dst);
    uint32_t produced = 0;

    std::unique_ptr<LZ4_streamDecode_t, decltype(&LZ4_freeStreamDecode)> decStream(
        m_info.hasIndependentBlocks ? nullptr : LZ4_createStreamDecode(),
        &LZ4_freeStreamDecode);

    while (produced < dstLen) {
        uint32_t blockSizeRaw = 0;
        if (!stream.read(reinterpret_cast<char*>(&blockSizeRaw), sizeof(blockSizeRaw))) {
            return false;
        }

        bool isUncompressed = (blockSizeRaw & 0x80000000u) != 0;
        uint32_t blockSize = blockSizeRaw & 0x7FFFFFFFu;

        if (blockSize == 0) {
            break; // EndMark
        }

        if (isUncompressed) {
            if (blockSize > dstLen - produced || blockSize > m_info.maxBlockSize) {
                return false;
            }
            if (!stream.read(outPtr + produced, static_cast<std::streamsize>(blockSize))) {
                return false;
            }
            produced += blockSize;
        } else {
            if (blockSize > static_cast<uint32_t>(maxCompressedCap)) {
                return false;
            }
            if (!stream.read(tempBuf.data(), static_cast<std::streamsize>(blockSize))) {
                return false;
            }
            uint32_t outCap = dstLen - produced;
            if (outCap > m_info.maxBlockSize) {
                outCap = m_info.maxBlockSize;
            }
            int decoded = 0;
            if (m_info.hasIndependentBlocks || !decStream) {
                decoded = LZ4_decompress_safe(
                    tempBuf.data(),
                    outPtr + produced,
                    static_cast<int>(blockSize),
                    static_cast<int>(outCap));
            } else {
                decoded = LZ4_decompress_safe_continue(
                    decStream.get(),
                    tempBuf.data(),
                    outPtr + produced,
                    static_cast<int>(blockSize),
                    static_cast<int>(outCap));
            }
            if (decoded < 0) {
                return false;
            }
            produced += static_cast<uint32_t>(decoded);
        }

        if (m_info.hasBlockChecksum) {
            uint32_t checksum = 0;
            if (!stream.read(reinterpret_cast<char*>(&checksum), sizeof(checksum))) {
                return false;
            }
        }
    }

    return produced == dstLen;
}

// 0x404D60
int64_t Lz4Frame::MeasureCompressedChunk(std::istream& stream, uint32_t dstLen) {
    if (m_info.maxBlockSize == 0) {
        return -1;
    }

    std::streampos startPos = stream.tellg();
    int64_t compressedBytes = 0;
    uint64_t uncompressedBytes = 0;

    while (uncompressedBytes < dstLen) {
        uint32_t blockSizeRaw = 0;
        if (!stream.read(reinterpret_cast<char*>(&blockSizeRaw), sizeof(blockSizeRaw))) {
            stream.clear();
            stream.seekg(startPos);
            return -1;
        }
        uint32_t blockSpan = blockSizeRaw & 0x7FFFFFFFu;
        if (blockSpan == 0) {
            compressedBytes += 4;
            break;
        }
        if (m_info.hasBlockChecksum) {
            blockSpan += 4;
        }
        stream.seekg(static_cast<std::streamoff>(blockSpan), std::ios::cur);
        if (!stream.good()) {
            stream.clear();
            stream.seekg(startPos);
            return -1;
        }
        compressedBytes += static_cast<int64_t>(blockSpan) + 4;
        uncompressedBytes += m_info.maxBlockSize;
    }

    stream.seekg(startPos);
    return compressedBytes;
}

} // namespace odin

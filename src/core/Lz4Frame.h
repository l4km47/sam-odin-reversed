#pragma once

#include "Structures.h"
#include <cstdint>
#include <istream>

namespace odin {

class Lz4Frame {
public:
    Lz4Frame() = default;

    bool ParseHeader(std::istream& stream);
    bool DecompressChunk(std::istream& stream, void* dst, uint32_t dstLen);
    int64_t MeasureCompressedChunk(std::istream& stream, uint32_t dstLen);

    uint16_t GetHeaderSize() const { return m_info.headerSize; }
    uint64_t GetContentSize() const { return m_info.contentSize; }
    uint32_t GetMaxBlockSize() const { return m_info.maxBlockSize; }
    bool     HasBlockChecksum() const { return m_info.hasBlockChecksum; }

private:
    Lz4FrameInfo m_info{};
};

} // namespace odin

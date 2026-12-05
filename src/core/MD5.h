#pragma once

#include <cstddef>
#include <cstdint>
#include <istream>
#include <string>

namespace odin {

struct MD5Context {
    uint32_t state[4]{};
    uint32_t count[2]{};
    uint8_t  buffer[64]{};
};

class MD5 {
public:
    MD5() = default;
    ~MD5() = default;

    // Reads `totalBytes` from `stream` and returns uppercase 32-char hex digest.
    // Returns empty string on I/O failure or premature EOF.
    static std::string ComputeStreamMD5(std::istream& stream, uint64_t totalBytes, size_t chunkSize = 0x100000);

    // Computes uppercase 32-char hex digest for an in-memory buffer.
    static std::string ComputeBufferMD5(const void* data, size_t len);

    static void Init(MD5Context* ctx);
    static void Update(MD5Context* ctx, const void* input, uint32_t inputLen);
    static void Final(uint8_t digest[16], MD5Context* ctx);

private:
    static void Transform(uint32_t state[4], const uint8_t block[64]);
    static void Encode(uint8_t* output, const uint32_t* input, uint32_t len);
    static void Decode(uint32_t* output, const uint8_t* input, uint32_t len);
};

} // namespace odin

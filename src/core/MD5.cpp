#include "MD5.h"
#include "Constants.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace odin {

namespace {

inline uint32_t RotateLeft(uint32_t x, uint32_t n) {
    return (x << n) | (x >> (32 - n));
}

inline uint32_t F(uint32_t x, uint32_t y, uint32_t z) { return (x & y) | (~x & z); }
inline uint32_t G(uint32_t x, uint32_t y, uint32_t z) { return (x & z) | (y & ~z); }
inline uint32_t H(uint32_t x, uint32_t y, uint32_t z) { return x ^ y ^ z; }
inline uint32_t I(uint32_t x, uint32_t y, uint32_t z) { return y ^ (x | ~z); }

#define MD5_FF(a, b, c, d, x, s, ac) { (a) += F((b), (c), (d)) + (x) + static_cast<uint32_t>(ac); (a) = RotateLeft((a), (s)); (a) += (b); }
#define MD5_GG(a, b, c, d, x, s, ac) { (a) += G((b), (c), (d)) + (x) + static_cast<uint32_t>(ac); (a) = RotateLeft((a), (s)); (a) += (b); }
#define MD5_HH(a, b, c, d, x, s, ac) { (a) += H((b), (c), (d)) + (x) + static_cast<uint32_t>(ac); (a) = RotateLeft((a), (s)); (a) += (b); }
#define MD5_II(a, b, c, d, x, s, ac) { (a) += I((b), (c), (d)) + (x) + static_cast<uint32_t>(ac); (a) = RotateLeft((a), (s)); (a) += (b); }

std::string DigestToUpperHex(const uint8_t digest[16]) {
    std::string out(32, '\0');
    for (int i = 0; i < 16; ++i) {
        std::snprintf(&out[static_cast<size_t>(i * 2)], 3, "%02X", digest[i]);
    }
    return out;
}

} // namespace

// 0x41BED0
std::string MD5::ComputeStreamMD5(std::istream& stream, uint64_t totalBytes, size_t chunkSize) {
    if (chunkSize == 0) {
        chunkSize = 0x100000;
    }

    MD5Context ctx{};
    uint8_t digest[16]{};
    std::vector<char> readBuffer(chunkSize);
    uint64_t processed = 0;

    Init(&ctx);

    while (processed < totalBytes) {
        size_t toRead = chunkSize;
        if (processed + toRead > totalBytes) {
            toRead = static_cast<size_t>(totalBytes - processed);
        }

        size_t bytesRead = 0;
        while (bytesRead < toRead) {
            stream.read(readBuffer.data() + bytesRead, static_cast<std::streamsize>(toRead - bytesRead));
            std::streamsize got = stream.gcount();
            if (got <= 0) {
                return {};
            }
            bytesRead += static_cast<size_t>(got);
        }

        // Feed in <= UINT32_MAX slices
        size_t offset = 0;
        while (offset < toRead) {
            uint32_t step = static_cast<uint32_t>(
                (toRead - offset > 0x40000000ull) ? 0x40000000ull : (toRead - offset));
            Update(&ctx, readBuffer.data() + offset, step);
            offset += step;
        }
        processed += toRead;
    }

    Final(digest, &ctx);
    return DigestToUpperHex(digest);
}

std::string MD5::ComputeBufferMD5(const void* data, size_t len) {
    MD5Context ctx{};
    uint8_t digest[16]{};
    Init(&ctx);
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    size_t offset = 0;
    while (offset < len) {
        uint32_t step = static_cast<uint32_t>(
            (len - offset > 0x40000000ull) ? 0x40000000ull : (len - offset));
        Update(&ctx, ptr + offset, step);
        offset += step;
    }
    Final(digest, &ctx);
    return DigestToUpperHex(digest);
}

// 0x41C130
void MD5::Init(MD5Context* ctx) {
    ctx->count[0] = 0;
    ctx->count[1] = 0;
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xEFCDAB89u;
    ctx->state[2] = 0x98BADCFEu;
    ctx->state[3] = 0x10325476u;
}

// 0x41C1B0
void MD5::Update(MD5Context* ctx, const void* input, uint32_t inputLen) {
    if (inputLen == 0) {
        return;
    }

    const uint8_t* bytes = static_cast<const uint8_t*>(input);
    uint32_t index = (ctx->count[0] >> 3) & 0x3Fu;

    uint32_t bitAdd = inputLen << 3;
    ctx->count[0] += bitAdd;
    if (ctx->count[0] < bitAdd) {
        ++ctx->count[1];
    }
    ctx->count[1] += inputLen >> 29;

    uint32_t partLen = 64 - index;
    uint32_t i = 0;
    if (inputLen >= partLen) {
        std::memmove(&ctx->buffer[index], bytes, partLen);
        Transform(ctx->state, ctx->buffer);
        for (i = partLen; i + 63 < inputLen; i += 64) {
            Transform(ctx->state, &bytes[i]);
        }
        index = 0;
    }

    std::memmove(&ctx->buffer[index], &bytes[i], inputLen - i);
}

// 0x41C300
void MD5::Final(uint8_t digest[16], MD5Context* ctx) {
    uint8_t bits[8]{};
    Encode(bits, ctx->count, 8);

    uint32_t index = (ctx->count[0] >> 3) & 0x3Fu;
    uint32_t padLen = (index < 56) ? (56 - index) : (120 - index);
    Update(ctx, kMd5Padding, padLen);
    Update(ctx, bits, 8);

    Encode(digest, ctx->state, 16);
    std::memset(ctx, 0, sizeof(*ctx));
}

// 0x41C3C0
void MD5::Transform(uint32_t state[4], const uint8_t block[64]) {
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t x[16]{};

    Decode(x, block, 64);

    // Round 1
    MD5_FF(a, b, c, d, x[ 0],  7, 0xd76aa478);
    MD5_FF(d, a, b, c, x[ 1], 12, 0xe8c7b756);
    MD5_FF(c, d, a, b, x[ 2], 17, 0x242070db);
    MD5_FF(b, c, d, a, x[ 3], 22, 0xc1bdceee);
    MD5_FF(a, b, c, d, x[ 4],  7, 0xf57c0faf);
    MD5_FF(d, a, b, c, x[ 5], 12, 0x4787c62a);
    MD5_FF(c, d, a, b, x[ 6], 17, 0xa8304613);
    MD5_FF(b, c, d, a, x[ 7], 22, 0xfd469501);
    MD5_FF(a, b, c, d, x[ 8],  7, 0x698098d8);
    MD5_FF(d, a, b, c, x[ 9], 12, 0x8b44f7af);
    MD5_FF(c, d, a, b, x[10], 17, 0xffff5bb1);
    MD5_FF(b, c, d, a, x[11], 22, 0x895cd7be);
    MD5_FF(a, b, c, d, x[12],  7, 0x6b901122);
    MD5_FF(d, a, b, c, x[13], 12, 0xfd987193);
    MD5_FF(c, d, a, b, x[14], 17, 0xa679438e);
    MD5_FF(b, c, d, a, x[15], 22, 0x49b40821);

    // Round 2
    MD5_GG(a, b, c, d, x[ 1],  5, 0xf61e2562);
    MD5_GG(d, a, b, c, x[ 6],  9, 0xc040b340);
    MD5_GG(c, d, a, b, x[11], 14, 0x265e5a51);
    MD5_GG(b, c, d, a, x[ 0], 20, 0xe9b6c7aa);
    MD5_GG(a, b, c, d, x[ 5],  5, 0xd62f105d);
    MD5_GG(d, a, b, c, x[10],  9, 0x02441453);
    MD5_GG(c, d, a, b, x[15], 14, 0xd8a1e681);
    MD5_GG(b, c, d, a, x[ 4], 20, 0xe7d3fbc8);
    MD5_GG(a, b, c, d, x[ 9],  5, 0x21e1cde6);
    MD5_GG(d, a, b, c, x[14],  9, 0xc33707d6);
    MD5_GG(c, d, a, b, x[ 3], 14, 0xf4d50d87);
    MD5_GG(b, c, d, a, x[ 8], 20, 0x455a14ed);
    MD5_GG(a, b, c, d, x[13],  5, 0xa9e3e905);
    MD5_GG(d, a, b, c, x[ 2],  9, 0xfcefa3f8);
    MD5_GG(c, d, a, b, x[ 7], 14, 0x676f02d9);
    MD5_GG(b, c, d, a, x[12], 20, 0x8d2a4c8a);

    // Round 3
    MD5_HH(a, b, c, d, x[ 5],  4, 0xfffa3942);
    MD5_HH(d, a, b, c, x[ 8], 11, 0x8771f681);
    MD5_HH(c, d, a, b, x[11], 16, 0x6d9d6122);
    MD5_HH(b, c, d, a, x[14], 23, 0xfde5380c);
    MD5_HH(a, b, c, d, x[ 1],  4, 0xa4beea44);
    MD5_HH(d, a, b, c, x[ 4], 11, 0x4bdecfa9);
    MD5_HH(c, d, a, b, x[ 7], 16, 0xf6bb4b60);
    MD5_HH(b, c, d, a, x[10], 23, 0xbebfbc70);
    MD5_HH(a, b, c, d, x[13],  4, 0x289b7ec6);
    MD5_HH(d, a, b, c, x[ 0], 11, 0xeaa127fa);
    MD5_HH(c, d, a, b, x[ 3], 16, 0xd4ef3085);
    MD5_HH(b, c, d, a, x[ 6], 23, 0x04881d05);
    MD5_HH(a, b, c, d, x[ 9],  4, 0xd9d4d039);
    MD5_HH(d, a, b, c, x[12], 11, 0xe6db99e5);
    MD5_HH(c, d, a, b, x[15], 16, 0x1fa27cf8);
    MD5_HH(b, c, d, a, x[ 2], 23, 0xc4ac5665);

    // Round 4
    MD5_II(a, b, c, d, x[ 0],  6, 0xf4292244);
    MD5_II(d, a, b, c, x[ 7], 10, 0x432aff97);
    MD5_II(c, d, a, b, x[14], 15, 0xab9423a7);
    MD5_II(b, c, d, a, x[ 5], 21, 0xfc93a039);
    MD5_II(a, b, c, d, x[12],  6, 0x655b59c3);
    MD5_II(d, a, b, c, x[ 3], 10, 0x8f0ccc92);
    MD5_II(c, d, a, b, x[10], 15, 0xffeff47d);
    MD5_II(b, c, d, a, x[ 1], 21, 0x85845dd1);
    MD5_II(a, b, c, d, x[ 8],  6, 0x6fa87e4f);
    MD5_II(d, a, b, c, x[15], 10, 0xfe2ce6e0);
    MD5_II(c, d, a, b, x[ 6], 15, 0xa3014314);
    MD5_II(b, c, d, a, x[13], 21, 0x4e0811a1);
    MD5_II(a, b, c, d, x[ 4],  6, 0xf7537e82);
    MD5_II(d, a, b, c, x[11], 10, 0xbd3af235);
    MD5_II(c, d, a, b, x[ 2], 15, 0x2ad7d2bb);
    MD5_II(b, c, d, a, x[ 9], 21, 0xeb86d391);

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;

    std::memset(x, 0, sizeof(x));
}

// 0x41D4C0
void MD5::Encode(uint8_t* output, const uint32_t* input, uint32_t len) {
    uint32_t i = 0;
    for (uint32_t j = 0; j < len; j += 4, ++i) {
        output[j]     = static_cast<uint8_t>(input[i] & 0xFFu);
        output[j + 1] = static_cast<uint8_t>((input[i] >> 8) & 0xFFu);
        output[j + 2] = static_cast<uint8_t>((input[i] >> 16) & 0xFFu);
        output[j + 3] = static_cast<uint8_t>((input[i] >> 24) & 0xFFu);
    }
}

// 0x41D560
void MD5::Decode(uint32_t* output, const uint8_t* input, uint32_t len) {
    uint32_t i = 0;
    for (uint32_t j = 0; j < len; j += 4, ++i) {
        output[i] = static_cast<uint32_t>(input[j])
                  | (static_cast<uint32_t>(input[j + 1]) << 8)
                  | (static_cast<uint32_t>(input[j + 2]) << 16)
                  | (static_cast<uint32_t>(input[j + 3]) << 24);
    }
}

} // namespace odin

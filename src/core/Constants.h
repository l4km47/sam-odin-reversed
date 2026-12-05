#pragma once

#include <cstdint>

namespace odin {

constexpr double kOdinVersion = 3.1401;

extern const uint8_t kMd5Padding[64];

extern const char* const kSamsungPublicKey1;
extern const char* const kSamsungPublicKey2;

extern const char* const kManifestAesKey;
extern const char* const kManifestAesIv;

extern const uint8_t kExpectedModelSha256[32];
extern const uint8_t kExpectedBypassSha256[32];

} // namespace odin

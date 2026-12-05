#include "ManifestVerifier.h"
#include "Constants.h"
#include "Structures.h"

#include <cstring>
#include <fstream>
#include <sstream>

#include <cryptopp/aes.h>
#include <cryptopp/base64.h>
#include <cryptopp/filters.h>
#include <cryptopp/hex.h>
#include <cryptopp/modes.h>
#include <cryptopp/rsa.h>
#include <cryptopp/sha.h>

namespace odin {

namespace {

constexpr size_t kRsa2048SignatureSize = 256;
constexpr int64_t kMaxManifestFileSize = 0x20000;

} // namespace

// 0x409D50
ManifestVerifier::ManifestVerifier(std::filesystem::path tarFilePath)
    : m_pubKey1(kSamsungPublicKey1)
    , m_pubKey2(kSamsungPublicKey2)
    , m_tarFilePath(std::move(tarFilePath)) {
}

// 0x409E90
bool ManifestVerifier::CheckOrGetVersion(std::string& modelName) const {
    if (m_version.size() > 29) {
        return false;
    }
    if (!modelName.empty()) {
        return m_version == modelName;
    }
    modelName = m_version;
    return true;
}

// 0x409F80
bool ManifestVerifier::CheckOrAppendBlacklist(std::string& blklist) const {
    if (m_blklist.empty()) {
        return true;
    }
    if (!blklist.empty()) {
        if (blklist.find(m_blklist) == std::string::npos) {
            blklist += m_blklist;
        }
        return true;
    }
    blklist = m_blklist;
    return true;
}

// 0x40A100
int64_t ManifestVerifier::ParseTarSize(const uint8_t* sizeField) {
    if (!sizeField) {
        return -1;
    }
    int64_t val = 0;
    if (sizeField[0] < 0x80u) {
        for (int i = 0; i < 12 && sizeField[i] != 0 && sizeField[i] != ' '; ++i) {
            if (sizeField[i] < '0' || sizeField[i] > '7') {
                return -1;
            }
            val = (val * 8) + static_cast<int64_t>(sizeField[i] - '0');
        }
    } else {
        // Reject signed negative or >63-bit values
        if ((sizeField[1] != 0 || sizeField[2] != 0 || sizeField[3] != 0 || (sizeField[4] & 0x80u) != 0)) {
            return -1;
        }
        for (int j = 8; j > 0; --j) {
            val = (val << 8) | sizeField[12 - j];
        }
    }
    return val;
}

// 0x40A1E0
bool ManifestVerifier::IsMetaDataPath(const std::string& entryName) {
    return entryName.find("meta-data/") != std::string::npos
        || entryName.find("meta-data\\") != std::string::npos;
}

// 0x40A280
bool ManifestVerifier::IsManifestEntry(const std::string& entryName) {
    if (!IsMetaDataPath(entryName) ||
        entryName.size() < 14 ||
        entryName.compare(entryName.size() - 3, 3, ".mf") != 0) {
        return false;
    }
    m_keyIndex = entryName[entryName.size() - 4] - '0';
    return true;
}

// 0x40BCA0
bool ManifestVerifier::VerifyRsaSignature(const char* signedManifestBuf, size_t totalLen) const {
    if (!signedManifestBuf || totalLen <= kRsa2048SignatureSize) {
        return false;
    }

    auto tryKey = [&](const std::string& b64Key) -> bool {
        try {
            CryptoPP::RSA::PublicKey pubKey;
            CryptoPP::ByteQueue queue;
            CryptoPP::StringSource keySrc(b64Key, true, new CryptoPP::Base64Decoder);
            keySrc.TransferTo(queue);
            queue.MessageEnd();
            pubKey.Load(queue);

            CryptoPP::RSASS<CryptoPP::PKCS1v15, CryptoPP::SHA256>::Verifier verifier(pubKey);
            bool valid = false;
            CryptoPP::StringSource sigSrc(
                reinterpret_cast<const uint8_t*>(signedManifestBuf),
                totalLen,
                true,
                new CryptoPP::SignatureVerificationFilter(
                    verifier,
                    new CryptoPP::ArraySink(reinterpret_cast<uint8_t*>(&valid), 1),
                    CryptoPP::SignatureVerificationFilter::PUT_RESULT |
                    CryptoPP::SignatureVerificationFilter::SIGNATURE_AT_BEGIN));
            return valid;
        } catch (const CryptoPP::Exception&) {
            return false;
        }
    };

    if (tryKey(m_pubKey2)) {
        return true;
    }
    return tryKey(m_pubKey1);
}

// 0x40C760
std::string ManifestVerifier::DecryptManifestBody(const char* cipherBytes, size_t cipherLen) {
    if (!cipherBytes || cipherLen == 0) {
        return {};
    }
    try {
        std::string plaintext;
        std::string key(kManifestAesKey);
        std::string iv(kManifestAesIv);

        CryptoPP::CBC_Mode<CryptoPP::AES>::Decryption dec(
            reinterpret_cast<const uint8_t*>(key.data()),
            key.size(),
            reinterpret_cast<const uint8_t*>(iv.data()));

        CryptoPP::StringSource ss(
            reinterpret_cast<const uint8_t*>(cipherBytes),
            cipherLen,
            true,
            new CryptoPP::StreamTransformationFilter(
                dec,
                new CryptoPP::StringSink(plaintext),
                CryptoPP::BlockPaddingSchemeDef::PKCS_PADDING));
        return plaintext;
    } catch (const CryptoPP::Exception&) {
        return {};
    }
}

bool ManifestVerifier::ParseManifestHeaderAndEntries(std::istream& ifs, uint64_t startOffset, bool parseMetadataExtras) {
    m_entryCount = 0;
    m_version.clear();
    m_blklist.clear();
    m_entryNames.clear();
    m_entryDigests.clear();

    ifs.clear();
    ifs.seekg(static_cast<std::streamoff>(startOffset), std::ios::beg);
    if (!ifs.good()) {
        return false;
    }

    TarHeader hdr{};
    while (ifs.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) {
        if (hdr.name[0] == '\0') {
            break;
        }

        int64_t fileSize = ParseTarSize(reinterpret_cast<const uint8_t*>(hdr.size));
        if (fileSize < 0) {
            return false;
        }

        std::string entryName(hdr.name, ::strnlen(hdr.name, sizeof(hdr.name)));
        if (IsManifestEntry(entryName) &&
            fileSize > static_cast<int64_t>(kRsa2048SignatureSize) &&
            fileSize < kMaxManifestFileSize) {
            std::vector<char> mfBuf(static_cast<size_t>(fileSize) + 1, '\0');
            if (!ifs.read(mfBuf.data(), static_cast<std::streamsize>(fileSize))) {
                return false;
            }

            if (!VerifyRsaSignature(mfBuf.data(), static_cast<size_t>(fileSize))) {
                return false;
            }

            std::string body = DecryptManifestBody(
                mfBuf.data() + kRsa2048SignatureSize,
                static_cast<size_t>(fileSize) - kRsa2048SignatureSize);
            if (body.empty()) {
                return false;
            }

            std::istringstream iss(body);
            std::string line;
            if (!std::getline(iss, line)) {
                return false;
            }
            std::istringstream headerStream(line);
            headerStream >> m_entryCount >> m_version;

            if (m_entryCount <= 0 || static_cast<uint32_t>(m_entryCount) > 100u) {
                return false;
            }

            for (int i = 0; i < m_entryCount; ++i) {
                if (!std::getline(iss, line)) {
                    break;
                }
                std::istringstream rowStream(line);
                std::string name;
                std::string digest;
                if (rowStream >> name >> digest) {
                    m_entryNames.push_back(std::move(name));
                    m_entryDigests.push_back(std::move(digest));
                }
            }

            if (parseMetadataExtras) {
                int mfFormatVer = 1;
                if (std::getline(iss, line) && line.size() > 8) {
                    if (line.compare(0, 8, "VERSION:") == 0) {
                        std::istringstream verStream(line.substr(8));
                        verStream >> mfFormatVer;
                    }
                    if (mfFormatVer >= 2 && std::getline(iss, line)) {
                        if (line.size() >= 8 && line.compare(0, 8, "BLKLIST:") == 0) {
                            m_blklist = line.substr(8);
                        }
                    }
                }
            }

            return static_cast<size_t>(m_entryCount) == m_entryNames.size();
        }

        int64_t blocks = (fileSize / 512) + ((fileSize % 512) ? 1 : 0);
        ifs.seekg(static_cast<std::streamoff>(blocks * 512), std::ios::cur);
    }

    return false;
}

// 0x40A380
bool ManifestVerifier::VerifyTarFile(uint64_t startOffset) {
    std::ifstream ifs(m_tarFilePath, std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }

    if (!ParseManifestHeaderAndEntries(ifs, startOffset, true)) {
        return false;
    }

    // Second pass: hash every non-metadata TAR member and match against manifest
    ifs.clear();
    ifs.seekg(static_cast<std::streamoff>(startOffset), std::ios::beg);
    if (!ifs.good()) {
        return false;
    }

    TarHeader hdr{};
    std::vector<uint8_t> chunk(0x100000);

    while (ifs.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) {
        if (hdr.name[0] == '\0') {
            break;
        }

        int64_t fileSize = ParseTarSize(reinterpret_cast<const uint8_t*>(hdr.size));
        if (fileSize < 0) {
            return false;
        }
        std::string entryName(hdr.name, ::strnlen(hdr.name, sizeof(hdr.name)));

        if (IsMetaDataPath(entryName)) {
            int64_t blocks = (fileSize / 512) + ((fileSize % 512) ? 1 : 0);
            ifs.seekg(static_cast<std::streamoff>(blocks * 512), std::ios::cur);
            continue;
        }

        int matchedIdx = -1;
        for (size_t j = 0; j < m_entryNames.size(); ++j) {
            if (m_entryNames[j] == entryName) {
                matchedIdx = static_cast<int>(j);
                break;
            }
        }
        if (matchedIdx < 0) {
            return false;
        }

        CryptoPP::SHA256 sha;
        int64_t remaining = fileSize;
        while (remaining > 0) {
            size_t toRead = static_cast<size_t>((remaining < 0x100000) ? remaining : 0x100000);
            if (!ifs.read(reinterpret_cast<char*>(chunk.data()), static_cast<std::streamsize>(toRead))) {
                return false;
            }
            sha.Update(chunk.data(), toRead);
            remaining -= static_cast<int64_t>(toRead);
        }

        uint8_t rawDigest[32]{};
        sha.Final(rawDigest);

        std::string hexDigest;
        CryptoPP::StringSource hexSrc(
            rawDigest,
            sizeof(rawDigest),
            true,
            new CryptoPP::HexEncoder(new CryptoPP::StringSink(hexDigest), true));

        if (m_entryDigests[static_cast<size_t>(matchedIdx)] != hexDigest) {
            return false;
        }

        int64_t blocks = (fileSize / 512) + ((fileSize % 512) ? 1 : 0);
        ifs.seekg(static_cast<std::streamoff>((blocks * 512) - fileSize), std::ios::cur);
    }

    return true;
}

// 0x40B570
bool ManifestVerifier::VerifyOckTarStream(int64_t streamOffset) {
    if (streamOffset < 0) {
        return false;
    }
    std::ifstream ifs(m_tarFilePath, std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }
    return ParseManifestHeaderAndEntries(ifs, static_cast<uint64_t>(streamOffset), false);
}

// 0x40CC90
bool ManifestVerifier::MatchesModelBypassMarker(const uint8_t* data, size_t len) {
    if (!data || len == 0 || data[0] == 0) {
        return false;
    }
    uint8_t digest[32]{};
    CryptoPP::SHA256 sha;
    sha.Update(data, len);
    sha.Final(digest);
    return std::memcmp(digest, kExpectedModelSha256, sizeof(digest)) == 0;
}

// 0x40CE40
bool ManifestVerifier::MatchesPartitionBypassMarker(const uint8_t* data, size_t len) {
    if (!data || len < 11 || data[0] == 0) {
        return false;
    }
    uint8_t digest[32]{};
    CryptoPP::SHA256 sha;
    sha.Update(data, 11);
    sha.Final(digest);
    return std::memcmp(digest, kExpectedBypassSha256, sizeof(digest)) == 0;
}

} // namespace odin

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace odin {

class ManifestVerifier {
public:
    explicit ManifestVerifier(std::filesystem::path tarFilePath);
    ~ManifestVerifier() = default;

    // Validates `modelName` against manifest VERSION (<=29 chars) or sets it if empty.
    bool CheckOrGetVersion(std::string& modelName) const;

    // Sets or appends manifest BLKLIST string safely.
    bool CheckOrAppendBlacklist(std::string& blklist) const;

    // Parses TAR octal or GNU base-256 12-byte size field.
    static int64_t ParseTarSize(const uint8_t* sizeField);

    // Returns true if `entryName` contains "meta-data/" or "meta-data\\".
    static bool IsMetaDataPath(const std::string& entryName);

    // Returns true if `entryName` is "meta-data/*.mf" (length >= 14), extracting key index.
    bool IsManifestEntry(const std::string& entryName);

    // Parses and verifies manifest + SHA-256 of all entries in a standalone TAR file.
    bool VerifyTarFile(uint64_t startOffset = 0);

    // Parses and verifies manifest in an embedded .ock TAR stream at [offset].
    bool VerifyOckTarStream(int64_t streamOffset);

    // Verifies 256-byte RSA-2048 PKCS#1 v1.5 SHA-256 signature against Samsung keys.
    bool VerifyRsaSignature(const char* signedManifestBuf, size_t totalLen) const;

    // Decrypts manifest body (after 256-byte signature) using AES-128-CBC.
    static std::string DecryptManifestBody(const char* cipherBytes, size_t cipherLen);

    // SHA-256 marker checks.
    static bool MatchesModelBypassMarker(const uint8_t* data, size_t len);
    static bool MatchesPartitionBypassMarker(const uint8_t* data, size_t len = 11);

    const std::string& Version() const { return m_version; }
    const std::string& Blacklist() const { return m_blklist; }
    int32_t KeyIndex() const { return m_keyIndex; }

private:
    bool ParseManifestHeaderAndEntries(std::istream& ifs, uint64_t startOffset, bool parseMetadataExtras);

    std::string              m_pubKey1;
    std::string              m_pubKey2;
    std::filesystem::path    m_tarFilePath;
    std::string              m_version;
    int32_t                  m_keyIndex{ 0 };
    int32_t                  m_entryCount{ 0 };
    std::vector<std::string> m_entryNames;
    std::vector<std::string> m_entryDigests;
    std::string              m_blklist;
};

} // namespace odin

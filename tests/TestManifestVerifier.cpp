#include "Constants.h"
#include "ManifestVerifier.h"
#include "TestHelpers.h"

#include <cryptopp/aes.h>
#include <cryptopp/filters.h>
#include <cryptopp/modes.h>
#include <cstring>
#include <gtest/gtest.h>

namespace {

TEST(ManifestVerifierTest, ParseTarSizeOctalAndBase256) {
    uint8_t octal[12]{};
    std::memcpy(octal, "00000001000", 11);
    EXPECT_EQ(odin::ManifestVerifier::ParseTarSize(octal), 512);

    uint8_t badOctal[12]{};
    std::memcpy(badOctal, "00000009999", 11);
    EXPECT_EQ(odin::ManifestVerifier::ParseTarSize(badOctal), -1);

    // GNU base-256: 0x80 followed by big-endian 64-bit size (0x000100000000 = 4 GiB)
    uint8_t base256[12]{};
    base256[0] = 0x80;
    base256[7] = 0x01;
    EXPECT_EQ(odin::ManifestVerifier::ParseTarSize(base256), 0x100000000ll);
}

TEST(ManifestVerifierTest, MetadataAndManifestEntryDetection) {
    EXPECT_TRUE(odin::ManifestVerifier::IsMetaDataPath("meta-data/download-list.txt"));
    EXPECT_TRUE(odin::ManifestVerifier::IsMetaDataPath("meta-data\\1.mf"));
    EXPECT_FALSE(odin::ManifestVerifier::IsMetaDataPath("boot.img"));

    odin::ManifestVerifier mv("dummy.tar");
    EXPECT_TRUE(mv.IsManifestEntry("meta-data/2.mf"));
    EXPECT_EQ(mv.KeyIndex(), 2);
    EXPECT_FALSE(mv.IsManifestEntry("meta-data/.mf"));
    EXPECT_FALSE(mv.IsManifestEntry("meta-data/readme.txt"));
}

TEST(ManifestVerifierTest, AesDecryptionRoundTrip) {
    const std::string plaintext = "1 SM-G975F\nboot.img ABCD\nVERSION:2\nBLKLIST:ATT_\n";
    std::string ciphertext;

    CryptoPP::CBC_Mode<CryptoPP::AES>::Encryption enc(
        reinterpret_cast<const uint8_t*>(odin::kManifestAesKey),
        16,
        reinterpret_cast<const uint8_t*>(odin::kManifestAesIv));
    CryptoPP::StringSource ss(
        plaintext,
        true,
        new CryptoPP::StreamTransformationFilter(
            enc,
            new CryptoPP::StringSink(ciphertext),
            CryptoPP::BlockPaddingSchemeDef::PKCS_PADDING));

    std::string decrypted = odin::ManifestVerifier::DecryptManifestBody(ciphertext.data(), ciphertext.size());
    EXPECT_EQ(decrypted, plaintext);
}

TEST(ManifestVerifierTest, InvalidRsaSignatureDoesNotThrow) {
    odin::ManifestVerifier mv("dummy.tar");
    std::vector<char> junk(300, 0x41);
    EXPECT_FALSE(mv.VerifyRsaSignature(junk.data(), junk.size()));
    EXPECT_FALSE(mv.VerifyRsaSignature(junk.data(), 100));
}

TEST(ManifestVerifierTest, BlacklistAppendIsSafeForLongStrings) {
    odin::ManifestVerifier mv("dummy.tar");
    std::string blk(8192, 'X');
    EXPECT_TRUE(mv.CheckOrAppendBlacklist(blk));
    EXPECT_EQ(blk.size(), 8192u);
}

} // namespace

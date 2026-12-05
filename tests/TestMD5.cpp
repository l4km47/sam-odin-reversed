#include "DownloadEngine.h"
#include "MD5.h"
#include "TestHelpers.h"

#include <gtest/gtest.h>
#include <sstream>
#include <string>

namespace {

std::string Md5OfString(const std::string& s) {
    return odin::MD5::ComputeBufferMD5(s.data(), s.size());
}

TEST(MD5Test, Rfc1321StandardVectors) {
    EXPECT_EQ(Md5OfString(""), "D41D8CD98F00B204E9800998ECF8427E");
    EXPECT_EQ(Md5OfString("a"), "0CC175B9C0F1B6A831C399E269772661");
    EXPECT_EQ(Md5OfString("abc"), "900150983CD24FB0D6963F7D28E17F72");
    EXPECT_EQ(Md5OfString("message digest"), "F96B697D7CB7938D525A2F31AAF161D0");
    EXPECT_EQ(Md5OfString("abcdefghijklmnopqrstuvwxyz"), "C3FCD3D76192E4007DFB496CCA67E13B");
    EXPECT_EQ(
        Md5OfString("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"),
        "D174AB98D277D9F5A5611C2C9F419D9F");
}

TEST(MD5Test, StreamMd5MatchesAcrossSmallChunkSizes) {
    std::string payload(5000, 'Z');
    std::istringstream iss(payload);
    std::string expected = Md5OfString(payload);
    EXPECT_EQ(odin::MD5::ComputeStreamMD5(iss, payload.size(), 64), expected);

    // Asking for more bytes than stream contains fails cleanly
    std::istringstream shortStream("abc");
    EXPECT_TRUE(odin::MD5::ComputeStreamMD5(shortStream, 100, 32).empty());
}

TEST(MD5Test, VerifyTarMd5ValidCorruptAndTruncated) {
    odin::test::TempDir dir;
    auto tarMd5 = odin::test::WriteTarMd5File(
        dir.Path(),
        "AP_test.tar.md5",
        { { "boot.img", std::vector<uint8_t>(1024, 0xAB) } });

    std::string err;
    EXPECT_TRUE(odin::DownloadEngine::VerifyTarMd5File(tarMd5, &err)) << err;

    // Corrupt 1 byte in payload
    auto bytes = odin::test::ReadBytes(tarMd5);
    bytes[512] ^= 0xFF;
    odin::test::WriteBytes(tarMd5, bytes);
    EXPECT_FALSE(odin::DownloadEngine::VerifyTarMd5File(tarMd5, &err));

    // Tiny truncated file must not underflow
    auto tiny = dir.Path() / "tiny.tar.md5";
    odin::test::WriteBytes(tiny, { 'a', 'b', 'c' });
    EXPECT_FALSE(odin::DownloadEngine::VerifyTarMd5File(tiny, &err));
}

} // namespace

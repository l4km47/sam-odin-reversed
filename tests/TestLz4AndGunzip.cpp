#include "GunzipEngine.h"
#include "Lz4Frame.h"
#include "TestHelpers.h"

#include <atomic>
#include <gtest/gtest.h>
#include <sstream>
#include <thread>
#include <vector>

namespace {

TEST(Lz4AndGunzipTest, Lz4ParseAndDecompressRoundTrip) {
    std::vector<uint8_t> expected(100000);
    for (size_t i = 0; i < expected.size(); ++i) {
        expected[i] = static_cast<uint8_t>((i * 13 + 7) & 0xFFu);
    }

    std::vector<uint8_t> frame = odin::test::BuildOdinLz4Frame(expected);
    std::string frameStr(reinterpret_cast<const char*>(frame.data()), frame.size());
    std::istringstream iss(frameStr, std::ios::binary);

    odin::Lz4Frame lz4;
    ASSERT_TRUE(lz4.ParseHeader(iss));
    EXPECT_EQ(lz4.GetContentSize(), expected.size());
    EXPECT_EQ(lz4.GetHeaderSize(), 15u);

    iss.seekg(lz4.GetHeaderSize(), std::ios::beg);
    int64_t measured = lz4.MeasureCompressedChunk(iss, static_cast<uint32_t>(expected.size()));
    EXPECT_GT(measured, 0);

    std::vector<uint8_t> decoded(expected.size(), 0);
    ASSERT_TRUE(lz4.DecompressChunk(iss, decoded.data(), static_cast<uint32_t>(decoded.size())));
    EXPECT_EQ(decoded, expected);
}

TEST(Lz4AndGunzipTest, Lz4RejectsInvalidMagicOrMissingContentSize) {
    std::vector<uint8_t> badMagic(32, 0);
    std::istringstream iss1(std::string(badMagic.begin(), badMagic.end()), std::ios::binary);
    odin::Lz4Frame lz4;
    EXPECT_FALSE(lz4.ParseHeader(iss1));

    // Valid magic, FLG without C.Size bit (0x08)
    std::vector<uint8_t> noSize(32, 0);
    noSize[0] = 0x04;
    noSize[1] = 0x22;
    noSize[2] = 0x4D;
    noSize[3] = 0x18;
    noSize[4] = 0x60; // FLG without 0x08
    noSize[5] = '@';
    std::istringstream iss2(std::string(noSize.begin(), noSize.end()), std::ios::binary);
    EXPECT_FALSE(lz4.ParseHeader(iss2));
}

TEST(Lz4AndGunzipTest, GunzipConcurrentJobsDoNotInterfere) {
    odin::test::TempDir dir;

    std::vector<uint8_t> payloadA(40000, 0x11);
    std::vector<uint8_t> payloadB(40000, 0x22);
    auto gzA = dir.Path() / "a.bin.gz";
    auto gzB = dir.Path() / "b.bin.gz";
    auto outA = dir.Path() / "a.bin";
    auto outB = dir.Path() / "b.bin";

    odin::test::WriteBytes(gzA, odin::test::BuildGzipBytes(payloadA));
    odin::test::WriteBytes(gzB, odin::test::BuildGzipBytes(payloadB));

    bool okA = false;
    bool okB = false;
    std::thread t1([&] {
        odin::GunzipJob job;
        okA = job.Decompress(gzA, outA);
    });
    std::thread t2([&] {
        odin::GunzipJob job;
        okB = job.Decompress(gzB, outB);
    });
    t1.join();
    t2.join();

    EXPECT_TRUE(okA);
    EXPECT_TRUE(okB);
    EXPECT_EQ(odin::test::ReadBytes(outA), payloadA);
    EXPECT_EQ(odin::test::ReadBytes(outB), payloadB);
}

TEST(Lz4AndGunzipTest, GunzipPreCanceledAbortsCleanly) {
    odin::test::TempDir dir;
    std::vector<uint8_t> payload(8192, 0x5A);
    auto gz = dir.Path() / "cancel.bin.gz";
    auto out = dir.Path() / "cancel.bin";
    odin::test::WriteBytes(gz, odin::test::BuildGzipBytes(payload));

    std::atomic<bool> cancel{ true };
    odin::GunzipJob job;
    EXPECT_FALSE(job.Decompress(gz, out, {}, &cancel));
    EXPECT_FALSE(std::filesystem::exists(out));
}

} // namespace

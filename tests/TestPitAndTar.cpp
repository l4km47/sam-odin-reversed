#include "DownloadEngine.h"
#include "TestHelpers.h"

#include <cstring>
#include <gtest/gtest.h>

namespace {

TEST(PitAndTarTest, AnalyzeFilesParsesTarMd5AndTrimsLz4ExtensionProperly) {
    odin::test::TempDir dir;
    std::vector<uint8_t> lz4Payload = odin::test::BuildOdinLz4Frame(std::vector<uint8_t>(4096, 0x7E));
    std::vector<uint8_t> ignoredUfs(512, 0xAA);

    auto tarMd5 = odin::test::WriteTarMd5File(
        dir.Path(),
        "AP_G975F_test.tar.md5",
        {
            { "UFS_Header.bin", ignoredUfs },
            { "boot.img.lz4", lz4Payload },
            { "recovery.img", std::vector<uint8_t>(2048, 0x33) },
            { "meta-data/download-list.txt", { 'b','o','o','t','.','i','m','g','\n' } }
        });

    odin::test::MockSerialTransport transport(nullptr);
    odin::test::RecordingObserver observer;
    odin::DownloadEngine engine(transport, observer, 5);

    odin::OdinDownloadConfig cfg{};
    cfg.enableSlot[odin::SLOT_AP] = true;
    cfg.slotPaths[odin::SLOT_AP] = tarMd5;
    cfg.strictVerification = false;
    engine.SetDownloadConfig(cfg);

    ASSERT_TRUE(engine.AnalyzeFiles());
    const auto& items = engine.GetSlotPartitions(odin::SLOT_AP);
    ASSERT_EQ(items.size(), 1u);
    // Regression check: "boot.img.lz4" must trim only ".lz4" -> "boot.img" (not "boot")
    EXPECT_EQ(items[0].flashFilename, "boot.img");
    EXPECT_TRUE(items[0].isLz4);
    EXPECT_EQ(items[0].uncompressedSize, 4096u);
    EXPECT_EQ(engine.GetTotalBytes(), 4096u);
}

TEST(PitAndTarTest, ParsePitMappingBindsPartitionsAndValidatesMagic) {
    odin::test::MockSerialTransport transport(nullptr);
    odin::test::RecordingObserver observer;
    odin::DownloadEngine engine(transport, observer, 5);

    odin::test::TempDir dir;
    auto tarPath = dir.Path() / "BL_test.tar";
    odin::test::WriteBytes(
        tarPath,
        odin::test::BuildTarBytes({ { "sboot.bin", std::vector<uint8_t>(1024, 0x55) } }));

    odin::OdinDownloadConfig cfg{};
    cfg.enableSlot[odin::SLOT_BL] = true;
    cfg.slotPaths[odin::SLOT_BL] = tarPath;
    engine.SetDownloadConfig(cfg);
    ASSERT_TRUE(engine.AnalyzeFiles());

    odin::PitRawEntry pitEntry{};
    pitEntry.binaryType = 1;
    pitEntry.deviceType = 2;
    pitEntry.partitionId = 80;
    std::strcpy(pitEntry.partitionName, "BOOTLOADER");
    std::strcpy(pitEntry.flashFilename, "sboot.bin");
    auto pitBytes = odin::test::BuildPitBytes({ pitEntry });

    EXPECT_TRUE(engine.ParsePitMapping(pitBytes.data(), pitBytes.size()));
    const auto& items = engine.GetSlotPartitions(odin::SLOT_BL);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].partitionId, 80);
    EXPECT_EQ(items[0].partitionName, "BOOTLOADER");

    // Truncated / bad magic PIT must be rejected
    std::vector<uint8_t> badPit(10, 0);
    EXPECT_FALSE(engine.ParsePitMapping(badPit.data(), badPit.size()));
}

} // namespace

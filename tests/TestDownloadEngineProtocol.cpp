#include "DownloadEngine.h"
#include "TestHelpers.h"

#include <cstring>
#include <gtest/gtest.h>

namespace {

void PushResponse(std::deque<uint8_t>& rx, int32_t reqId, int32_t result) {
    odin::OdinResponsePacket resp{ reqId, result };
    const auto* b = reinterpret_cast<const uint8_t*>(&resp);
    rx.insert(rx.end(), b, b + sizeof(resp));
}

std::vector<uint8_t> BuildFakeDevInfo(const char* model, const char* carrier) {
    std::vector<uint8_t> buf(500, 0);
    odin::OdinDeviceInfoHeader hdr{ 0x12345678u, 2 };
    std::memcpy(buf.data(), &hdr, sizeof(hdr));

    odin::OdinDeviceInfoEntry entries[2]{};
    entries[0].type = 0;
    entries[0].dataOffset = 24;
    entries[1].type = 3;
    entries[1].dataOffset = 64;
    std::memcpy(buf.data() + sizeof(hdr), entries, sizeof(entries));

    std::strncpy(reinterpret_cast<char*>(buf.data() + sizeof(hdr) + 24), model, 30);
    std::strncpy(reinterpret_cast<char*>(buf.data() + sizeof(hdr) + 64), carrier, 30);
    return buf;
}

TEST(DownloadEngineProtocolTest, FullFlashSequenceWithMockSerialAndEmbeddedTarPit) {
    odin::test::TempDir dir;
    odin::PitRawEntry pitEntry{};
    pitEntry.binaryType = 0;
    pitEntry.deviceType = 7; // 1 MB chunk
    pitEntry.partitionId = 12;
    std::strcpy(pitEntry.partitionName, "BOOT");
    std::strcpy(pitEntry.flashFilename, "boot.img");
    auto pitBytes = odin::test::BuildPitBytes({ pitEntry });

    std::vector<uint8_t> bootBytes(2048, 0x42);
    auto tarPath = dir.Path() / "AP_with_pit.tar";
    odin::test::WriteBytes(
        tarPath,
        odin::test::BuildTarBytes({
            { "device.pit", pitBytes },
            { "boot.img", bootBytes }
        }));

    auto devInfo = BuildFakeDevInfo("SM-G975F", "_XEU_");
    bool sawReboot = false;

    odin::test::MockSerialTransport transport([&](const std::vector<uint8_t>& pkt, std::deque<uint8_t>& rx) {
        if (pkt.size() == 5 && std::memcmp(pkt.data(), "ODIN", 4) == 0) {
            const char loke[4] = { 'L', 'O', 'K', 'E' };
            rx.insert(rx.end(), loke, loke + 4);
            return;
        }
        if (pkt.size() == sizeof(odin::OdinCommandPacket)) {
            odin::OdinCommandPacket cmd{};
            std::memcpy(&cmd, pkt.data(), sizeof(cmd));
            switch (cmd.requestId) {
                case odin::RQT_SESSION:
                    if (cmd.subCommand == 0) {
                        PushResponse(rx, odin::RQT_SESSION, (4 << 16) | 0x0100);
                    } else {
                        PushResponse(rx, odin::RQT_SESSION, 0);
                    }
                    break;
                case odin::RQT_DEVINFO:
                    if (cmd.subCommand == 0) {
                        PushResponse(rx, odin::RQT_DEVINFO, static_cast<int32_t>(devInfo.size()));
                    } else if (cmd.subCommand == 1) {
                        rx.insert(rx.end(), devInfo.begin(), devInfo.end());
                    } else {
                        PushResponse(rx, odin::RQT_DEVINFO, 0);
                    }
                    break;
                case odin::RQT_PIT:
                    if (cmd.subCommand == 1) {
                        PushResponse(rx, odin::RQT_PIT, static_cast<int32_t>(pitBytes.size()));
                    } else if (cmd.subCommand == 2 && cmd.args[0] == 0 && pitBytes.size() > 0) {
                        // subCommand==2 serves both SetPit (args[0]==pitLen) and GetPit chunk 0 (args[0]==0)
                        rx.insert(rx.end(), pitBytes.begin(), pitBytes.end());
                    } else {
                        PushResponse(rx, odin::RQT_PIT, 0);
                    }
                    break;
                case odin::RQT_XMIT:
                    PushResponse(rx, odin::RQT_XMIT, 0);
                    break;
                case odin::RQT_CLOSE:
                    if (cmd.subCommand == 1) {
                        sawReboot = true;
                    }
                    PushResponse(rx, odin::RQT_CLOSE, 0);
                    break;
                default:
                    PushResponse(rx, cmd.requestId, 0);
                    break;
            }
            return;
        }
        // Raw PIT or partition data packet ack
        PushResponse(rx, 0, 0);
    });

    odin::test::RecordingObserver observer;
    odin::DownloadEngine engine(transport, observer, 9);
    engine.SetInterStepDelayMs(0);

    odin::OdinDownloadConfig cfg{};
    cfg.enableSlot[odin::SLOT_AP] = true;
    cfg.slotPaths[odin::SLOT_AP] = tarPath;
    cfg.autoReboot = true;
    cfg.strictVerification = false;
    engine.SetDownloadConfig(cfg);

    EXPECT_TRUE(engine.RunSequence());
    EXPECT_TRUE(sawReboot);
    EXPECT_EQ(observer.completedPorts, std::vector<int>({ 9 }));
    EXPECT_TRUE(observer.errors.empty());
}

TEST(DownloadEngineProtocolTest, StrictVerificationRejectsUnsignedTarAndPatchedAllowsIt) {
    odin::test::TempDir dir;
    auto tarPath = dir.Path() / "unsigned.tar";
    odin::test::WriteBytes(
        tarPath,
        odin::test::BuildTarBytes({ { "boot.img", std::vector<uint8_t>(512, 0x11) } }));

    odin::test::MockSerialTransport transport(nullptr);
    odin::test::RecordingObserver observer;
    odin::DownloadEngine engine(transport, observer, 4);

    odin::OdinDownloadConfig strictCfg{};
    strictCfg.enableSlot[odin::SLOT_AP] = true;
    strictCfg.slotPaths[odin::SLOT_AP] = tarPath;
    strictCfg.strictVerification = true;
    engine.SetDownloadConfig(strictCfg);
    EXPECT_FALSE(engine.AnalyzeFiles());

    odin::OdinDownloadConfig patchedCfg = strictCfg;
    patchedCfg.strictVerification = false;
    engine.SetDownloadConfig(patchedCfg);
    EXPECT_TRUE(engine.AnalyzeFiles());
}

TEST(DownloadEngineProtocolTest, SendRebootOdinSendsCloseSubcommand2) {
    int32_t observedSubCmd = -1;
    odin::test::MockSerialTransport transport([&](const std::vector<uint8_t>& pkt, std::deque<uint8_t>& rx) {
        if (pkt.size() == sizeof(odin::OdinCommandPacket)) {
            odin::OdinCommandPacket cmd{};
            std::memcpy(&cmd, pkt.data(), sizeof(cmd));
            if (cmd.requestId == odin::RQT_CLOSE) {
                observedSubCmd = cmd.subCommand;
            }
            PushResponse(rx, cmd.requestId, 0);
        }
    });

    odin::test::RecordingObserver observer;
    odin::DownloadEngine engine(transport, observer, 0);
    EXPECT_TRUE(engine.SendRebootOdin(11));
    EXPECT_EQ(observedSubCmd, 2);
}

} // namespace

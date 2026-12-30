#include "core/HidKeyMap.h"
#include "core/ProfileManager.h"
#include "core/ProfileTypes.h"
#include "hid/Crc16.h"
#include "hid/G102Protocol.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace g102::core;
using namespace g102::hid;

class TestProtocol : public QObject {
    Q_OBJECT

private slots:
    void testCrc16Ccitt() {
        const std::array<uint8_t, 9> sample{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        // Standard CRC-16/CCITT-FALSE check value for "123456789" is 0x29B1
        QCOMPARE(crc16Ccitt(sample), static_cast<uint16_t>(0x29B1));
    }

    void testSanitizeDpiCompactsZeros() {
        DpiConfig in;
        in.levels = {0, 425, 0, 1600, 9999, 3200};
        in.activeIndex = 4;
        in.defaultIndex = 5;
        in.reportRateHz = 750; // invalid -> fallback 1000

        DpiConfig out = sanitizeDpiConfig(in);
        QCOMPARE(static_cast<int>(out.levels.size()), 4);
        QCOMPARE(out.levels[0], 450);  // rounded to step 50
        QCOMPARE(out.levels[1], 1600);
        QCOMPARE(out.levels[2], 8000); // clamped to 8000
        QCOMPARE(out.levels[3], 3200);
        QCOMPARE(out.activeIndex, 3);
        QCOMPARE(out.defaultIndex, 3);
        QCOMPARE(out.reportRateHz, 1000);
    }

    void testEncodeButtonBindings() {
        ButtonBinding noop{ButtonActionType::Disabled, 0, 0, "禁用", {}};
        auto encNoop = G102Protocol::encodeButtonBinding(noop);
        QCOMPARE(encNoop.bytes[0], static_cast<uint8_t>(0x00));
        QCOMPARE(encNoop.bytes[1], static_cast<uint8_t>(0x00));
        QCOMPARE(encNoop.bytes[2], static_cast<uint8_t>(0x00));
        QCOMPARE(encNoop.bytes[3], static_cast<uint8_t>(0x00));

        ButtonBinding left{ButtonActionType::MouseButton, 1, 0, "左键", {}};
        auto encLeft = G102Protocol::encodeButtonBinding(left);
        QCOMPARE(encLeft.bytes[0], static_cast<uint8_t>(0x80));
        QCOMPARE(encLeft.bytes[1], static_cast<uint8_t>(0x01));
        QCOMPARE(encLeft.bytes[3], static_cast<uint8_t>(0x01));

        ButtonBinding ctrlC{ButtonActionType::KeyboardKey, 0x06, 0x01, "Ctrl+C", {}};
        auto encKey = G102Protocol::encodeButtonBinding(ctrlC);
        QCOMPARE(encKey.bytes[0], static_cast<uint8_t>(0x80));
        QCOMPARE(encKey.bytes[1], static_cast<uint8_t>(0x02));
        QCOMPARE(encKey.bytes[2], static_cast<uint8_t>(0x01));
        QCOMPARE(encKey.bytes[3], static_cast<uint8_t>(0x06));
    }

    void testMacroStreamEncoding() {
        std::vector<MacroStep> steps{
            {MacroStepType::KeyPress, 0x04, 0x01, 25}, // Ctrl+A, 25ms
            {MacroStepType::DelayMs, 0, 0, 100},
        };
        auto bytes = G102Protocol::encodeMacroStream(steps);
        QVERIFY(!bytes.empty());
        QCOMPARE(bytes.back(), static_cast<uint8_t>(0xFF));
        // Must start with LCtrl down (0x22, 0xE0) then A down (0x22, 0x04)
        QCOMPARE(bytes[0], static_cast<uint8_t>(0x22));
        QCOMPARE(bytes[1], static_cast<uint8_t>(0xE0));
        QCOMPARE(bytes[2], static_cast<uint8_t>(0x22));
        QCOMPARE(bytes[3], static_cast<uint8_t>(0x04));
    }

    void testPatchOnboardSectorPreservesUnknownAndComputesCrc() {
        std::vector<uint8_t> existing(255, 0x5A);
        MouseProfile p = MouseProfile::createDefault();
        p.dpi.levels = {800, 1600};
        p.dpi.reportRateHz = 500;
        std::array<std::pair<uint8_t, uint8_t>, kButtonCount> macroAddrs{};

        auto patched = G102Protocol::patchOnboardProfileSector(existing, p, macroAddrs);
        QCOMPARE(patched.size(), static_cast<size_t>(255));
        QCOMPARE(patched[0x00], static_cast<uint8_t>(2)); // 500 Hz = 2 ms
        // Little-endian 800 = 0x0320
        QCOMPARE(patched[0x03], static_cast<uint8_t>(0x20));
        QCOMPARE(patched[0x04], static_cast<uint8_t>(0x03));
        // Button 0 at 0x20 = Left click (80 01 00 01)
        QCOMPARE(patched[0x20], static_cast<uint8_t>(0x80));
        QCOMPARE(patched[0x23], static_cast<uint8_t>(0x01));
        // Button 5 at 0x34 = DPI Cycle (90 05 FF FF)
        QCOMPARE(patched[0x34], static_cast<uint8_t>(0x90));
        QCOMPARE(patched[0x35], static_cast<uint8_t>(0x05));
        // Untouched byte in reserved area stays 0x5A
        QCOMPARE(patched[0xA0], static_cast<uint8_t>(0x5A));
        // Verify trailing CRC16 at [253..254]
        const uint16_t expectedCrc = crc16Ccitt(std::span<const uint8_t>(patched.data(), 253));
        const uint16_t actualCrc = static_cast<uint16_t>((static_cast<uint16_t>(patched[253]) << 8) | patched[254]);
        QCOMPARE(actualCrc, expectedCrc);
    }

    void testProfileManagerPersistenceAndWindowMatch() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("profiles.json");

        ProfileManager pm(path);
        QVERIFY(pm.load());
        QCOMPARE(static_cast<int>(pm.profiles().size()), 1);

        auto& game = pm.createProfile("FPS 竞技");
        game.dpi.levels = {400, 800};
        game.appMatchers = {"steam_app_730", "cs2"};
        const QString gameId = game.id;
        QVERIFY(pm.save());

        ProfileManager pm2(path);
        QVERIFY(pm2.load());
        QCOMPARE(static_cast<int>(pm2.profiles().size()), 2);
        QCOMPARE(pm2.matchProfileForWindow("steam_app_730"), gameId);
        QCOMPARE(pm2.matchProfileForWindow("firefox"), pm2.defaultProfileId());
    }

    void testHidKeyMapConversions() {
        QCOMPARE(hidKeyToLinuxKey(0x04), static_cast<uint16_t>(KEY_A));
        QCOMPARE(hidKeyToLinuxKey(0x28), static_cast<uint16_t>(KEY_ENTER));
        QCOMPARE(hidMediaToLinuxKey(0x00CD), static_cast<uint16_t>(KEY_PLAYPAUSE));
        QCOMPARE(mouseButtonToLinuxCode(4), static_cast<uint16_t>(BTN_SIDE));
        QCOMPARE(linuxButtonToSlotIndex(BTN_EXTRA), 4);
    }
};

QTEST_MAIN(TestProtocol)
#include "test_protocol.moc"

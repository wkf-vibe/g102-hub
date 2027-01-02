#include "hid/G102Protocol.h"

#include "hid/Crc16.h"

#include <algorithm>
#include <cstdio>

namespace g102::hid {

namespace {

inline QColor scaleColor(const QColor& c, int brightness) {
    const int b = std::clamp(brightness, 0, 100);
    return QColor(
        (c.red() * b) / 100,
        (c.green() * b) / 100,
        (c.blue() * b) / 100);
}

} // namespace

G102Protocol::G102Protocol(IHidTransport& transport)
    : m_transport(transport), m_hidpp(transport, kHidppDefaultDeviceIndex) {}

bool G102Protocol::connect(const std::string& path) {
    m_lastError.clear();
    m_hidpp.clearFeatureCache();
    m_swRgbEnabled = false;
    if (!m_transport.open(path)) {
        m_lastError = m_transport.lastError();
        return false;
    }
    return true;
}

void G102Protocol::disconnect() {
    m_transport.close();
    m_hidpp.clearFeatureCache();
    m_swRgbEnabled = false;
}

bool G102Protocol::isConnected() const {
    return m_transport.isOpen();
}

std::string G102Protocol::lastError() const {
    return m_lastError;
}

uint8_t G102Protocol::reportRateHzToMs(int hz) {
    if (hz >= 1000) return 1;
    if (hz >= 500) return 2;
    if (hz >= 250) return 4;
    return 8;
}

int G102Protocol::reportRateMsToHz(uint8_t ms) {
    switch (ms) {
        case 1: return 1000;
        case 2: return 500;
        case 4: return 250;
        case 8: return 125;
        default: return 1000;
    }
}

std::optional<std::string> G102Protocol::readDeviceName() {
    auto feat = m_hidpp.getFeature(FeatureId::DeviceName);
    if (!feat) return std::nullopt;

    auto lenResp = m_hidpp.request(feat->index, 0x00);
    if (!lenResp.ok || lenResp.paramLen < 1) return std::nullopt;

    const uint8_t totalLen = lenResp.params[0];
    std::string name;
    name.reserve(totalLen);

    for (uint8_t offset = 0; offset < totalLen;) {
        std::array<uint8_t, 1> p{offset};
        auto chunk = m_hidpp.request(feat->index, 0x01, p);
        if (!chunk.ok || chunk.paramLen == 0) break;
        const size_t remain = totalLen - offset;
        const size_t take = std::min(remain, chunk.paramLen);
        for (size_t i = 0; i < take; ++i) {
            if (chunk.params[i] == 0) break;
            name.push_back(static_cast<char>(chunk.params[i]));
        }
        offset = static_cast<uint8_t>(offset + take);
    }
    return name;
}

std::optional<std::string> G102Protocol::readFirmwareVersion() {
    auto feat = m_hidpp.getFeature(FeatureId::DeviceFwVersion);
    if (!feat) return std::nullopt;

    auto cntResp = m_hidpp.request(feat->index, 0x00);
    if (!cntResp.ok || cntResp.paramLen < 1) return std::nullopt;

    const uint8_t count = cntResp.params[0];
    for (uint8_t entity = 0; entity < count; ++entity) {
        std::array<uint8_t, 1> p{entity};
        auto info = m_hidpp.request(feat->index, 0x01, p);
        if (!info.ok || info.paramLen < 8) continue;
        // Entity type 0 = main firmware
        if ((info.params[0] & 0x0F) == 0) {
            char buf[64]{};
            std::snprintf(buf, sizeof(buf), "%c%c%c %02X.%02X.%04X",
                          info.params[1] ? info.params[1] : '?',
                          info.params[2] ? info.params[2] : '?',
                          info.params[3] ? info.params[3] : '?',
                          info.params[4],
                          info.params[5],
                          (static_cast<unsigned>(info.params[6]) << 8) | info.params[7]);
            return std::string(buf);
        }
    }
    return std::nullopt;
}

std::optional<OnboardMemoryInfo> G102Protocol::readOnboardMemoryInfo() {
    auto feat = m_hidpp.getFeature(FeatureId::OnboardProfiles);
    if (!feat) return std::nullopt;

    auto r = m_hidpp.request(feat->index, 0x00);
    if (!r.ok || r.paramLen < 11) {
        m_lastError = r.errorMessage;
        return std::nullopt;
    }

    OnboardMemoryInfo info;
    info.memoryModelId = r.params[0];
    info.profileFormatId = r.params[1];
    info.macroFormatId = r.params[2];
    info.profileCount = r.params[3];
    info.profileCountOob = r.params[4];
    info.buttonCount = r.params[5];
    info.sectorCount = r.params[6];
    info.sectorSize = static_cast<uint16_t>((static_cast<uint16_t>(r.params[7]) << 8) | r.params[8]);
    info.mechanicalLayout = r.params[9];
    info.variousInfo = r.params[10];
    return info;
}

DeviceSummary G102Protocol::probeDevice() {
    DeviceSummary summary;
    summary.connected = isConnected();
    if (!summary.connected) return summary;

    if (auto ver = m_hidpp.getProtocolVersion()) {
        summary.protocolMajor = ver->first;
        summary.protocolMinor = ver->second;
    }
    summary.features = m_hidpp.enumerateFeatures();
    if (auto name = readDeviceName()) summary.deviceName = *name;
    if (auto fw = readFirmwareVersion()) summary.firmwareVersion = *fw;
    summary.onboardInfo = readOnboardMemoryInfo();
    summary.currentDpi = readCurrentDpi();
    summary.reportRateHz = readReportRateHz();
    return summary;
}

std::optional<int> G102Protocol::readCurrentDpi() {
    auto feat = m_hidpp.getFeature(FeatureId::AdjustableDpi);
    if (!feat) return std::nullopt;

    std::array<uint8_t, 1> p{0x00}; // sensor 0
    auto r = m_hidpp.request(feat->index, 0x02, p);
    if (!r.ok || r.paramLen < 3) {
        m_lastError = r.errorMessage;
        return std::nullopt;
    }
    return static_cast<int>((static_cast<uint16_t>(r.params[1]) << 8) | r.params[2]);
}

bool G102Protocol::setLiveDpi(int dpi) {
    auto feat = m_hidpp.getFeature(FeatureId::AdjustableDpi);
    if (!feat) {
        m_lastError = "设备不支持 0x2201 Adjustable DPI";
        return false;
    }
    const int clamped = std::clamp(dpi, core::kMinDpi, core::kMaxDpi);
    const std::array<uint8_t, 3> p{
        0x00,
        static_cast<uint8_t>((clamped >> 8) & 0xFF),
        static_cast<uint8_t>(clamped & 0xFF),
    };
    auto r = m_hidpp.request(feat->index, 0x03, p);
    if (!r.ok) {
        m_lastError = r.errorMessage;
        return false;
    }
    return true;
}

std::optional<int> G102Protocol::readReportRateHz() {
    auto feat = m_hidpp.getFeature(FeatureId::ReportRate);
    if (!feat) return std::nullopt;

    auto r = m_hidpp.request(feat->index, 0x01);
    if (!r.ok || r.paramLen < 1) {
        m_lastError = r.errorMessage;
        return std::nullopt;
    }
    return reportRateMsToHz(r.params[0]);
}

bool G102Protocol::setReportRateHz(int hz) {
    auto feat = m_hidpp.getFeature(FeatureId::ReportRate);
    if (!feat) {
        m_lastError = "设备不支持 0x8060 Report Rate";
        return false;
    }
    const std::array<uint8_t, 1> p{reportRateHzToMs(hz)};
    auto r = m_hidpp.request(feat->index, 0x02, p);
    if (!r.ok) {
        m_lastError = r.errorMessage;
        return false;
    }
    return true;
}

std::optional<uint8_t> G102Protocol::resolveRgbFeatureIndex() {
    if (auto f = m_hidpp.getFeature(FeatureId::RgbEffects)) {
        return f->index;
    }
    if (auto f = m_hidpp.getFeature(FeatureId::ColorLedEffects)) {
        return f->index;
    }
    return std::nullopt;
}

void G102Protocol::ensureSoftwareRgbEnabled(uint8_t feat8071Index) {
    if (m_swRgbEnabled) {
        return;
    }
    // Enable software lighting control on G102 LIGHTSYNC (OpenRGB: 11 FF 0E 50 01 03 07)
    const std::array<uint8_t, 3> enableSw{0x01, 0x03, 0x07};
    if (m_hidpp.request(feat8071Index, 0x05, enableSw, 100).ok) {
        m_swRgbEnabled = true;
    }
}

bool G102Protocol::applyHardwareRgb(const core::RgbConfig& rgb, bool /*persist*/) {
    auto featIdxOpt = resolveRgbFeatureIndex();
    if (!featIdxOpt) {
        m_lastError = "设备不支持 0x8071/0x8070 RGB 控制特征";
        return false;
    }
    const uint8_t featIdx = *featIdxOpt;
    const uint16_t speed = static_cast<uint16_t>(std::clamp(rgb.speedMs, 1000, 20000));
    const uint8_t brightness = static_cast<uint8_t>(std::clamp(rgb.brightness, 1, 100));

    ensureSoftwareRgbEnabled(featIdx);

    if (rgb.mode == core::RgbMode::TripleBlend) {
        return setLightsyncZonesDirect(rgb.zoneColors, rgb.brightness);
    }

    // Exact packet layout verified against OpenRGB LogitechG203LController.cpp:
    //   usb_buf[0..3] = 11 FF 0E 1A  (featIdx=0x0E, fn=0x01)
    //   params[0] (buf[0x04]) = 0x00
    //   params[1] (buf[0x05]) = mode (0=Off, 1=Static, 2=Cycle, 3=Wave, 4=Breathing, 6=ColorMixing)
    //   params[2..4] (buf[0x06..0x08]) = R, G, B
    //   params[12] (buf[0x10]) = 0x01 (END / APPLY BYTE)
    std::array<uint8_t, 16> p{};
    p[0] = 0x00;

    switch (rgb.mode) {
        case core::RgbMode::Off: {
            p[1] = 0x00;
            break;
        }
        case core::RgbMode::Solid: {
            const QColor c = scaleColor(rgb.primaryColor, rgb.brightness);
            p[1] = 0x01;
            p[2] = static_cast<uint8_t>(c.red());
            p[3] = static_cast<uint8_t>(c.green());
            p[4] = static_cast<uint8_t>(c.blue());
            p[5] = 0x02; // buf[0x09] = 0x02 for STATIC
            break;
        }
        case core::RgbMode::Cycle: {
            p[1] = 0x02;
            p[7] = static_cast<uint8_t>((speed >> 8) & 0xFF); // buf[0x0B]
            p[8] = static_cast<uint8_t>(speed & 0xFF);        // buf[0x0C]
            p[9] = brightness;                                 // buf[0x0D]
            break;
        }
        case core::RgbMode::Wave: {
            p[1] = 0x03;
            p[8] = static_cast<uint8_t>(speed & 0xFF);        // buf[0x0C]
            p[9] = (rgb.waveDirection == core::WaveDirection::RightToLeft) ? 0x06 : 0x01; // buf[0x0D]
            p[10] = brightness;                                // buf[0x0E]
            p[11] = static_cast<uint8_t>((speed >> 8) & 0xFF); // buf[0x0F]
            break;
        }
        case core::RgbMode::Breathing: {
            const QColor c = rgb.primaryColor;
            p[1] = 0x04;
            p[2] = static_cast<uint8_t>(c.red());
            p[3] = static_cast<uint8_t>(c.green());
            p[4] = static_cast<uint8_t>(c.blue());
            p[5] = static_cast<uint8_t>((speed >> 8) & 0xFF); // buf[0x09]
            p[6] = static_cast<uint8_t>(speed & 0xFF);        // buf[0x0A]
            p[8] = brightness;                                 // buf[0x0C]
            break;
        }
        case core::RgbMode::TripleBlend:
        case core::RgbMode::SoftwareFlow:
            return setLightsyncZonesDirect(rgb.zoneColors, rgb.brightness);
    }

    p[12] = 0x01; // buf[0x10] = 0x01 (END / APPLY BYTE)

    auto r = m_hidpp.request(featIdx, 0x01, p);
    if (!r.ok) {
        m_lastError = r.errorMessage;
        return false;
    }
    return true;
}

bool G102Protocol::setLightsyncZonesDirect(const std::array<QColor, 3>& zones, int brightness) {
    auto feat8071 = resolveRgbFeatureIndex();
    auto feat8081 = m_hidpp.getFeature(0x8081);

    const QColor c0 = scaleColor(zones[0], brightness);
    const QColor c1 = scaleColor(zones[1], brightness);
    const QColor c2 = scaleColor(zones[2], brightness);

    // Ensure software lighting control is active once (no redundant packet per animation frame)
    if (feat8071) {
        ensureSoftwareRgbEnabled(*feat8071);
    }

    if (feat8081) {
        // Exact packet from OpenRGB LogitechG203LController::SetDevice:
        //   11 FF 12 1A  01 R0 G0 B0  02 R1 G1 B1  03 R2 G2 B2  FF 00 00 00
        // followed by SendApply:
        //   11 FF 12 7A  00 ...
        std::array<uint8_t, 16> p{};
        p[0] = 0x01; p[1] = static_cast<uint8_t>(c0.red()); p[2] = static_cast<uint8_t>(c0.green()); p[3] = static_cast<uint8_t>(c0.blue());
        p[4] = 0x02; p[5] = static_cast<uint8_t>(c1.red()); p[6] = static_cast<uint8_t>(c1.green()); p[7] = static_cast<uint8_t>(c1.blue());
        p[8] = 0x03; p[9] = static_cast<uint8_t>(c2.red()); p[10] = static_cast<uint8_t>(c2.green()); p[11] = static_cast<uint8_t>(c2.blue());
        p[12] = 0xFF;

        auto rSet = m_hidpp.request(feat8081->index, 0x01, p, 50);
        if (!rSet.ok) {
            m_lastError = rSet.errorMessage;
            return false;
        }
        auto rApply = m_hidpp.request(feat8081->index, 0x07, {}, 50);
        if (!rApply.ok) {
            m_lastError = rApply.errorMessage;
            return false;
        }
        return true;
    }

    m_lastError = "设备不支持 0x8081 三区直接控制特征";
    return false;
}

std::optional<uint8_t> G102Protocol::getOnboardMode() {
    auto feat = m_hidpp.getFeature(FeatureId::OnboardProfiles);
    if (!feat) return std::nullopt;
    auto r = m_hidpp.request(feat->index, 0x02);
    if (!r.ok || r.paramLen < 1) return std::nullopt;
    return r.params[0];
}

bool G102Protocol::setOnboardMode(bool onboard) {
    auto feat = m_hidpp.getFeature(FeatureId::OnboardProfiles);
    if (!feat) {
        m_lastError = "设备不支持 0x8100 Onboard Profiles";
        return false;
    }
    const std::array<uint8_t, 1> p{static_cast<uint8_t>(onboard ? 0x01 : 0x02)};
    auto r = m_hidpp.request(feat->index, 0x01, p);
    if (!r.ok) {
        m_lastError = r.errorMessage;
        return false;
    }
    if (onboard) {
        m_swRgbEnabled = false;
    }
    return true;
}

std::optional<std::vector<uint8_t>> G102Protocol::readSector(uint16_t sectorIndex, uint16_t sectorSize) {
    auto feat = m_hidpp.getFeature(FeatureId::OnboardProfiles);
    if (!feat) {
        m_lastError = "设备不支持 0x8100 Onboard Profiles";
        return std::nullopt;
    }
    if (sectorSize < 16) {
        m_lastError = "无效的扇区大小";
        return std::nullopt;
    }

    std::vector<uint8_t> data(sectorSize, 0);
    for (uint16_t offset = 0; offset < sectorSize;) {
        // Firmware rejects memoryRead if (offset + 16 > sectorSize), e.g. sectorSize=255.
        // Overlap the final 16-byte read at (sectorSize - 16) to stay within bounds.
        const uint16_t readOffset = (offset + 16 > sectorSize)
                                        ? static_cast<uint16_t>(sectorSize - 16)
                                        : offset;
        const std::array<uint8_t, 4> p{
            static_cast<uint8_t>((sectorIndex >> 8) & 0xFF),
            static_cast<uint8_t>(sectorIndex & 0xFF),
            static_cast<uint8_t>((readOffset >> 8) & 0xFF),
            static_cast<uint8_t>(readOffset & 0xFF),
        };
        auto r = m_hidpp.request(feat->index, 0x05, p);
        if (!r.ok || r.paramLen < 16) {
            m_lastError = "读取板载扇区失败: " + r.errorMessage;
            return std::nullopt;
        }
        std::copy_n(r.params.begin(), 16, data.begin() + readOffset);
        if (readOffset + 16 >= sectorSize) {
            break;
        }
        offset = static_cast<uint16_t>(offset + 16);
    }
    return data;
}

bool G102Protocol::writeSector(uint16_t sectorIndex, std::span<const uint8_t> dataWithCrc) {
    auto feat = m_hidpp.getFeature(FeatureId::OnboardProfiles);
    if (!feat) {
        m_lastError = "设备不支持 0x8100 Onboard Profiles";
        return false;
    }
    const uint16_t len = static_cast<uint16_t>(dataWithCrc.size());
    const std::array<uint8_t, 6> addrParams{
        static_cast<uint8_t>((sectorIndex >> 8) & 0xFF),
        static_cast<uint8_t>(sectorIndex & 0xFF),
        0x00, 0x00,
        static_cast<uint8_t>((len >> 8) & 0xFF),
        static_cast<uint8_t>(len & 0xFF),
    };
    auto startResp = m_hidpp.request(feat->index, 0x06, addrParams);
    if (!startResp.ok) {
        m_lastError = "初始化扇区写入失败: " + startResp.errorMessage;
        return false;
    }

    for (size_t offset = 0; offset < dataWithCrc.size(); offset += 16) {
        std::array<uint8_t, 16> chunk{};
        const size_t n = std::min(static_cast<size_t>(16), dataWithCrc.size() - offset);
        std::copy_n(dataWithCrc.begin() + offset, n, chunk.begin());
        auto wr = m_hidpp.request(feat->index, 0x07, chunk);
        if (!wr.ok) {
            m_lastError = "写入扇区数据块失败: " + wr.errorMessage;
            return false;
        }
    }

    auto endResp = m_hidpp.request(feat->index, 0x08);
    if (!endResp.ok) {
        m_lastError = "提交板载扇区失败: " + endResp.errorMessage;
        return false;
    }
    return true;
}

EncodedButton G102Protocol::encodeButtonBinding(const core::ButtonBinding& binding,
                                                uint8_t macroSector,
                                                uint8_t macroOffset) {
    EncodedButton out{};
    switch (binding.type) {
        case core::ButtonActionType::Disabled:
            // True NOOP (avoids libratbag Issue #1898 macro corruption)
            out.bytes = {0x00, 0x00, 0x00, 0x00};
            break;
        case core::ButtonActionType::MouseButton: {
            // HID++ 2.0 0x8100 standard mouse button binding: [0x80, 0x01, btnHi, btnLo] (bitmask)
            const uint16_t mask = (binding.code >= 1 && binding.code <= 16)
                                      ? static_cast<uint16_t>(1U << (binding.code - 1))
                                      : static_cast<uint16_t>(0x0001);
            out.bytes = {
                0x80,
                0x01,
                static_cast<uint8_t>((mask >> 8) & 0xFF),
                static_cast<uint8_t>(mask & 0xFF),
            };
            break;
        }
        case core::ButtonActionType::KeyboardKey:
            // [0x80, 0x02, modifiers, hidUsage]
            out.bytes = {
                0x80,
                0x02,
                binding.modifiers,
                static_cast<uint8_t>(binding.code & 0xFF),
            };
            break;
        case core::ButtonActionType::MediaKey:
            // Consumer control: [0x80, 0x03, usageHi, usageLo]
            out.bytes = {
                0x80,
                0x03,
                static_cast<uint8_t>((binding.code >> 8) & 0xFF),
                static_cast<uint8_t>(binding.code & 0xFF),
            };
            break;
        case core::ButtonActionType::Special: {
            // G102 LIGHTSYNC (profileFormatId=0x04) special function: [0x90, specialCode, 0xFF, 0xFF]
            // Verified from live sector 1 dump: DPI Cycle = 90 05 FF FF
            uint8_t code = 0x05; // DPI cycle default
            switch (static_cast<core::SpecialAction>(binding.code)) {
                case core::SpecialAction::DpiUp: code = 0x01; break;
                case core::SpecialAction::DpiDown: code = 0x02; break;
                case core::SpecialAction::DpiCycle: code = 0x05; break;
                case core::SpecialAction::DpiDefault: code = 0x03; break;
                case core::SpecialAction::DpiShift: code = 0x04; break;
                case core::SpecialAction::ProfileCycle: code = 0x0E; break;
            }
            out.bytes = {0x90, code, 0xFF, 0xFF};
            break;
        }
        case core::ButtonActionType::Macro:
            // Macro pointer: [0x00, page/sector, offset, 0x00]
            out.bytes = {0x00, macroSector, macroOffset, 0x00};
            break;
    }
    return out;
}

std::vector<uint8_t> G102Protocol::encodeMacroStream(const std::vector<core::MacroStep>& steps) {
    // Logitech HID++ 2.0 onboard macro bytecode stream:
    // 0x20 <btnHi> <btnLo> : mouse button down
    // 0x21 <btnHi> <btnLo> : mouse button up
    // 0x22 <hidKey>        : key down
    // 0x23 <hidKey>        : key up
    // 0x40 <msHi> <msLo>   : delay in ms
    // 0xFF                 : end of macro
    std::vector<uint8_t> stream;
    for (const auto& step : steps) {
        switch (step.type) {
            case core::MacroStepType::KeyDown:
                stream.push_back(0x22);
                stream.push_back(static_cast<uint8_t>(step.code & 0xFF));
                break;
            case core::MacroStepType::KeyUp:
                stream.push_back(0x23);
                stream.push_back(static_cast<uint8_t>(step.code & 0xFF));
                break;
            case core::MacroStepType::KeyPress: {
                // Press modifiers -> press key -> short hold -> release key -> release modifiers
                static constexpr std::array<std::pair<uint8_t, uint8_t>, 4> kModMap{{
                    {0x01, 0xE0}, // LCtrl
                    {0x02, 0xE1}, // LShift
                    {0x04, 0xE2}, // LAlt
                    {0x08, 0xE3}, // LMeta
                }};
                for (auto [bit, hid] : kModMap) {
                    if (step.modifiers & bit) {
                        stream.push_back(0x22);
                        stream.push_back(hid);
                    }
                }
                stream.push_back(0x22);
                stream.push_back(static_cast<uint8_t>(step.code & 0xFF));
                const uint16_t hold = static_cast<uint16_t>(std::clamp(step.delayMs, 5, 10000));
                stream.push_back(0x40);
                stream.push_back(static_cast<uint8_t>((hold >> 8) & 0xFF));
                stream.push_back(static_cast<uint8_t>(hold & 0xFF));
                stream.push_back(0x23);
                stream.push_back(static_cast<uint8_t>(step.code & 0xFF));
                for (auto it = kModMap.rbegin(); it != kModMap.rend(); ++it) {
                    if (step.modifiers & it->first) {
                        stream.push_back(0x23);
                        stream.push_back(it->second);
                    }
                }
                break;
            }
            case core::MacroStepType::MouseClick: {
                const uint16_t mask = (step.code >= 1 && step.code <= 16)
                                          ? static_cast<uint16_t>(1U << (step.code - 1))
                                          : static_cast<uint16_t>(0x0001);
                stream.push_back(0x20);
                stream.push_back(static_cast<uint8_t>((mask >> 8) & 0xFF));
                stream.push_back(static_cast<uint8_t>(mask & 0xFF));
                const uint16_t hold = static_cast<uint16_t>(std::clamp(step.delayMs, 5, 10000));
                stream.push_back(0x40);
                stream.push_back(static_cast<uint8_t>((hold >> 8) & 0xFF));
                stream.push_back(static_cast<uint8_t>(hold & 0xFF));
                stream.push_back(0x21);
                stream.push_back(static_cast<uint8_t>((mask >> 8) & 0xFF));
                stream.push_back(static_cast<uint8_t>(mask & 0xFF));
                break;
            }
            case core::MacroStepType::DelayMs: {
                const uint16_t ms = static_cast<uint16_t>(std::clamp(step.delayMs, 1, 65535));
                stream.push_back(0x40);
                stream.push_back(static_cast<uint8_t>((ms >> 8) & 0xFF));
                stream.push_back(static_cast<uint8_t>(ms & 0xFF));
                break;
            }
        }
    }
    stream.push_back(0xFF);
    return stream;
}

std::vector<uint8_t> G102Protocol::patchOnboardProfileSector(
    const std::vector<uint8_t>& existingSector,
    const core::MouseProfile& profile,
    const std::array<std::pair<uint8_t, uint8_t>, core::kButtonCount>& macroAddrs) {
    // Verified 255-byte profile sector layout for G102 LIGHTSYNC (0x8100, profileFormatId=0x04):
    //   0x00: report_rate (ms: 1,2,4,8)
    //   0x01: default_dpi_index
    //   0x02: switched_dpi_index
    //   0x03..0x0C: 5 x uint16_t little-endian DPI slots (strictly contiguous, trailing 0s)
    //   0x20..0x37: 6 x 4-byte button bindings
    //   0xFD..0xFE: CRC16-CCITT (big-endian) of bytes [0x00..0xFC]
    std::vector<uint8_t> sector = existingSector;
    if (sector.size() < 255) {
        sector.resize(255, 0xFF);
    }

    const core::DpiConfig dpi = core::sanitizeDpiConfig(profile.dpi);
    sector[0x00] = reportRateHzToMs(dpi.reportRateHz);
    sector[0x01] = static_cast<uint8_t>(dpi.defaultIndex);
    sector[0x02] = static_cast<uint8_t>(dpi.activeIndex);

    for (int i = 0; i < core::kMaxDpiLevels; ++i) {
        const uint16_t val = (i < static_cast<int>(dpi.levels.size()))
                                 ? static_cast<uint16_t>(dpi.levels[i])
                                 : static_cast<uint16_t>(0);
        sector[0x03 + i * 2] = static_cast<uint8_t>(val & 0xFF);
        sector[0x03 + i * 2 + 1] = static_cast<uint8_t>((val >> 8) & 0xFF);
    }

    for (int b = 0; b < core::kButtonCount; ++b) {
        const auto enc = encodeButtonBinding(profile.buttons[b], macroAddrs[b].first, macroAddrs[b].second);
        const size_t base = 0x20 + static_cast<size_t>(b) * 4;
        std::copy_n(enc.bytes.begin(), 4, sector.begin() + base);
    }

    const size_t crcPos = sector.size() - 2;
    const uint16_t crc = crc16Ccitt(std::span<const uint8_t>(sector.data(), crcPos));
    sector[crcPos] = static_cast<uint8_t>((crc >> 8) & 0xFF);
    sector[crcPos + 1] = static_cast<uint8_t>(crc & 0xFF);
    return sector;
}

bool G102Protocol::applyProfile(const core::MouseProfile& profile, bool writeToOnboard) {
    if (!isConnected()) {
        m_lastError = "设备未连接";
        return false;
    }

    const core::DpiConfig dpi = core::sanitizeDpiConfig(profile.dpi);
    bool ok = true;

    // 1. Live report rate & active DPI
    if (!setReportRateHz(dpi.reportRateHz)) ok = false;
    if (!setLiveDpi(dpi.levels[dpi.activeIndex])) ok = false;

    // 2. Lighting (hardware modes applied immediately; SoftwareFlow is driven by SoftwareRgbEngine)
    if (profile.rgb.mode != core::RgbMode::SoftwareFlow) {
        if (!applyHardwareRgb(profile.rgb, writeToOnboard)) ok = false;
    }

    // 3. Onboard profile sector Read-Modify-Write
    if (writeToOnboard) {
        if (auto memInfo = readOnboardMemoryInfo(); memInfo && memInfo->sectorSize >= 255) {
            // Read profile 0 sector (sector 1 on standard G102/G203 layout; sector 0 is directory)
            if (auto currentSector = readSector(1, memInfo->sectorSize)) {
                std::array<std::pair<uint8_t, uint8_t>, core::kButtonCount> macroAddrs{};
                // Pack any button macros into macro sector 2 (if sectorCount > 2)
                std::vector<uint8_t> macroSectorData(memInfo->sectorSize, 0xFF);
                size_t macroCursor = 0;
                bool hasMacros = false;
                for (int b = 0; b < core::kButtonCount; ++b) {
                    if (profile.buttons[b].type == core::ButtonActionType::Macro &&
                        !profile.buttons[b].macroSteps.empty()) {
                        auto stream = encodeMacroStream(profile.buttons[b].macroSteps);
                        if (macroCursor + stream.size() + 2 <= memInfo->sectorSize) {
                            macroAddrs[b] = {0x02, static_cast<uint8_t>(macroCursor)};
                            std::copy(stream.begin(), stream.end(), macroSectorData.begin() + macroCursor);
                            macroCursor += stream.size();
                            hasMacros = true;
                        }
                    }
                }
                if (hasMacros && memInfo->sectorCount > 2) {
                    const size_t crcPos = macroSectorData.size() - 2;
                    const uint16_t crc = crc16Ccitt(std::span<const uint8_t>(macroSectorData.data(), crcPos));
                    macroSectorData[crcPos] = static_cast<uint8_t>((crc >> 8) & 0xFF);
                    macroSectorData[crcPos + 1] = static_cast<uint8_t>(crc & 0xFF);
                    writeSector(2, macroSectorData);
                }

                auto patched = patchOnboardProfileSector(*currentSector, profile, macroAddrs);
                if (!writeSector(1, patched)) {
                    ok = false;
                } else {
                    setOnboardMode(true);
                }
            }
        }
    }
    return ok;
}

} // namespace g102::hid

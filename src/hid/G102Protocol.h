#pragma once

#include "core/ProfileTypes.h"
#include "hid/Hidpp20.h"

#include <QColor>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace g102::hid {

struct OnboardMemoryInfo {
    uint8_t memoryModelId = 0;
    uint8_t profileFormatId = 0;
    uint8_t macroFormatId = 0;
    uint8_t profileCount = 0;
    uint8_t profileCountOob = 0;
    uint8_t buttonCount = 0;
    uint8_t sectorCount = 0;
    uint16_t sectorSize = 0;
    uint8_t mechanicalLayout = 0;
    uint8_t variousInfo = 0;
};

struct DeviceSummary {
    bool connected = false;
    std::string deviceName;
    std::string firmwareVersion;
    uint8_t protocolMajor = 0;
    uint8_t protocolMinor = 0;
    std::vector<FeatureEntry> features;
    std::optional<OnboardMemoryInfo> onboardInfo;
    std::optional<int> currentDpi;
    std::optional<int> reportRateHz;
};

// Pure serialization helpers (unit-tested independently of hardware)
struct EncodedButton {
    std::array<uint8_t, 4> bytes{};
};

class G102Protocol {
public:
    explicit G102Protocol(IHidTransport& transport);

    bool connect(const std::string& path = {});
    void disconnect();
    bool isConnected() const;
    std::string lastError() const;

    // Read-only diagnostics & inspection
    DeviceSummary probeDevice();
    std::optional<std::string> readDeviceName();
    std::optional<std::string> readFirmwareVersion();
    std::optional<OnboardMemoryInfo> readOnboardMemoryInfo();

    // Live sensor & polling rate controls (0x2201, 0x8060)
    std::optional<int> readCurrentDpi();
    bool setLiveDpi(int dpi);
    std::optional<int> readReportRateHz();
    bool setReportRateHz(int hz);

    // Lightsync 3-zone RGB controls (0x8071 / 0x8070)
    bool applyHardwareRgb(const core::RgbConfig& rgb, bool persist = true);
    bool setLightsyncZonesDirect(const std::array<QColor, 3>& zones, int brightness = 100);

    // Onboard memory controls (0x8100)
    std::optional<uint8_t> getOnboardMode();
    bool setOnboardMode(bool onboard);
    std::optional<std::vector<uint8_t>> readSector(uint16_t sectorIndex, uint16_t sectorSize);
    bool writeSector(uint16_t sectorIndex, std::span<const uint8_t> dataWithCrc);

    // Apply full profile (live + onboard sector read-modify-write)
    bool applyProfile(const core::MouseProfile& profile, bool writeToOnboard = true);

    // Pure encoding utilities (exposed for unit tests)
    static EncodedButton encodeButtonBinding(const core::ButtonBinding& binding, uint8_t macroSector = 0, uint8_t macroOffset = 0);
    static std::vector<uint8_t> encodeMacroStream(const std::vector<core::MacroStep>& steps);
    static std::vector<uint8_t> patchOnboardProfileSector(const std::vector<uint8_t>& existingSector,
                                                          const core::MouseProfile& profile,
                                                          const std::array<std::pair<uint8_t, uint8_t>, core::kButtonCount>& macroAddrs);

    static uint8_t reportRateHzToMs(int hz);
    static int reportRateMsToHz(uint8_t ms);

private:
    std::optional<uint8_t> resolveRgbFeatureIndex();
    void ensureSoftwareRgbEnabled(uint8_t feat8071Index);

    IHidTransport& m_transport;
    Hidpp20 m_hidpp;
    std::string m_lastError;
    bool m_swRgbEnabled = false;
};

} // namespace g102::hid

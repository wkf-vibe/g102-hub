#pragma once

#include "hid/HidTransport.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace g102::hid {

inline constexpr uint8_t kHidppShortReportId = 0x10;
inline constexpr uint8_t kHidppLongReportId = 0x11;
inline constexpr size_t kHidppShortLen = 7;
inline constexpr size_t kHidppLongLen = 20;
inline constexpr uint8_t kHidppDefaultDeviceIndex = 0xFF;
inline constexpr uint8_t kHidppSwId = 0x0A;

// Well-known HID++ 2.0 Feature IDs relevant to G102 LIGHTSYNC
namespace FeatureId {
inline constexpr uint16_t IRoot = 0x0000;
inline constexpr uint16_t IFeatureSet = 0x0001;
inline constexpr uint16_t DeviceFwVersion = 0x0003;
inline constexpr uint16_t DeviceName = 0x0005;
inline constexpr uint16_t AdjustableDpi = 0x2201;
inline constexpr uint16_t ReportRate = 0x8060;
inline constexpr uint16_t ColorLedEffects = 0x8070;
inline constexpr uint16_t RgbEffects = 0x8071;
inline constexpr uint16_t OnboardProfiles = 0x8100;
inline constexpr uint16_t MouseButtonSpy = 0x8110;
} // namespace FeatureId

struct FeatureEntry {
    uint16_t id = 0;
    uint8_t index = 0;
    uint8_t type = 0;
    uint8_t version = 0;
};

struct HidppResponse {
    bool ok = false;
    uint8_t errorCode = 0;
    std::string errorMessage;
    std::array<uint8_t, 16> params{};
    size_t paramLen = 0;
};

class Hidpp20 {
public:
    explicit Hidpp20(IHidTransport& transport, uint8_t deviceIndex = kHidppDefaultDeviceIndex);

    // Send a HID++ 2.0 request (uses Long 20-byte report for uniform compatibility with G102).
    HidppResponse request(uint8_t featureIndex,
                          uint8_t functionId,
                          std::span<const uint8_t> params = {},
                          int timeoutMs = 500);

    // Send a raw 20-byte HID++ report without waiting for a response (e.g. high-rate RGB frame).
    bool sendRawLong(uint8_t featureIndex,
                     uint8_t functionId,
                     std::span<const uint8_t> params);

    // Ping & protocol version via IRoot (0x0000, func 1).
    std::optional<std::pair<uint8_t, uint8_t>> getProtocolVersion();

    // Query a feature index via IRoot (0x0000, func 0), with local cache.
    std::optional<FeatureEntry> getFeature(uint16_t featureId);

    // Enumerate all features via IFeatureSet (0x0001).
    std::vector<FeatureEntry> enumerateFeatures();

    void clearFeatureCache();

    static std::string errorCodeToString(uint8_t code);

private:
    IHidTransport& m_transport;
    uint8_t m_deviceIndex;
    std::unordered_map<uint16_t, FeatureEntry> m_featureCache;
};

} // namespace g102::hid

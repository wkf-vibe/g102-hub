#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace g102::hid {

inline constexpr uint16_t kLogitechVendorId = 0x046D;
inline constexpr uint16_t kG102LightsyncProductId = 0xC092;

struct HidDeviceInfo {
    std::string path;
    std::string manufacturer;
    std::string product;
    std::string serialNumber;
    uint16_t vendorId = 0;
    uint16_t productId = 0;
    int interfaceNumber = -1;
    uint16_t usagePage = 0;
    uint16_t usage = 0;
};

class IHidTransport {
public:
    virtual ~IHidTransport() = default;

    virtual bool open(const std::string& path = {}) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;

    virtual std::vector<HidDeviceInfo> enumerateG102Devices() const = 0;
    virtual int writePacket(std::span<const uint8_t> data) = 0;
    virtual int readPacket(std::span<uint8_t> buffer, int timeoutMs) = 0;
    virtual std::string lastError() const = 0;
    virtual std::optional<HidDeviceInfo> activeDeviceInfo() const = 0;
};

class HidapiTransport final : public IHidTransport {
public:
    HidapiTransport();
    ~HidapiTransport() override;

    HidapiTransport(const HidapiTransport&) = delete;
    HidapiTransport& operator=(const HidapiTransport&) = delete;

    bool open(const std::string& path = {}) override;
    void close() override;
    bool isOpen() const override;

    std::vector<HidDeviceInfo> enumerateG102Devices() const override;
    int writePacket(std::span<const uint8_t> data) override;
    int readPacket(std::span<uint8_t> buffer, int timeoutMs) override;
    std::string lastError() const override;
    std::optional<HidDeviceInfo> activeDeviceInfo() const override;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};

} // namespace g102::hid

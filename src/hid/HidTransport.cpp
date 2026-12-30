#include "hid/HidTransport.h"

#include <hidapi.h>

#include <algorithm>
#include <codecvt>
#include <cwchar>
#include <locale>

namespace g102::hid {

namespace {

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr) {
        return {};
    }
    std::string out;
    while (*wstr) {
        wchar_t wc = *wstr++;
        if (wc < 0x80) {
            out.push_back(static_cast<char>(wc));
        } else if (wc < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (wc >> 6)));
            out.push_back(static_cast<char>(0x80 | (wc & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | ((wc >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((wc >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (wc & 0x3F)));
        }
    }
    return out;
}

int scoreCandidate(const HidDeviceInfo& info) {
    int score = 0;
    // Logitech HID++ 2.0 channel is typically on interface 1 with vendor usage page 0xFF00.
    if (info.interfaceNumber == 1) {
        score += 100;
    }
    if (info.usagePage == 0xFF00) {
        score += 50;
    } else if (info.usagePage >= 0xFF00) {
        score += 30;
    }
    if (info.usage == 0x0002) {
        // Long report usage on many Logitech HID++ descriptors
        score += 20;
    } else if (info.usage == 0x0001) {
        score += 10;
    }
    return score;
}

} // namespace

struct HidapiTransport::Impl {
    hid_device* handle = nullptr;
    std::string error;
    std::optional<HidDeviceInfo> activeInfo;
};

HidapiTransport::HidapiTransport() : m_impl(new Impl()) {
    hid_init();
}

HidapiTransport::~HidapiTransport() {
    close();
    delete m_impl;
    hid_exit();
}

std::vector<HidDeviceInfo> HidapiTransport::enumerateG102Devices() const {
    std::vector<HidDeviceInfo> results;
    hid_device_info* devs = hid_enumerate(kLogitechVendorId, kG102LightsyncProductId);
    for (hid_device_info* cur = devs; cur != nullptr; cur = cur->next) {
        HidDeviceInfo info;
        if (cur->path) info.path = cur->path;
        info.manufacturer = wideToUtf8(cur->manufacturer_string);
        info.product = wideToUtf8(cur->product_string);
        info.serialNumber = wideToUtf8(cur->serial_number);
        info.vendorId = cur->vendor_id;
        info.productId = cur->product_id;
        info.interfaceNumber = cur->interface_number;
        info.usagePage = cur->usage_page;
        info.usage = cur->usage;
        results.push_back(std::move(info));
    }
    hid_free_enumeration(devs);

    std::sort(results.begin(), results.end(), [](const HidDeviceInfo& a, const HidDeviceInfo& b) {
        return scoreCandidate(a) > scoreCandidate(b);
    });
    return results;
}

bool HidapiTransport::open(const std::string& path) {
    close();
    m_impl->error.clear();

    auto candidates = enumerateG102Devices();
    if (candidates.empty()) {
        m_impl->error = "未检测到 Logitech G102 LIGHTSYNC (046d:c092) 设备";
        return false;
    }

    if (!path.empty()) {
        m_impl->handle = hid_open_path(path.c_str());
        if (!m_impl->handle) {
            m_impl->error = "无法打开指定 HID 路径: " + path + " (请检查 udev 权限)";
            return false;
        }
        for (const auto& c : candidates) {
            if (c.path == path) {
                m_impl->activeInfo = c;
                break;
            }
        }
        return true;
    }

    for (const auto& candidate : candidates) {
        hid_device* dev = hid_open_path(candidate.path.c_str());
        if (dev) {
            m_impl->handle = dev;
            m_impl->activeInfo = candidate;
            return true;
        }
    }

    m_impl->error = "检测到 G102 LIGHTSYNC，但无权限打开 /dev/hidraw*，请先安装 99-g102-hub.rules udev 规则";
    return false;
}

void HidapiTransport::close() {
    if (m_impl && m_impl->handle) {
        hid_close(m_impl->handle);
        m_impl->handle = nullptr;
    }
    if (m_impl) {
        m_impl->activeInfo.reset();
    }
}

bool HidapiTransport::isOpen() const {
    return m_impl && m_impl->handle != nullptr;
}

int HidapiTransport::writePacket(std::span<const uint8_t> data) {
    if (!isOpen()) {
        m_impl->error = "HID 设备未打开";
        return -1;
    }
    int res = hid_write(m_impl->handle, data.data(), data.size());
    if (res < 0) {
        m_impl->error = wideToUtf8(hid_error(m_impl->handle));
    }
    return res;
}

int HidapiTransport::readPacket(std::span<uint8_t> buffer, int timeoutMs) {
    if (!isOpen()) {
        m_impl->error = "HID 设备未打开";
        return -1;
    }
    int res = hid_read_timeout(m_impl->handle, buffer.data(), buffer.size(), timeoutMs);
    if (res < 0) {
        m_impl->error = wideToUtf8(hid_error(m_impl->handle));
    }
    return res;
}

std::string HidapiTransport::lastError() const {
    return m_impl ? m_impl->error : std::string{};
}

std::optional<HidDeviceInfo> HidapiTransport::activeDeviceInfo() const {
    return m_impl ? m_impl->activeInfo : std::nullopt;
}

} // namespace g102::hid

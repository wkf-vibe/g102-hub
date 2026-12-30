#include "hid/Hidpp20.h"

#include <algorithm>
#include <chrono>

namespace g102::hid {

Hidpp20::Hidpp20(IHidTransport& transport, uint8_t deviceIndex)
    : m_transport(transport), m_deviceIndex(deviceIndex) {}

void Hidpp20::clearFeatureCache() {
    m_featureCache.clear();
}

std::string Hidpp20::errorCodeToString(uint8_t code) {
    switch (code) {
        case 0x00: return "NoError";
        case 0x01: return "Unknown";
        case 0x02: return "InvalidArgument";
        case 0x03: return "OutOfRange";
        case 0x04: return "HwError";
        case 0x05: return "LogitechInternal";
        case 0x06: return "InvalidFeatureIndex";
        case 0x07: return "InvalidFunctionId";
        case 0x08: return "Busy";
        case 0x09: return "Unsupported";
        default: return "ErrorCode(0x" + std::to_string(code) + ")";
    }
}

bool Hidpp20::sendRawLong(uint8_t featureIndex,
                          uint8_t functionId,
                          std::span<const uint8_t> params) {
    std::array<uint8_t, kHidppLongLen> pkt{};
    pkt[0] = kHidppLongReportId;
    pkt[1] = m_deviceIndex;
    pkt[2] = featureIndex;
    pkt[3] = static_cast<uint8_t>(((functionId & 0x0F) << 4) | (kHidppSwId & 0x0F));
    const size_t copyLen = std::min(params.size(), static_cast<size_t>(16));
    std::copy_n(params.begin(), copyLen, pkt.begin() + 4);
    return m_transport.writePacket(pkt) >= 0;
}

HidppResponse Hidpp20::request(uint8_t featureIndex,
                               uint8_t functionId,
                               std::span<const uint8_t> params,
                               int timeoutMs) {
    HidppResponse resp;
    if (!m_transport.isOpen()) {
        resp.errorMessage = "HID 设备未连接";
        return resp;
    }

    std::array<uint8_t, kHidppLongLen> req{};
    req[0] = kHidppLongReportId;
    req[1] = m_deviceIndex;
    req[2] = featureIndex;
    req[3] = static_cast<uint8_t>(((functionId & 0x0F) << 4) | (kHidppSwId & 0x0F));
    const size_t copyLen = std::min(params.size(), static_cast<size_t>(16));
    std::copy_n(params.begin(), copyLen, req.begin() + 4);

    if (m_transport.writePacket(req) < 0) {
        resp.errorMessage = "HID 写入失败: " + m_transport.lastError();
        return resp;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    std::array<uint8_t, 64> buf{};

    while (true) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            resp.errorMessage = "等待 HID++ 响应超时";
            return resp;
        }
        const int remainingMs = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
        const int readLen = m_transport.readPacket(buf, std::max(1, remainingMs));
        if (readLen < 0) {
            resp.errorMessage = "HID 读取失败: " + m_transport.lastError();
            return resp;
        }
        if (readLen == 0) {
            continue;
        }
        if (readLen < static_cast<int>(kHidppShortLen)) {
            continue;
        }
        if (buf[0] != kHidppShortReportId && buf[0] != kHidppLongReportId) {
            continue;
        }
        if (buf[1] != m_deviceIndex) {
            continue;
        }

        // HID++ 2.0 error report: featureIndex == 0xFF, byte3 == offendingFeatureIndex,
        // byte4 == (funcId<<4)|swId, byte5 == errorCode
        if (buf[2] == 0xFF && buf[3] == featureIndex &&
            ((buf[4] >> 4) & 0x0F) == (functionId & 0x0F) &&
            (buf[4] & 0x0F) == (kHidppSwId & 0x0F)) {
            resp.ok = false;
            resp.errorCode = buf[5];
            resp.errorMessage = "HID++ 错误: " + errorCodeToString(buf[5]);
            return resp;
        }

        // Match response by featureIndex, functionId and swId (ignore async events where swId == 0)
        if (buf[2] == featureIndex &&
            ((buf[3] >> 4) & 0x0F) == (functionId & 0x0F) &&
            (buf[3] & 0x0F) == (kHidppSwId & 0x0F)) {
            resp.ok = true;
            const size_t payloadLen = std::min(static_cast<size_t>(readLen - 4), static_cast<size_t>(16));
            resp.paramLen = payloadLen;
            std::copy_n(buf.begin() + 4, payloadLen, resp.params.begin());
            return resp;
        }
    }
}

std::optional<std::pair<uint8_t, uint8_t>> Hidpp20::getProtocolVersion() {
    const std::array<uint8_t, 3> ping{0x00, 0x00, 0xAA};
    auto resp = request(0x00, 0x01, ping);
    if (!resp.ok || resp.paramLen < 3) {
        return std::nullopt;
    }
    return std::make_pair(resp.params[0], resp.params[1]);
}

std::optional<FeatureEntry> Hidpp20::getFeature(uint16_t featureId) {
    if (auto it = m_featureCache.find(featureId); it != m_featureCache.end()) {
        return it->second;
    }
    const std::array<uint8_t, 2> params{
        static_cast<uint8_t>((featureId >> 8) & 0xFF),
        static_cast<uint8_t>(featureId & 0xFF),
    };
    auto resp = request(0x00, 0x00, params);
    if (!resp.ok || resp.paramLen < 3 || resp.params[0] == 0x00) {
        return std::nullopt;
    }
    FeatureEntry entry;
    entry.id = featureId;
    entry.index = resp.params[0];
    entry.type = resp.params[1];
    entry.version = resp.params[2];
    m_featureCache[featureId] = entry;
    return entry;
}

std::vector<FeatureEntry> Hidpp20::enumerateFeatures() {
    std::vector<FeatureEntry> list;
    auto featSet = getFeature(FeatureId::IFeatureSet);
    if (!featSet) {
        return list;
    }
    auto countResp = request(featSet->index, 0x00);
    if (!countResp.ok || countResp.paramLen < 1) {
        return list;
    }
    const uint8_t count = countResp.params[0];
    list.reserve(count);
    for (uint8_t idx = 1; idx <= count; ++idx) {
        const std::array<uint8_t, 1> p{idx};
        auto r = request(featSet->index, 0x01, p);
        if (!r.ok || r.paramLen < 4) {
            continue;
        }
        FeatureEntry e;
        e.id = static_cast<uint16_t>((static_cast<uint16_t>(r.params[0]) << 8) | r.params[1]);
        e.index = idx;
        e.type = r.params[2];
        e.version = r.params[3];
        m_featureCache[e.id] = e;
        list.push_back(e);
    }
    return list;
}

} // namespace g102::hid

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace g102::hid {

// Standard CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) used by Logitech HID++ 0x8100 sectors.
inline uint16_t crc16Ccitt(std::span<const uint8_t> data) {
    uint16_t crc = 0xFFFF;
    for (uint8_t byte : data) {
        crc ^= static_cast<uint16_t>(byte) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000) {
                crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
            } else {
                crc = static_cast<uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

} // namespace g102::hid

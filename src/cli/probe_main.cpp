#include "hid/G102Protocol.h"
#include "hid/HidTransport.h"
#include "hid/Hidpp20.h"

#include <cstdio>
#include <cstring>
#include <iostream>

int main(int argc, char** argv) {
    bool testRgb = (argc > 1 && std::strcmp(argv[1], "--test-rgb") == 0);
    g102::hid::HidapiTransport transport;
    auto devices = transport.enumerateG102Devices();

    std::cout << "=== Logitech G102 LIGHTSYNC (046d:c092) 探测工具 ===\n";
    if (devices.empty()) {
        std::cout << "未找到 046d:c092 HID 设备。\n";
        return 1;
    }

    std::cout << "发现 " << devices.size() << " 个 HID 接口:\n";
    for (const auto& d : devices) {
        std::printf("  path=%s iface=%d usagePage=0x%04X usage=0x%04X product=\"%s\"\n",
                    d.path.c_str(), d.interfaceNumber, d.usagePage, d.usage, d.product.c_str());
    }

    g102::hid::G102Protocol proto(transport);
    if (!proto.connect()) {
        std::cout << "连接失败: " << proto.lastError() << "\n";
        return 2;
    }

    auto summary = proto.probeDevice();
    std::cout << "\n--- 设备摘要 (只读) ---\n";
    std::cout << "名称: " << summary.deviceName << "\n";
    std::cout << "固件: " << summary.firmwareVersion << "\n";
    std::printf("HID++ 协议版本: %u.%u\n", summary.protocolMajor, summary.protocolMinor);
    if (summary.currentDpi) std::cout << "当前 DPI: " << *summary.currentDpi << "\n";
    if (summary.reportRateHz) std::cout << "当前回报率: " << *summary.reportRateHz << " Hz\n";

    std::cout << "\n--- Feature 列表 (" << summary.features.size() << ") ---\n";
    for (const auto& f : summary.features) {
        std::printf("  idx=0x%02X  id=0x%04X  type=0x%02X  ver=%u\n",
                    f.index, f.id, f.type, f.version);
    }

    if (summary.onboardInfo) {
        const auto& o = *summary.onboardInfo;
        std::printf("\n--- 板载内存 (0x8100) ---\n");
        std::printf("  memoryModelId=0x%02X profileFormatId=0x%02X macroFormatId=0x%02X\n",
                    o.memoryModelId, o.profileFormatId, o.macroFormatId);
        std::printf("  profiles=%u (oob=%u) buttons=%u sectors=%u sectorSize=%u\n",
                    o.profileCount, o.profileCountOob, o.buttonCount, o.sectorCount, o.sectorSize);
        if (auto sec1 = proto.readSector(1, o.sectorSize)) {
            std::printf("\n--- 扇区 1 前 96 字节 (只读) ---\n");
            for (size_t i = 0; i < std::min<size_t>(96, sec1->size()); ++i) {
                if (i % 16 == 0) std::printf("  %02zX: ", i);
                std::printf("%02X ", (*sec1)[i]);
                if (i % 16 == 15) std::printf("\n");
            }
            const uint16_t storedCrc = static_cast<uint16_t>((static_cast<uint16_t>((*sec1)[sec1->size() - 2]) << 8) | (*sec1)[sec1->size() - 1]);
            std::printf("  末尾 CRC16: stored=0x%04X\n", storedCrc);
        }
    }

    if (testRgb) {
        g102::hid::Hidpp20 hidpp(transport);
        auto f8071 = hidpp.getFeature(0x8071);
        auto f8081 = hidpp.getFeature(0x8081);
        if (f8071) {
            std::printf("\n--- 0x8071 (idx=0x%02X) 函数扫描 ---\n", f8071->index);
            for (uint8_t fn = 0; fn <= 0x0A; ++fn) {
                auto r = hidpp.request(f8071->index, fn);
                std::printf("  0x8071 fn=0x%02X ok=%d err=%s\n", fn, r.ok, r.errorMessage.c_str());
            }
        }
        if (f8081) {
            std::printf("\n--- 0x8081 (idx=0x%02X) 函数扫描 ---\n", f8081->index);
            for (uint8_t fn = 0; fn <= 0x0A; ++fn) {
                auto r = hidpp.request(f8081->index, fn);
                std::printf("  0x8081 fn=0x%02X ok=%d err=%s\n", fn, r.ok, r.errorMessage.c_str());
            }
        }
    }

    return 0;
}

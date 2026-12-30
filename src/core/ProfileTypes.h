#pragma once

#include <QColor>
#include <QString>
#include <QStringList>
#include <array>
#include <cstdint>
#include <vector>

namespace g102::core {

inline constexpr int kMaxDpiLevels = 5;
inline constexpr int kMinDpi = 200;
inline constexpr int kMaxDpi = 8000;
inline constexpr int kDpiStep = 50;
inline constexpr int kButtonCount = 6; // Left, Right, Middle, Back, Forward, DPI Cycle

enum class RgbMode : int {
    Off = 0,
    Solid = 1,
    Cycle = 2,
    Breathing = 3,
    TripleBlend = 4,
    Wave = 5,
    SoftwareFlow = 6, // Software-driven real-time multi-color flow queue
};

enum class WaveDirection : int {
    LeftToRight = 0,
    RightToLeft = 1,
};

struct RgbConfig {
    RgbMode mode = RgbMode::TripleBlend;
    QColor primaryColor = QColor(0x00, 0xD2, 0xFF);
    std::array<QColor, 3> zoneColors = {
        QColor(0x00, 0xD2, 0xFF),
        QColor(0x7B, 0x2F, 0xF7),
        QColor(0xFF, 0x2E, 0x93),
    };
    int brightness = 100;         // 0..100
    int speedMs = 3000;           // 1000..20000 ms for hardware effects
    WaveDirection waveDirection = WaveDirection::LeftToRight;

    // Software-driven multi-color flow queue (used when mode == SoftwareFlow)
    std::vector<QColor> softwarePalette = {
        QColor(0x00, 0xD2, 0xFF),
        QColor(0x00, 0xFF, 0x9D),
        QColor(0x7B, 0x2F, 0xF7),
        QColor(0xFF, 0x2E, 0x93),
    };
    int softwareFps = 20;         // 5..30 FPS
    int softwareSpeed = 50;       // 1..100
};

struct DpiConfig {
    std::vector<int> levels = {800, 1600, 2400, 3200};
    int activeIndex = 1;          // 0-based index into levels
    int defaultIndex = 1;
    int reportRateHz = 1000;      // 125, 250, 500, 1000
};

enum class ButtonActionType : int {
    MouseButton = 0, // 1=Left, 2=Right, 3=Middle, 4=Back, 5=Forward
    KeyboardKey = 1, // USB HID usage + modifier bitmask
    MediaKey = 2,    // USB Consumer usage (Play/Pause, VolUp, VolDown, Mute, Next, Prev)
    Special = 3,     // DPI Cycle, DPI Up, DPI Down, DPI Shift, Profile Cycle
    Macro = 4,       // Onboard sequential macro
    Disabled = 5,    // True NOOP (0x00000000)
};

enum class SpecialAction : uint16_t {
    DpiUp = 0x0001,
    DpiDown = 0x0002,
    DpiCycle = 0x0003,
    DpiDefault = 0x0004,
    DpiShift = 0x0005,
    ProfileCycle = 0x0006,
};

enum class MacroStepType : int {
    KeyPress = 0,     // Press + release a HID key
    KeyDown = 1,
    KeyUp = 2,
    MouseClick = 3,   // 1..5
    DelayMs = 4,
};

struct MacroStep {
    MacroStepType type = MacroStepType::KeyPress;
    uint16_t code = 0;        // HID usage code or mouse button number (1..5)
    uint8_t modifiers = 0;    // HID modifier bitmask (LCtrl=0x01, LShift=0x02, LAlt=0x04, LMeta=0x08...)
    int delayMs = 20;         // Used for DelayMs or inter-step delay
};

enum class MacroTriggerMode : int {
    PlayOnce = 0,        // Execute once on press
    RepeatWhileHeld = 1, // Loop while button is held down (software mode)
    ToggleRepeat = 2,    // Press once to start looping, press again to stop (software mode)
};

struct ButtonBinding {
    ButtonActionType type = ButtonActionType::MouseButton;
    uint16_t code = 1;        // Mouse button 1..5 / HID key usage / Consumer usage / SpecialAction
    uint8_t modifiers = 0;    // Keyboard modifiers bitmask
    QString label;            // Human-friendly label
    std::vector<MacroStep> macroSteps;
    MacroTriggerMode macroTrigger = MacroTriggerMode::PlayOnce;
};

struct MouseProfile {
    QString id;
    QString name;
    QStringList appMatchers;  // KWin resourceClass / app IDs for auto-switch (e.g. "firefox", "steam_app_730")
    DpiConfig dpi;
    RgbConfig rgb;
    std::array<ButtonBinding, kButtonCount> buttons;

    static MouseProfile createDefault(const QString& id = QStringLiteral("default"),
                                      const QString& name = QStringLiteral("默认配置")) {
        MouseProfile p;
        p.id = id;
        p.name = name;
        p.buttons[0] = {ButtonActionType::MouseButton, 1, 0, QStringLiteral("左键"), {}};
        p.buttons[1] = {ButtonActionType::MouseButton, 2, 0, QStringLiteral("右键"), {}};
        p.buttons[2] = {ButtonActionType::MouseButton, 3, 0, QStringLiteral("中键"), {}};
        p.buttons[3] = {ButtonActionType::MouseButton, 4, 0, QStringLiteral("后退"), {}};
        p.buttons[4] = {ButtonActionType::MouseButton, 5, 0, QStringLiteral("前进"), {}};
        p.buttons[5] = {ButtonActionType::Special, static_cast<uint16_t>(SpecialAction::DpiCycle), 0, QStringLiteral("DPI 循环"), {}};
        return p;
    }
};

// Compact DPI levels to be strictly contiguous (200..8000, step 50, max 5) so G102 firmware never stops early on a 0 slot.
inline DpiConfig sanitizeDpiConfig(const DpiConfig& input) {
    DpiConfig out;
    out.levels.clear();
    for (int raw : input.levels) {
        if (raw <= 0) continue;
        int clamped = std::clamp(raw, kMinDpi, kMaxDpi);
        int rounded = ((clamped + kDpiStep / 2) / kDpiStep) * kDpiStep;
        if (static_cast<int>(out.levels.size()) < kMaxDpiLevels) {
            out.levels.push_back(rounded);
        }
    }
    if (out.levels.empty()) {
        out.levels.push_back(800);
    }
    const int maxIdx = static_cast<int>(out.levels.size()) - 1;
    out.activeIndex = std::clamp(input.activeIndex, 0, maxIdx);
    out.defaultIndex = std::clamp(input.defaultIndex, 0, maxIdx);

    switch (input.reportRateHz) {
        case 125:
        case 250:
        case 500:
        case 1000:
            out.reportRateHz = input.reportRateHz;
            break;
        default:
            out.reportRateHz = 1000;
            break;
    }
    return out;
}

} // namespace g102::core

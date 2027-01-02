#pragma once

#include "core/ProfileTypes.h"

#include <QObject>
#include <QString>
#include <array>
#include <atomic>
#include <mutex>
#include <thread>

namespace g102::core {

// Real-time software button remapping and macro execution engine for Host Mode.
// Uses Linux evdev (EVIOCGRAB on G102's input0 node) + /dev/uinput virtual mouse/keyboard
// for microsecond passthrough of motion/scroll and instant remapping/macro playback without
// writing to onboard Flash.
class SoftwareInputEngine : public QObject {
    Q_OBJECT

public:
    explicit SoftwareInputEngine(QObject* parent = nullptr);
    ~SoftwareInputEngine() override;

    SoftwareInputEngine(const SoftwareInputEngine&) = delete;
    SoftwareInputEngine& operator=(const SoftwareInputEngine&) = delete;

    // Hot-update bindings at any time (thread-safe, instant effect).
    void setBindings(const std::array<ButtonBinding, kButtonCount>& bindings);

    // Start/stop grabbing the G102 evdev node.
    bool start();
    void stop();

    bool isRunning() const { return m_running.load(); }
    QString lastError() const;

signals:
    void runningChanged();
    void deviceDisconnected();
    void specialActionTriggered(int actionCode, bool pressed);
    void errorOccurred(const QString& message);

private:
    int findAndOpenG102Evdev();
    int createVirtualUinput();
    void eventLoop();
    void handleButtonEvent(int slotIdx, bool pressed);
    void emitUinputEvent(uint16_t type, uint16_t code, int32_t value);
    void emitUinputSyn();
    void sendModifiers(uint8_t modifiers, bool pressed);
    void startMacroPlayback(int slotIdx, const ButtonBinding& binding);
    void stopMacroPlayback(int slotIdx);
    void stopAllMacros();
    void executeMacroStep(const MacroStep& step, const std::atomic<bool>& cancelFlag);
    bool sleepInterruptible(int ms, const std::atomic<bool>& cancelFlag);

    mutable std::mutex m_bindingsMutex;
    std::array<ButtonBinding, kButtonCount> m_bindings{};

    mutable std::mutex m_uinputMutex;
    int m_evdevFd = -1;
    int m_uinputFd = -1;

    std::atomic<bool> m_running{false};
    std::thread m_eventThread;

    // Per-slot active macro worker & cancellation state
    struct MacroSlotState {
        std::mutex mutex;
        std::atomic<bool> cancel{false};
        std::atomic<bool> toggleActive{false};
        std::thread worker;
    };
    std::array<MacroSlotState, kButtonCount> m_macroSlots{};

    mutable std::mutex m_errorMutex;
    QString m_lastError;
};

} // namespace g102::core

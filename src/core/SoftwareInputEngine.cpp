#include "core/SoftwareInputEngine.h"

#include "core/HidKeyMap.h"

#include <QDir>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace g102::core {

namespace {

constexpr uint16_t kLogitechVid = 0x046D;
constexpr uint16_t kG102LightsyncPid = 0xC092;

inline bool testBit(const unsigned long* bits, int bit) {
    return (bits[bit / (sizeof(unsigned long) * 8)] &
            (1UL << (bit % (sizeof(unsigned long) * 8)))) != 0;
}

} // namespace

SoftwareInputEngine::SoftwareInputEngine(QObject* parent) : QObject(parent) {
    m_bindings = MouseProfile::createDefault().buttons;
}

SoftwareInputEngine::~SoftwareInputEngine() {
    stop();
}

void SoftwareInputEngine::setBindings(const std::array<ButtonBinding, kButtonCount>& bindings) {
    std::lock_guard<std::mutex> lock(m_bindingsMutex);
    m_bindings = bindings;
}

QString SoftwareInputEngine::lastError() const {
    std::lock_guard<std::mutex> lock(m_errorMutex);
    return m_lastError;
}

int SoftwareInputEngine::findAndOpenG102Evdev() {
    QDir inputDir(QStringLiteral("/dev/input"));
    const QStringList entries = inputDir.entryList({QStringLiteral("event*")}, QDir::System | QDir::Files);

    bool sawPermissionError = false;
    for (const QString& entry : entries) {
        const QString fullPath = inputDir.filePath(entry);
        int fd = ::open(fullPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            if (errno == EACCES || errno == EPERM) {
                sawPermissionError = true;
            }
            continue;
        }

        input_id id{};
        if (::ioctl(fd, EVIOCGID, &id) == 0 &&
            id.vendor == kLogitechVid && id.product == kG102LightsyncPid) {
            unsigned long evBits[(EV_MAX / (sizeof(unsigned long) * 8)) + 1]{};
            unsigned long keyBits[(KEY_MAX / (sizeof(unsigned long) * 8)) + 1]{};
            if (::ioctl(fd, EVIOCGBIT(0, sizeof(evBits)), evBits) >= 0 &&
                ::ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) >= 0) {
                // Match the primary mouse event node (input0: has EV_REL + BTN_LEFT)
                if (testBit(evBits, EV_REL) && testBit(keyBits, BTN_LEFT)) {
                    return fd;
                }
            }
        }
        ::close(fd);
    }

    std::lock_guard<std::mutex> lock(m_errorMutex);
    if (sawPermissionError) {
        m_lastError = QStringLiteral("无权限读取 /dev/input/event*，请运行 ./packaging/install.sh 更新 udev 规则");
    } else {
        m_lastError = QStringLiteral("未找到 G102 LIGHTSYNC 主鼠标输入节点 (/dev/input/event*)");
    }
    return -1;
}

int SoftwareInputEngine::createVirtualUinput() {
    int fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        std::lock_guard<std::mutex> lock(m_errorMutex);
        m_lastError = QStringLiteral("无法打开 /dev/uinput（请运行 ./packaging/install.sh 更新 udev 规则）");
        return -1;
    }

    ::ioctl(fd, UI_SET_EVBIT, EV_SYN);
    ::ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ::ioctl(fd, UI_SET_EVBIT, EV_REL);

    // Relative axes (motion + standard & hi-res scroll wheels)
    ::ioctl(fd, UI_SET_RELBIT, REL_X);
    ::ioctl(fd, UI_SET_RELBIT, REL_Y);
    ::ioctl(fd, UI_SET_RELBIT, REL_WHEEL);
    ::ioctl(fd, UI_SET_RELBIT, REL_HWHEEL);
#ifdef REL_WHEEL_HI_RES
    ::ioctl(fd, UI_SET_RELBIT, REL_WHEEL_HI_RES);
#endif
#ifdef REL_HWHEEL_HI_RES
    ::ioctl(fd, UI_SET_RELBIT, REL_HWHEEL_HI_RES);
#endif

    // Mouse buttons
    for (uint16_t btn : {BTN_LEFT, BTN_RIGHT, BTN_MIDDLE, BTN_SIDE, BTN_EXTRA}) {
        ::ioctl(fd, UI_SET_KEYBIT, btn);
    }

    // Standard keyboard & media keys
    for (uint16_t key = KEY_ESC; key <= 248; ++key) {
        ::ioctl(fd, UI_SET_KEYBIT, key);
    }

    uinput_setup setup{};
    std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "G102 Hub Virtual Mouse & Keyboard");
    setup.id.bustype = BUS_USB;
    setup.id.vendor = kLogitechVid;
    setup.id.product = 0xC093; // Distinct virtual PID so we never re-open our own uinput device
    setup.id.version = 1;

    if (::ioctl(fd, UI_DEV_SETUP, &setup) < 0 || ::ioctl(fd, UI_DEV_CREATE) < 0) {
        ::close(fd);
        std::lock_guard<std::mutex> lock(m_errorMutex);
        m_lastError = QStringLiteral("创建虚拟 uinput 设备失败");
        return -1;
    }

    return fd;
}

bool SoftwareInputEngine::start() {
    if (m_running.load()) {
        return true;
    }

    {
        std::lock_guard<std::mutex> lock(m_errorMutex);
        m_lastError.clear();
    }

    int evFd = findAndOpenG102Evdev();
    if (evFd < 0) {
        emit errorOccurred(lastError());
        return false;
    }

    int uiFd = createVirtualUinput();
    if (uiFd < 0) {
        ::close(evFd);
        emit errorOccurred(lastError());
        return false;
    }

    // Brief settle time so libinput/KWin registers the virtual device before grabbing the physical one
    std::this_thread::sleep_for(std::chrono::milliseconds(80));

    if (::ioctl(evFd, EVIOCGRAB, 1) < 0) {
        ::ioctl(uiFd, UI_DEV_DESTROY);
        ::close(uiFd);
        ::close(evFd);
        {
            std::lock_guard<std::mutex> lock(m_errorMutex);
            m_lastError = QStringLiteral("独占 G102 输入节点 (EVIOCGRAB) 失败");
        }
        emit errorOccurred(lastError());
        return false;
    }

    m_evdevFd = evFd;
    m_uinputFd = uiFd;
    m_running.store(true);
    m_eventThread = std::thread(&SoftwareInputEngine::eventLoop, this);
    emit runningChanged();
    return true;
}

void SoftwareInputEngine::stop() {
    if (!m_running.exchange(false)) {
        return;
    }

    stopAllMacros();

    if (m_eventThread.joinable()) {
        m_eventThread.join();
    }

    if (m_evdevFd >= 0) {
        ::ioctl(m_evdevFd, EVIOCGRAB, 0);
        ::close(m_evdevFd);
        m_evdevFd = -1;
    }

    {
        std::lock_guard<std::mutex> lock(m_uinputMutex);
        if (m_uinputFd >= 0) {
            ::ioctl(m_uinputFd, UI_DEV_DESTROY);
            ::close(m_uinputFd);
            m_uinputFd = -1;
        }
    }

    emit runningChanged();
}

void SoftwareInputEngine::emitUinputEvent(uint16_t type, uint16_t code, int32_t value) {
    std::lock_guard<std::mutex> lock(m_uinputMutex);
    if (m_uinputFd < 0) return;
    input_event ev{};
    ev.type = type;
    ev.code = code;
    ev.value = value;
    (void)::write(m_uinputFd, &ev, sizeof(ev));
}

void SoftwareInputEngine::emitUinputSyn() {
    emitUinputEvent(EV_SYN, SYN_REPORT, 0);
}

void SoftwareInputEngine::sendModifiers(uint8_t modifiers, bool pressed) {
    static constexpr std::array<std::pair<uint8_t, uint16_t>, 4> kMods{{
        {0x01, KEY_LEFTCTRL},
        {0x02, KEY_LEFTSHIFT},
        {0x04, KEY_LEFTALT},
        {0x08, KEY_LEFTMETA},
    }};
    if (pressed) {
        for (auto [bit, key] : kMods) {
            if (modifiers & bit) emitUinputEvent(EV_KEY, key, 1);
        }
    } else {
        for (auto it = kMods.rbegin(); it != kMods.rend(); ++it) {
            if (modifiers & it->first) emitUinputEvent(EV_KEY, it->second, 0);
        }
    }
}

void SoftwareInputEngine::eventLoop() {
    pollfd pfd{};
    pfd.fd = m_evdevFd;
    pfd.events = POLLIN;

    bool unexpectedDisconnect = false;
    while (m_running.load()) {
        int ret = ::poll(&pfd, 1, 50);
        if (ret < 0) {
            if (errno == EINTR) continue;
            unexpectedDisconnect = true;
            break;
        }
        if (ret == 0) {
            continue;
        }
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            unexpectedDisconnect = true;
            break;
        }

        input_event ev{};
        while (::read(m_evdevFd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
            if (ev.type == EV_KEY) {
                const int slot = linuxButtonToSlotIndex(ev.code);
                if (slot >= 0) {
                    if (ev.value == 0 || ev.value == 1) {
                        handleButtonEvent(slot, ev.value == 1);
                    }
                    continue;
                }
            }
            // Passthrough motion, scroll wheels, MSC_SCAN, SYN_REPORT with minimal latency
            emitUinputEvent(ev.type, ev.code, ev.value);
        }
    }

    if (unexpectedDisconnect && m_running.load()) {
        {
            std::lock_guard<std::mutex> lock(m_errorMutex);
            m_lastError = QStringLiteral("检测到鼠标断开或休眠，等待重新连接...");
        }
        emit deviceDisconnected();
    }
}

void SoftwareInputEngine::handleButtonEvent(int slotIdx, bool pressed) {
    ButtonBinding binding;
    {
        std::lock_guard<std::mutex> lock(m_bindingsMutex);
        binding = m_bindings[slotIdx];
    }

    switch (binding.type) {
        case ButtonActionType::Disabled:
            return;

        case ButtonActionType::MouseButton: {
            const uint16_t code = mouseButtonToLinuxCode(binding.code);
            if (code != 0) {
                emitUinputEvent(EV_KEY, code, pressed ? 1 : 0);
                emitUinputSyn();
            }
            break;
        }

        case ButtonActionType::KeyboardKey: {
            const uint16_t key = hidKeyToLinuxKey(binding.code);
            if (key != 0) {
                if (pressed) {
                    sendModifiers(binding.modifiers, true);
                    emitUinputEvent(EV_KEY, key, 1);
                } else {
                    emitUinputEvent(EV_KEY, key, 0);
                    sendModifiers(binding.modifiers, false);
                }
                emitUinputSyn();
            }
            break;
        }

        case ButtonActionType::MediaKey: {
            const uint16_t key = hidMediaToLinuxKey(binding.code);
            if (key != 0) {
                emitUinputEvent(EV_KEY, key, pressed ? 1 : 0);
                emitUinputSyn();
            }
            break;
        }

        case ButtonActionType::Special: {
            emit specialActionTriggered(static_cast<int>(binding.code), pressed);
            break;
        }

        case ButtonActionType::Macro: {
            if (binding.macroSteps.empty()) return;
            auto& slot = m_macroSlots[slotIdx];
            if (binding.macroTrigger == MacroTriggerMode::PlayOnce) {
                if (pressed) {
                    startMacroPlayback(slotIdx, binding);
                }
            } else if (binding.macroTrigger == MacroTriggerMode::RepeatWhileHeld) {
                if (pressed) {
                    startMacroPlayback(slotIdx, binding);
                } else {
                    stopMacroPlayback(slotIdx);
                }
            } else if (binding.macroTrigger == MacroTriggerMode::ToggleRepeat) {
                if (pressed) {
                    if (slot.toggleActive.exchange(!slot.toggleActive.load())) {
                        stopMacroPlayback(slotIdx);
                    } else {
                        startMacroPlayback(slotIdx, binding);
                    }
                }
            }
            break;
        }
    }
}

bool SoftwareInputEngine::sleepInterruptible(int ms, const std::atomic<bool>& cancelFlag) {
    const int clamped = std::clamp(ms, 1, 60000);
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(clamped);
    while (!cancelFlag.load() && m_running.load()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= end) return true;
        const auto remain = std::chrono::duration_cast<std::chrono::milliseconds>(end - now);
        std::this_thread::sleep_for(std::min(remain, std::chrono::milliseconds(10)));
    }
    return false;
}

void SoftwareInputEngine::executeMacroStep(const MacroStep& step, const std::atomic<bool>& cancelFlag) {
    if (cancelFlag.load() || !m_running.load()) return;

    switch (step.type) {
        case MacroStepType::DelayMs:
            sleepInterruptible(step.delayMs, cancelFlag);
            break;

        case MacroStepType::KeyDown: {
            if (const uint16_t k = hidKeyToLinuxKey(step.code)) {
                emitUinputEvent(EV_KEY, k, 1);
                emitUinputSyn();
            }
            break;
        }

        case MacroStepType::KeyUp: {
            if (const uint16_t k = hidKeyToLinuxKey(step.code)) {
                emitUinputEvent(EV_KEY, k, 0);
                emitUinputSyn();
            }
            break;
        }

        case MacroStepType::KeyPress: {
            if (const uint16_t k = hidKeyToLinuxKey(step.code)) {
                sendModifiers(step.modifiers, true);
                emitUinputEvent(EV_KEY, k, 1);
                emitUinputSyn();
                sleepInterruptible(std::max(5, step.delayMs), cancelFlag);
                emitUinputEvent(EV_KEY, k, 0);
                sendModifiers(step.modifiers, false);
                emitUinputSyn();
            }
            break;
        }

        case MacroStepType::MouseClick: {
            if (const uint16_t btn = mouseButtonToLinuxCode(step.code)) {
                emitUinputEvent(EV_KEY, btn, 1);
                emitUinputSyn();
                sleepInterruptible(std::max(5, step.delayMs), cancelFlag);
                emitUinputEvent(EV_KEY, btn, 0);
                emitUinputSyn();
            }
            break;
        }
    }
}

void SoftwareInputEngine::startMacroPlayback(int slotIdx, const ButtonBinding& binding) {
    stopMacroPlayback(slotIdx);

    auto& slot = m_macroSlots[slotIdx];
    std::lock_guard<std::mutex> lock(slot.mutex);
    slot.cancel.store(false);
    const bool loop = (binding.macroTrigger != MacroTriggerMode::PlayOnce);

    slot.worker = std::thread([this, &slot, binding, loop]() {
        do {
            for (const auto& step : binding.macroSteps) {
                if (slot.cancel.load() || !m_running.load()) break;
                executeMacroStep(step, slot.cancel);
            }
            if (loop && !slot.cancel.load() && m_running.load()) {
                sleepInterruptible(15, slot.cancel);
            }
        } while (loop && !slot.cancel.load() && m_running.load());
        slot.toggleActive.store(false);
    });
}

void SoftwareInputEngine::stopMacroPlayback(int slotIdx) {
    auto& slot = m_macroSlots[slotIdx];
    slot.cancel.store(true);
    slot.toggleActive.store(false);
    std::lock_guard<std::mutex> lock(slot.mutex);
    if (slot.worker.joinable()) {
        slot.worker.join();
    }
}

void SoftwareInputEngine::stopAllMacros() {
    for (int i = 0; i < kButtonCount; ++i) {
        stopMacroPlayback(i);
    }
}

} // namespace g102::core

#include "core/AppController.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace g102::core {

AppController::AppController(QObject* parent)
    : QObject(parent),
      m_protocol(m_transport),
      m_softwareRgb(this),
      m_softwareInput(this),
      m_activeWindowService(this) {
    m_profileManager.load();

    connect(&m_softwareRgb, &SoftwareRgbEngine::frameReady,
            this, &AppController::onSoftwareRgbFrame);
    connect(&m_softwareInput, &SoftwareInputEngine::runningChanged,
            this, &AppController::softwareInputStateChanged);
    connect(&m_softwareInput, &SoftwareInputEngine::deviceDisconnected,
            this, &AppController::onInputDeviceDisconnected, Qt::QueuedConnection);
    connect(&m_softwareInput, &SoftwareInputEngine::errorOccurred,
            this, [this](const QString& msg) {
                emit softwareInputStateChanged();
                setStatus(msg);
            });
    connect(&m_softwareInput, &SoftwareInputEngine::specialActionTriggered,
            this, &AppController::onSpecialActionTriggered, Qt::QueuedConnection);
    connect(&m_activeWindowService, &ActiveWindowService::activeWindowChanged,
            this, &AppController::onActiveWindowChanged);

    m_activeWindowService.registerService();

    // Smooth 30 FPS local preview timer (automatically paused while minimized to tray)
    m_previewTimer.setInterval(33);
    connect(&m_previewTimer, &QTimer::timeout, this, &AppController::onPreviewTick);

    // Low-frequency hotplug/resume reconnect timer (only runs while disconnected)
    m_reconnectTimer.setInterval(3000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &AppController::onReconnectTick);

    reconnectDevice();
    syncSoftwareEngineState();
    syncSoftwareInputState();
}

AppController::~AppController() {
    m_softwareInput.stop();
    m_softwareRgb.stop();
    m_protocol.disconnect();
}

MouseProfile* AppController::currentProfile() {
    return m_profileManager.findById(m_profileManager.activeProfileId());
}

const MouseProfile* AppController::currentProfile() const {
    return m_profileManager.findById(m_profileManager.activeProfileId());
}

void AppController::setStatus(const QString& msg) {
    if (m_statusMessage != msg) {
        m_statusMessage = msg;
        emit statusMessageChanged();
    }
}

bool AppController::reconnectDevice() {
    if (m_protocol.connect()) {
        auto summary = m_protocol.probeDevice();
        m_connected = summary.connected;
        m_deviceName = summary.deviceName.empty()
                           ? QStringLiteral("G102 LIGHTSYNC Gaming Mouse")
                           : QString::fromStdString(summary.deviceName);
        m_firmwareVersion = summary.firmwareVersion.empty()
                                ? QStringLiteral("HID++ %1.%2").arg(summary.protocolMajor).arg(summary.protocolMinor)
                                : QString::fromStdString(summary.firmwareVersion);
        if (!onboardMemoryMode()) {
            // Enter Host Mode so live DPI, polling rate, and 0x8071/0x8081 RGB updates apply immediately
            m_protocol.setOnboardMode(false);
            if (const auto* p = currentProfile()) {
                m_protocol.applyProfile(*p, false);
            }
            setStatus(QStringLiteral("已连接 %1 — 软件实时模式 (Host Mode)").arg(m_deviceName));
        } else {
            m_protocol.setOnboardMode(true);
            setStatus(QStringLiteral("已连接 %1 — 板载内存模式 (Onboard Mode)").arg(m_deviceName));
        }
        syncSoftwareEngineState();
        syncSoftwareInputState();
        m_reconnectTimer.stop();
        emit deviceStateChanged();
        return true;
    }

    m_connected = false;
    m_deviceName = QStringLiteral("G102 LIGHTSYNC (未连接)");
    m_firmwareVersion = QStringLiteral("-");
    setStatus(QString::fromStdString(m_protocol.lastError()));
    if (!m_reconnectTimer.isActive()) {
        m_reconnectTimer.start();
    }
    emit deviceStateChanged();
    return false;
}

void AppController::setWindowVisible(bool visible) {
    m_windowVisible = visible;
    if (visible) {
        if (!m_previewTimer.isActive()) {
            m_previewTimer.start();
        }
        onPreviewTick();
    } else {
        m_previewTimer.stop();
    }
}

bool AppController::wouldLeaveNoLeftClick(int buttonIndex, ButtonActionType nextType, uint16_t nextCode) const {
    const auto* p = currentProfile();
    if (!p) return false;
    for (int i = 0; i < kButtonCount; ++i) {
        const ButtonActionType t = (i == buttonIndex) ? nextType : p->buttons[i].type;
        const uint16_t c = (i == buttonIndex) ? nextCode : p->buttons[i].code;
        if (t == ButtonActionType::MouseButton && c == 1) {
            return false;
        }
    }
    return true;
}

bool AppController::applyActiveProfileToHardware(bool writeToOnboard) {
    const auto* p = currentProfile();
    if (!p) return false;
    if (!m_connected && !reconnectDevice()) {
        return false;
    }

    const bool ok = m_protocol.applyProfile(*p, writeToOnboard);
    if (writeToOnboard && !onboardMemoryMode()) {
        // Return to Host Mode after saving onboard flash if user is in Software Live Mode
        m_protocol.setOnboardMode(false);
        m_protocol.applyProfile(*p, false);
    }
    syncSoftwareEngineState();
    if (ok) {
        setStatus(writeToOnboard
                      ? QStringLiteral("已将「%1」写入板载内存").arg(p->name)
                      : QStringLiteral("已实时应用「%1」").arg(p->name));
    } else {
        setStatus(QStringLiteral("应用配置失败: %1").arg(QString::fromStdString(m_protocol.lastError())));
    }
    return ok;
}

QVariantList AppController::profilesVariant() const {
    QVariantList list;
    for (const auto& p : m_profileManager.profiles()) {
        QVariantMap m;
        m["id"] = p.id;
        m["name"] = p.name;
        m["isDefault"] = (p.id == m_profileManager.defaultProfileId());
        m["isActive"] = (p.id == m_profileManager.activeProfileId());
        m["appMatchers"] = p.appMatchers;
        list.append(m);
    }
    return list;
}

QString AppController::activeProfileName() const {
    const auto* p = currentProfile();
    return p ? p->name : QStringLiteral("默认配置");
}

QStringList AppController::activeAppMatchers() const {
    const auto* p = currentProfile();
    return p ? p->appMatchers : QStringList{};
}

QVariantList AppController::dpiLevelsVariant() const {
    QVariantList list;
    const auto* p = currentProfile();
    if (!p) return list;
    for (int d : p->dpi.levels) list.append(d);
    return list;
}

int AppController::activeDpiIndex() const {
    const auto* p = currentProfile();
    return p ? p->dpi.activeIndex : 0;
}

int AppController::defaultDpiIndex() const {
    const auto* p = currentProfile();
    return p ? p->dpi.defaultIndex : 0;
}

int AppController::reportRateHz() const {
    const auto* p = currentProfile();
    return p ? p->dpi.reportRateHz : 1000;
}

int AppController::rgbMode() const {
    const auto* p = currentProfile();
    return p ? static_cast<int>(p->rgb.mode) : static_cast<int>(RgbMode::TripleBlend);
}

QColor AppController::primaryColor() const {
    const auto* p = currentProfile();
    return p ? p->rgb.primaryColor : QColor(0x00, 0xD2, 0xFF);
}

QColor AppController::zoneColor0() const {
    const auto* p = currentProfile();
    return p ? p->rgb.zoneColors[0] : QColor(0x00, 0xD2, 0xFF);
}

QColor AppController::zoneColor1() const {
    const auto* p = currentProfile();
    return p ? p->rgb.zoneColors[1] : QColor(0x7B, 0x2F, 0xF7);
}

QColor AppController::zoneColor2() const {
    const auto* p = currentProfile();
    return p ? p->rgb.zoneColors[2] : QColor(0xFF, 0x2E, 0x93);
}

int AppController::rgbBrightness() const {
    const auto* p = currentProfile();
    return p ? p->rgb.brightness : 100;
}

int AppController::rgbSpeedMs() const {
    const auto* p = currentProfile();
    return p ? p->rgb.speedMs : 3000;
}

int AppController::waveDirection() const {
    const auto* p = currentProfile();
    return p ? static_cast<int>(p->rgb.waveDirection) : 0;
}

QVariantList AppController::softwarePaletteVariant() const {
    QVariantList list;
    const auto* p = currentProfile();
    if (!p) return list;
    for (const auto& c : p->rgb.softwarePalette) list.append(c);
    return list;
}

int AppController::softwareSpeed() const {
    const auto* p = currentProfile();
    return p ? p->rgb.softwareSpeed : 50;
}

int AppController::softwareFps() const {
    const auto* p = currentProfile();
    return p ? p->rgb.softwareFps : 20;
}

QVariantList AppController::buttonsVariant() const {
    static const QStringList kSlotNames = {
        QStringLiteral("左键 (按键 1)"),
        QStringLiteral("右键 (按键 2)"),
        QStringLiteral("中键 (按键 3)"),
        QStringLiteral("后退侧键 (按键 4)"),
        QStringLiteral("前进侧键 (按键 5)"),
        QStringLiteral("DPI 键 (按键 6)"),
    };
    QVariantList list;
    const auto* p = currentProfile();
    if (!p) return list;
    for (int i = 0; i < kButtonCount; ++i) {
        const auto& b = p->buttons[i];
        QVariantMap m;
        m["index"] = i;
        m["slotName"] = kSlotNames[i];
        m["type"] = static_cast<int>(b.type);
        m["code"] = static_cast<int>(b.code);
        m["modifiers"] = static_cast<int>(b.modifiers);
        m["label"] = b.label;
        QVariantList steps;
        for (const auto& s : b.macroSteps) {
            QVariantMap sm;
            sm["type"] = static_cast<int>(s.type);
            sm["code"] = static_cast<int>(s.code);
            sm["modifiers"] = static_cast<int>(s.modifiers);
            sm["delayMs"] = s.delayMs;
            steps.append(sm);
        }
        m["macroSteps"] = steps;
        m["macroTrigger"] = static_cast<int>(b.macroTrigger);
        list.append(m);
    }
    return list;
}

void AppController::setSelectedButtonIndex(int idx) {
    const int clamped = std::clamp(idx, -1, kButtonCount - 1);
    if (m_selectedButtonIndex != clamped) {
        m_selectedButtonIndex = clamped;
        emit selectedButtonChanged();
    }
}

void AppController::setAutoSwitchEnabled(bool enabled) {
    if (m_profileManager.autoSwitchEnabled() != enabled) {
        m_profileManager.setAutoSwitchEnabled(enabled);
        m_profileManager.save();
        emit automationChanged();
    }
}

void AppController::setOnboardMemoryMode(bool onboard) {
    if (m_profileManager.onboardMemoryMode() == onboard) {
        return;
    }
    m_profileManager.setOnboardMemoryMode(onboard);
    m_profileManager.save();
    emit modeChanged();

    if (!m_connected && !reconnectDevice()) {
        return;
    }

    if (onboard) {
        m_softwareRgb.stop();
        m_softwareInput.stop();
        m_protocol.setOnboardMode(true);
        setStatus(QStringLiteral("已切换至「板载内存模式」：鼠标按内部 Flash 配置运行，退出软件依然生效"));
    } else {
        m_protocol.setOnboardMode(false);
        if (const auto* p = currentProfile()) {
            m_protocol.applyProfile(*p, false);
        }
        syncSoftwareEngineState();
        syncSoftwareInputState();
        setStatus(QStringLiteral("已切换至「软件实时模式」：DPI、回报率、RGB 与改键/宏全部实时生效"));
    }
}

QString AppController::autostartFilePath() const {
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return configDir + QStringLiteral("/autostart/g102-hub.desktop");
}

bool AppController::autostartEnabled() const {
    return QFileInfo::exists(autostartFilePath());
}

void AppController::setAutostartEnabled(bool enabled) {
    const QString path = autostartFilePath();
    if (enabled) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            const QString exe = QCoreApplication::applicationFilePath();
            const QString desktop = QStringLiteral(
                "[Desktop Entry]\n"
                "Type=Application\n"
                "Name=G102 Hub\n"
                "Comment=Logitech G102 LIGHTSYNC 控制端\n"
                "Exec=%1 --minimized\n"
                "Icon=input-mouse\n"
                "Terminal=false\n"
                "Categories=Utility;Settings;\n"
                "X-GNOME-Autostart-enabled=true\n").arg(exe);
            f.write(desktop.toUtf8());
        }
    } else {
        QFile::remove(path);
    }
    emit automationChanged();
}

bool AppController::kwinScriptInstalled() const {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return QFileInfo::exists(dataDir + QStringLiteral("/kwin/scripts/g102hub-window-watcher/metadata.json"));
}

// --- Sensitivity operations ---

void AppController::setDpiLevel(int index, int dpi) {
    auto* p = currentProfile();
    if (!p || index < 0 || index >= static_cast<int>(p->dpi.levels.size())) return;
    p->dpi.levels[index] = std::clamp(dpi, kMinDpi, kMaxDpi);
    p->dpi = sanitizeDpiConfig(p->dpi);
    m_profileManager.save();
    if (m_connected && index == p->dpi.activeIndex) {
        m_protocol.setLiveDpi(p->dpi.levels[index]);
    }
    emit activeProfileChanged();
}

void AppController::addDpiLevel(int dpi) {
    auto* p = currentProfile();
    if (!p || static_cast<int>(p->dpi.levels.size()) >= kMaxDpiLevels) return;
    p->dpi.levels.push_back(std::clamp(dpi, kMinDpi, kMaxDpi));
    p->dpi = sanitizeDpiConfig(p->dpi);
    m_profileManager.save();
    emit activeProfileChanged();
}

void AppController::removeDpiLevel(int index) {
    auto* p = currentProfile();
    if (!p || p->dpi.levels.size() <= 1 || index < 0 || index >= static_cast<int>(p->dpi.levels.size())) return;
    p->dpi.levels.erase(p->dpi.levels.begin() + index);
    p->dpi = sanitizeDpiConfig(p->dpi);
    m_profileManager.save();
    emit activeProfileChanged();
}

void AppController::setActiveDpiIndex(int index) {
    auto* p = currentProfile();
    if (!p || index < 0 || index >= static_cast<int>(p->dpi.levels.size())) return;
    p->dpi.activeIndex = index;
    m_profileManager.save();
    if (m_connected) {
        m_protocol.setLiveDpi(p->dpi.levels[index]);
        setStatus(QStringLiteral("当前 DPI 已切换至 %1").arg(p->dpi.levels[index]));
    }
    emit activeProfileChanged();
}

void AppController::setDefaultDpiIndex(int index) {
    auto* p = currentProfile();
    if (!p || index < 0 || index >= static_cast<int>(p->dpi.levels.size())) return;
    p->dpi.defaultIndex = index;
    m_profileManager.save();
    emit activeProfileChanged();
}

void AppController::setReportRateHz(int hz) {
    auto* p = currentProfile();
    if (!p) return;
    p->dpi.reportRateHz = hz;
    p->dpi = sanitizeDpiConfig(p->dpi);
    m_profileManager.save();
    if (m_connected) {
        m_protocol.setReportRateHz(p->dpi.reportRateHz);
        setStatus(QStringLiteral("回报率已设为 %1 Hz").arg(p->dpi.reportRateHz));
    }
    emit activeProfileChanged();
}

// --- RGB operations ---

void AppController::syncRgbToDevice() {
    const auto* p = currentProfile();
    if (!p) return;
    syncSoftwareEngineState();
    if (!m_connected) return;
    if (onboardMemoryMode()) {
        setStatus(QStringLiteral("当前为板载内存模式：切回「软件实时模式」可实时预览，或点左下角写入板载"));
        return;
    }
    if (p->rgb.mode != RgbMode::SoftwareFlow) {
        if (!m_protocol.applyHardwareRgb(p->rgb, true)) {
            setStatus(QStringLiteral("实时同步 RGB 失败: %1").arg(QString::fromStdString(m_protocol.lastError())));
        }
    }
}

void AppController::syncSoftwareEngineState() {
    const auto* p = currentProfile();
    if (!p || onboardMemoryMode()) {
        m_softwareRgb.stop();
        return;
    }
    m_softwareRgb.configure(p->rgb);
}

void AppController::syncSoftwareInputState() {
    const auto* p = currentProfile();
    if (!p || onboardMemoryMode()) {
        m_softwareInput.stop();
        return;
    }
    m_softwareInput.setBindings(p->buttons);
    if (!m_softwareInput.isRunning()) {
        m_softwareInput.start();
    }
}

void AppController::setRgbMode(int mode) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.mode = static_cast<RgbMode>(std::clamp(mode, 0, 6));
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::setPrimaryColor(const QColor& color) {
    auto* p = currentProfile();
    if (!p || !color.isValid()) return;
    p->rgb.primaryColor = color;
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::setZoneColor(int zoneIndex, const QColor& color) {
    auto* p = currentProfile();
    if (!p || zoneIndex < 0 || zoneIndex >= 3 || !color.isValid()) return;
    p->rgb.zoneColors[zoneIndex] = color;
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::setRgbBrightness(int brightness) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.brightness = std::clamp(brightness, 0, 100);
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::setRgbSpeedMs(int speedMs) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.speedMs = std::clamp(speedMs, 1000, 20000);
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::setWaveDirection(int direction) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.waveDirection = (direction == 1) ? WaveDirection::RightToLeft : WaveDirection::LeftToRight;
    m_profileManager.save();
    syncRgbToDevice();
    emit activeProfileChanged();
}

void AppController::addSoftwarePaletteColor(const QColor& color) {
    auto* p = currentProfile();
    if (!p || !color.isValid() || p->rgb.softwarePalette.size() >= 12) return;
    p->rgb.softwarePalette.push_back(color);
    m_profileManager.save();
    syncSoftwareEngineState();
    emit activeProfileChanged();
}

void AppController::removeSoftwarePaletteColor(int index) {
    auto* p = currentProfile();
    if (!p || p->rgb.softwarePalette.size() <= 2 ||
        index < 0 || index >= static_cast<int>(p->rgb.softwarePalette.size())) return;
    p->rgb.softwarePalette.erase(p->rgb.softwarePalette.begin() + index);
    m_profileManager.save();
    syncSoftwareEngineState();
    emit activeProfileChanged();
}

void AppController::updateSoftwarePaletteColor(int index, const QColor& color) {
    auto* p = currentProfile();
    if (!p || !color.isValid() || index < 0 || index >= static_cast<int>(p->rgb.softwarePalette.size())) return;
    p->rgb.softwarePalette[index] = color;
    m_profileManager.save();
    syncSoftwareEngineState();
    emit activeProfileChanged();
}

void AppController::setSoftwareSpeed(int speed) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.softwareSpeed = std::clamp(speed, 1, 100);
    m_profileManager.save();
    syncSoftwareEngineState();
    emit activeProfileChanged();
}

void AppController::setSoftwareFps(int fps) {
    auto* p = currentProfile();
    if (!p) return;
    p->rgb.softwareFps = std::clamp(fps, 5, 30);
    m_profileManager.save();
    syncSoftwareEngineState();
    emit activeProfileChanged();
}

// --- Button & macro operations ---

void AppController::setButtonBinding(int buttonIndex, int actionType, int code, int modifiers, const QString& label) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    const auto nextType = static_cast<ButtonActionType>(std::clamp(actionType, 0, 5));
    const auto nextCode = static_cast<uint16_t>(std::max(0, code));
    if (wouldLeaveNoLeftClick(buttonIndex, nextType, nextCode)) {
        setStatus(QStringLiteral("安全保护：至少需要保留一个按键作为左键，防止无法点击界面（可先将其他键设为左键后再修改）"));
        emit activeProfileChanged();
        return;
    }
    auto& b = p->buttons[buttonIndex];
    b.type = nextType;
    b.code = nextCode;
    b.modifiers = static_cast<uint8_t>(modifiers & 0xFF);
    b.label = label;
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::addMacroStep(int buttonIndex, int stepType, int code, int modifiers, int delayMs) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    if (wouldLeaveNoLeftClick(buttonIndex, ButtonActionType::Macro, 0)) {
        setStatus(QStringLiteral("安全保护：不能将唯一的左键绑定为宏，请先保留其他左键"));
        emit activeProfileChanged();
        return;
    }
    MacroStep s;
    s.type = static_cast<MacroStepType>(std::clamp(stepType, 0, 4));
    s.code = static_cast<uint16_t>(std::max(0, code));
    s.modifiers = static_cast<uint8_t>(modifiers & 0xFF);
    s.delayMs = std::clamp(delayMs, 5, 10000);
    p->buttons[buttonIndex].macroSteps.push_back(s);
    p->buttons[buttonIndex].type = ButtonActionType::Macro;
    if (p->buttons[buttonIndex].label.isEmpty() || !p->buttons[buttonIndex].label.startsWith(QStringLiteral("宏"))) {
        p->buttons[buttonIndex].label = QStringLiteral("宏 (%1 步)").arg(p->buttons[buttonIndex].macroSteps.size());
    }
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::removeMacroStep(int buttonIndex, int stepIndex) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    auto& steps = p->buttons[buttonIndex].macroSteps;
    if (stepIndex < 0 || stepIndex >= static_cast<int>(steps.size())) return;
    steps.erase(steps.begin() + stepIndex);
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::moveMacroStep(int buttonIndex, int fromIndex, int toIndex) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    auto& steps = p->buttons[buttonIndex].macroSteps;
    if (fromIndex < 0 || fromIndex >= static_cast<int>(steps.size()) ||
        toIndex < 0 || toIndex >= static_cast<int>(steps.size()) || fromIndex == toIndex) return;
    std::swap(steps[fromIndex], steps[toIndex]);
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::clearMacroSteps(int buttonIndex) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    p->buttons[buttonIndex].macroSteps.clear();
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::setMacroTriggerMode(int buttonIndex, int triggerMode) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    p->buttons[buttonIndex].macroTrigger = static_cast<MacroTriggerMode>(std::clamp(triggerMode, 0, 2));
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

void AppController::resetButtonToDefault(int buttonIndex) {
    auto* p = currentProfile();
    if (!p || buttonIndex < 0 || buttonIndex >= kButtonCount) return;
    const auto def = MouseProfile::createDefault();
    p->buttons[buttonIndex] = def.buttons[buttonIndex];
    m_profileManager.save();
    syncSoftwareInputState();
    emit activeProfileChanged();
}

// --- Profile management ---

void AppController::selectProfile(const QString& id, bool syncHardware) {
    if (!m_profileManager.findById(id)) return;
    m_profileManager.setActiveProfileId(id);
    m_profileManager.save();
    emit profilesChanged();
    emit activeProfileChanged();
    if (syncHardware) {
        applyActiveProfileToHardware(false);
    } else {
        syncSoftwareEngineState();
    }
    syncSoftwareInputState();
}

void AppController::createProfile(const QString& name) {
    auto& p = m_profileManager.createProfile(name.trimmed());
    m_profileManager.setActiveProfileId(p.id);
    m_profileManager.save();
    emit profilesChanged();
    emit activeProfileChanged();
    setStatus(QStringLiteral("已创建预设「%1」").arg(p.name));
}

void AppController::renameProfile(const QString& id, const QString& newName) {
    auto* p = m_profileManager.findById(id);
    if (!p || newName.trimmed().isEmpty()) return;
    p->name = newName.trimmed();
    m_profileManager.save();
    emit profilesChanged();
    emit activeProfileChanged();
}

void AppController::deleteProfile(const QString& id) {
    if (m_profileManager.deleteProfile(id)) {
        m_profileManager.save();
        emit profilesChanged();
        emit activeProfileChanged();
        syncSoftwareEngineState();
    }
}

void AppController::setDefaultProfile(const QString& id) {
    m_profileManager.setDefaultProfileId(id);
    m_profileManager.save();
    emit profilesChanged();
}

void AppController::addAppMatcher(const QString& matcher) {
    auto* p = currentProfile();
    const QString cleaned = matcher.trimmed();
    if (!p || cleaned.isEmpty() || p->appMatchers.contains(cleaned, Qt::CaseInsensitive)) return;
    p->appMatchers.append(cleaned);
    m_profileManager.save();
    emit profilesChanged();
    emit activeProfileChanged();
}

void AppController::removeAppMatcher(int index) {
    auto* p = currentProfile();
    if (!p || index < 0 || index >= p->appMatchers.size()) return;
    p->appMatchers.removeAt(index);
    m_profileManager.save();
    emit profilesChanged();
    emit activeProfileChanged();
}

QVariantList AppController::commonKeyboardKeys() const {
    struct KeyDef { const char* name; int hid; };
    static constexpr KeyDef kKeys[] = {
        {"A", 0x04}, {"B", 0x05}, {"C", 0x06}, {"D", 0x07}, {"E", 0x08}, {"F", 0x09},
        {"G", 0x0A}, {"H", 0x0B}, {"I", 0x0C}, {"J", 0x0D}, {"K", 0x0E}, {"L", 0x0F},
        {"M", 0x10}, {"N", 0x11}, {"O", 0x12}, {"P", 0x13}, {"Q", 0x14}, {"R", 0x15},
        {"S", 0x16}, {"T", 0x17}, {"U", 0x18}, {"V", 0x19}, {"W", 0x1A}, {"X", 0x1B},
        {"Y", 0x1C}, {"Z", 0x1D},
        {"1", 0x1E}, {"2", 0x1F}, {"3", 0x20}, {"4", 0x21}, {"5", 0x22},
        {"6", 0x23}, {"7", 0x24}, {"8", 0x25}, {"9", 0x26}, {"0", 0x27},
        {"Enter", 0x28}, {"Esc", 0x29}, {"Backspace", 0x2A}, {"Tab", 0x2B}, {"Space", 0x2C},
        {"F1", 0x3A}, {"F2", 0x3B}, {"F3", 0x3C}, {"F4", 0x3D}, {"F5", 0x3E}, {"F6", 0x3F},
        {"F7", 0x40}, {"F8", 0x41}, {"F9", 0x42}, {"F10", 0x43}, {"F11", 0x44}, {"F12", 0x45},
        {"Home", 0x4A}, {"PageUp", 0x4B}, {"Delete", 0x4C}, {"End", 0x4D}, {"PageDown", 0x4E},
        {"Right", 0x4F}, {"Left", 0x50}, {"Down", 0x51}, {"Up", 0x52},
    };
    QVariantList list;
    for (const auto& k : kKeys) {
        QVariantMap m;
        m["name"] = QString::fromLatin1(k.name);
        m["code"] = k.hid;
        list.append(m);
    }
    return list;
}

QVariantList AppController::commonMediaKeys() const {
    struct MediaDef { const char* name; int usage; };
    static constexpr MediaDef kMedia[] = {
        {"播放 / 暂停", 0x00CD},
        {"下一曲", 0x00B5},
        {"上一曲", 0x00B6},
        {"静音", 0x00E2},
        {"音量 +", 0x00E9},
        {"音量 -", 0x00EA},
    };
    QVariantList list;
    for (const auto& k : kMedia) {
        QVariantMap m;
        m["name"] = QString::fromUtf8(k.name);
        m["code"] = k.usage;
        list.append(m);
    }
    return list;
}

// --- Slots ---

void AppController::onSoftwareRgbFrame(const QColor& left, const QColor& center, const QColor& right, int brightness) {
    m_previewZones = {left, center, right};
    emit previewZonesChanged();
    if (m_connected) {
        m_protocol.setLightsyncZonesDirect(m_previewZones, brightness);
    }
}

void AppController::onActiveWindowChanged(const QString& resourceClass, const QString& /*caption*/) {
    m_lastActiveWindow = resourceClass;
    emit lastActiveWindowChanged();

    if (!m_profileManager.autoSwitchEnabled()) return;
    const QString targetId = m_profileManager.matchProfileForWindow(resourceClass);
    if (!targetId.isEmpty() && targetId != m_profileManager.activeProfileId()) {
        selectProfile(targetId, true);
        setStatus(QStringLiteral("检测到窗口「%1」，已自动切换至「%2」")
                      .arg(resourceClass, activeProfileName()));
    }
}

void AppController::onSpecialActionTriggered(int actionCode, bool pressed) {
    auto* p = currentProfile();
    if (!p) return;
    const int count = static_cast<int>(p->dpi.levels.size());
    if (count <= 0) return;

    switch (static_cast<SpecialAction>(actionCode)) {
        case SpecialAction::DpiUp:
            if (pressed && p->dpi.activeIndex + 1 < count) {
                setActiveDpiIndex(p->dpi.activeIndex + 1);
            }
            break;
        case SpecialAction::DpiDown:
            if (pressed && p->dpi.activeIndex > 0) {
                setActiveDpiIndex(p->dpi.activeIndex - 1);
            }
            break;
        case SpecialAction::DpiCycle:
            if (pressed) {
                setActiveDpiIndex((p->dpi.activeIndex + 1) % count);
            }
            break;
        case SpecialAction::DpiDefault:
            if (pressed) {
                setActiveDpiIndex(p->dpi.defaultIndex);
            }
            break;
        case SpecialAction::DpiShift:
            if (pressed) {
                m_dpiBeforeShift = p->dpi.activeIndex;
                setActiveDpiIndex(0);
            } else if (m_dpiBeforeShift >= 0 && m_dpiBeforeShift < count) {
                setActiveDpiIndex(m_dpiBeforeShift);
                m_dpiBeforeShift = -1;
            }
            break;
        case SpecialAction::ProfileCycle:
            if (pressed && m_profileManager.profiles().size() > 1) {
                const auto& list = m_profileManager.profiles();
                for (size_t i = 0; i < list.size(); ++i) {
                    if (list[i].id == m_profileManager.activeProfileId()) {
                        selectProfile(list[(i + 1) % list.size()].id, true);
                        break;
                    }
                }
            }
            break;
    }
}

void AppController::onInputDeviceDisconnected() {
    m_softwareInput.stop();
    m_softwareRgb.stop();
    m_protocol.disconnect();
    m_connected = false;
    m_deviceName = QStringLiteral("G102 LIGHTSYNC (已断开，等待重连)");
    setStatus(QStringLiteral("检测到 G102 断开或系统休眠，正在自动等待重连..."));
    emit deviceStateChanged();
    if (!m_reconnectTimer.isActive()) {
        m_reconnectTimer.start();
    }
}

void AppController::onReconnectTick() {
    if (!m_connected) {
        reconnectDevice();
    } else if (!onboardMemoryMode() && !m_softwareInput.isRunning()) {
        syncSoftwareInputState();
        if (m_softwareInput.isRunning()) {
            m_reconnectTimer.stop();
        }
    } else {
        m_reconnectTimer.stop();
    }
}

void AppController::onPreviewTick() {
    const auto* p = currentProfile();
    if (!p || p->rgb.mode == RgbMode::SoftwareFlow) {
        return; // SoftwareFlow drives previewZones directly
    }

    const double b = static_cast<double>(std::clamp(p->rgb.brightness, 0, 100)) / 100.0;
    const double speedSec = std::max(1.0, static_cast<double>(p->rgb.speedMs) / 1000.0);
    m_previewPhase += 0.033 / speedSec;
    if (m_previewPhase >= 1.0) m_previewPhase -= 1.0;

    auto dim = [b](const QColor& c, double factor = 1.0) {
        const double s = b * factor;
        return QColor(static_cast<int>(c.red() * s),
                      static_cast<int>(c.green() * s),
                      static_cast<int>(c.blue() * s));
    };

    std::array<QColor, 3> next{};
    switch (p->rgb.mode) {
        case RgbMode::Off:
            next = {QColor(24, 26, 30), QColor(24, 26, 30), QColor(24, 26, 30)};
            break;
        case RgbMode::Solid: {
            const QColor c = dim(p->rgb.primaryColor);
            next = {c, c, c};
            break;
        }
        case RgbMode::Breathing: {
            const double pulse = 0.15 + 0.85 * (0.5 - 0.5 * std::cos(m_previewPhase * 2.0 * M_PI));
            const QColor c = dim(p->rgb.primaryColor, pulse);
            next = {c, c, c};
            break;
        }
        case RgbMode::Cycle: {
            const QColor c = dim(QColor::fromHsvF(m_previewPhase, 0.92, 1.0));
            next = {c, c, c};
            break;
        }
        case RgbMode::TripleBlend:
            next = {dim(p->rgb.zoneColors[0]), dim(p->rgb.zoneColors[1]), dim(p->rgb.zoneColors[2])};
            break;
        case RgbMode::Wave: {
            const double dir = (p->rgb.waveDirection == WaveDirection::RightToLeft) ? -1.0 : 1.0;
            for (int i = 0; i < 3; ++i) {
                double h = m_previewPhase + dir * (i * 0.16);
                h = h - std::floor(h);
                next[i] = dim(QColor::fromHsvF(h, 0.95, 1.0));
            }
            break;
        }
        case RgbMode::SoftwareFlow:
            return;
    }

    if (next != m_previewZones) {
        m_previewZones = next;
        emit previewZonesChanged();
    }
}

} // namespace g102::core

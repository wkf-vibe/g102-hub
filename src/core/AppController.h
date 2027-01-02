#pragma once

#include "core/ActiveWindowService.h"
#include "core/ProfileManager.h"
#include "core/SoftwareInputEngine.h"
#include "core/SoftwareRgbEngine.h"
#include "hid/G102Protocol.h"
#include "hid/HidTransport.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace g102::core {

class AppController : public QObject {
    Q_OBJECT

    // Device status
    Q_PROPERTY(bool connected READ connected NOTIFY deviceStateChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY deviceStateChanged)
    Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY deviceStateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString lastActiveWindow READ lastActiveWindow NOTIFY lastActiveWindowChanged)

    // Profiles & automation
    Q_PROPERTY(QVariantList profiles READ profilesVariant NOTIFY profilesChanged)
    Q_PROPERTY(QString activeProfileId READ activeProfileId NOTIFY activeProfileChanged)
    Q_PROPERTY(QString activeProfileName READ activeProfileName NOTIFY activeProfileChanged)
    Q_PROPERTY(QString defaultProfileId READ defaultProfileId NOTIFY profilesChanged)
    Q_PROPERTY(QStringList activeAppMatchers READ activeAppMatchers NOTIFY activeProfileChanged)
    Q_PROPERTY(bool autoSwitchEnabled READ autoSwitchEnabled WRITE setAutoSwitchEnabled NOTIFY automationChanged)
    Q_PROPERTY(bool autostartEnabled READ autostartEnabled WRITE setAutostartEnabled NOTIFY automationChanged)
    Q_PROPERTY(bool kwinScriptInstalled READ kwinScriptInstalled NOTIFY automationChanged)
    Q_PROPERTY(bool onboardMemoryMode READ onboardMemoryMode WRITE setOnboardMemoryMode NOTIFY modeChanged)
    Q_PROPERTY(bool softwareInputRunning READ softwareInputRunning NOTIFY softwareInputStateChanged)
    Q_PROPERTY(QString softwareInputError READ softwareInputError NOTIFY softwareInputStateChanged)

    // Sensitivity (DPI & Report Rate)
    Q_PROPERTY(QVariantList dpiLevels READ dpiLevelsVariant NOTIFY activeProfileChanged)
    Q_PROPERTY(int activeDpiIndex READ activeDpiIndex NOTIFY activeProfileChanged)
    Q_PROPERTY(int defaultDpiIndex READ defaultDpiIndex NOTIFY activeProfileChanged)
    Q_PROPERTY(int reportRateHz READ reportRateHz NOTIFY activeProfileChanged)

    // RGB
    Q_PROPERTY(int rgbMode READ rgbMode NOTIFY activeProfileChanged)
    Q_PROPERTY(QColor primaryColor READ primaryColor NOTIFY activeProfileChanged)
    Q_PROPERTY(QColor zoneColor0 READ zoneColor0 NOTIFY activeProfileChanged)
    Q_PROPERTY(QColor zoneColor1 READ zoneColor1 NOTIFY activeProfileChanged)
    Q_PROPERTY(QColor zoneColor2 READ zoneColor2 NOTIFY activeProfileChanged)
    Q_PROPERTY(int rgbBrightness READ rgbBrightness NOTIFY activeProfileChanged)
    Q_PROPERTY(int rgbSpeedMs READ rgbSpeedMs NOTIFY activeProfileChanged)
    Q_PROPERTY(int waveDirection READ waveDirection NOTIFY activeProfileChanged)
    Q_PROPERTY(QVariantList softwarePalette READ softwarePaletteVariant NOTIFY activeProfileChanged)
    Q_PROPERTY(int softwareSpeed READ softwareSpeed NOTIFY activeProfileChanged)
    Q_PROPERTY(int softwareFps READ softwareFps NOTIFY activeProfileChanged)

    // Live 3-zone preview colors rendered on MouseCanvas
    Q_PROPERTY(QColor previewZone0 READ previewZone0 NOTIFY previewZonesChanged)
    Q_PROPERTY(QColor previewZone1 READ previewZone1 NOTIFY previewZonesChanged)
    Q_PROPERTY(QColor previewZone2 READ previewZone2 NOTIFY previewZonesChanged)

    // Buttons & macros
    Q_PROPERTY(QVariantList buttons READ buttonsVariant NOTIFY activeProfileChanged)
    Q_PROPERTY(int selectedButtonIndex READ selectedButtonIndex WRITE setSelectedButtonIndex NOTIFY selectedButtonChanged)

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    // Property getters
    bool connected() const { return m_connected; }
    QString deviceName() const { return m_deviceName; }
    QString firmwareVersion() const { return m_firmwareVersion; }
    QString statusMessage() const { return m_statusMessage; }
    QString lastActiveWindow() const { return m_lastActiveWindow; }

    QVariantList profilesVariant() const;
    QString activeProfileId() const { return m_profileManager.activeProfileId(); }
    QString activeProfileName() const;
    QString defaultProfileId() const { return m_profileManager.defaultProfileId(); }
    QStringList activeAppMatchers() const;
    bool autoSwitchEnabled() const { return m_profileManager.autoSwitchEnabled(); }
    bool autostartEnabled() const;
    bool kwinScriptInstalled() const;
    bool onboardMemoryMode() const { return m_profileManager.onboardMemoryMode(); }
    void setOnboardMemoryMode(bool onboard);
    bool softwareInputRunning() const { return m_softwareInput.isRunning(); }
    QString softwareInputError() const { return m_softwareInput.lastError(); }

    QVariantList dpiLevelsVariant() const;
    int activeDpiIndex() const;
    int defaultDpiIndex() const;
    int reportRateHz() const;

    int rgbMode() const;
    QColor primaryColor() const;
    QColor zoneColor0() const;
    QColor zoneColor1() const;
    QColor zoneColor2() const;
    int rgbBrightness() const;
    int rgbSpeedMs() const;
    int waveDirection() const;
    QVariantList softwarePaletteVariant() const;
    int softwareSpeed() const;
    int softwareFps() const;

    QColor previewZone0() const { return m_previewZones[0]; }
    QColor previewZone1() const { return m_previewZones[1]; }
    QColor previewZone2() const { return m_previewZones[2]; }

    QVariantList buttonsVariant() const;
    int selectedButtonIndex() const { return m_selectedButtonIndex; }
    void setSelectedButtonIndex(int idx);

    void setAutoSwitchEnabled(bool enabled);
    void setAutostartEnabled(bool enabled);

    // Invokable actions from QML & Tray
    Q_INVOKABLE bool reconnectDevice();
    Q_INVOKABLE bool applyActiveProfileToHardware(bool writeToOnboard = true);
    Q_INVOKABLE void setWindowVisible(bool visible);

    // Sensitivity operations
    Q_INVOKABLE void setDpiLevel(int index, int dpi);
    Q_INVOKABLE void addDpiLevel(int dpi = 1200);
    Q_INVOKABLE void removeDpiLevel(int index);
    Q_INVOKABLE void setActiveDpiIndex(int index);
    Q_INVOKABLE void setDefaultDpiIndex(int index);
    Q_INVOKABLE void setReportRateHz(int hz);

    // RGB operations
    Q_INVOKABLE void setRgbMode(int mode);
    Q_INVOKABLE void setPrimaryColor(const QColor& color);
    Q_INVOKABLE void setZoneColor(int zoneIndex, const QColor& color);
    Q_INVOKABLE void setRgbBrightness(int brightness);
    Q_INVOKABLE void setRgbSpeedMs(int speedMs);
    Q_INVOKABLE void setWaveDirection(int direction);
    Q_INVOKABLE void addSoftwarePaletteColor(const QColor& color);
    Q_INVOKABLE void removeSoftwarePaletteColor(int index);
    Q_INVOKABLE void updateSoftwarePaletteColor(int index, const QColor& color);
    Q_INVOKABLE void setSoftwareSpeed(int speed);
    Q_INVOKABLE void setSoftwareFps(int fps);

    // Button & macro operations
    Q_INVOKABLE void setButtonBinding(int buttonIndex, int actionType, int code, int modifiers, const QString& label);
    Q_INVOKABLE void addMacroStep(int buttonIndex, int stepType, int code, int modifiers, int delayMs);
    Q_INVOKABLE void removeMacroStep(int buttonIndex, int stepIndex);
    Q_INVOKABLE void moveMacroStep(int buttonIndex, int fromIndex, int toIndex);
    Q_INVOKABLE void clearMacroSteps(int buttonIndex);
    Q_INVOKABLE void setMacroTriggerMode(int buttonIndex, int triggerMode);
    Q_INVOKABLE void resetButtonToDefault(int buttonIndex);

    // Profile operations
    Q_INVOKABLE void selectProfile(const QString& id, bool syncHardware = true);
    Q_INVOKABLE void createProfile(const QString& name);
    Q_INVOKABLE void renameProfile(const QString& id, const QString& newName);
    Q_INVOKABLE void deleteProfile(const QString& id);
    Q_INVOKABLE void setDefaultProfile(const QString& id);
    Q_INVOKABLE void addAppMatcher(const QString& matcher);
    Q_INVOKABLE void removeAppMatcher(int index);

    // Reference lists for QML dropdowns
    Q_INVOKABLE QVariantList commonKeyboardKeys() const;
    Q_INVOKABLE QVariantList commonMediaKeys() const;

    const ProfileManager& profileManager() const { return m_profileManager; }

signals:
    void deviceStateChanged();
    void statusMessageChanged();
    void lastActiveWindowChanged();
    void profilesChanged();
    void activeProfileChanged();
    void automationChanged();
    void modeChanged();
    void softwareInputStateChanged();
    void previewZonesChanged();
    void selectedButtonChanged();

private slots:
    void onSoftwareRgbFrame(const QColor& left, const QColor& center, const QColor& right, int brightness);
    void onActiveWindowChanged(const QString& resourceClass, const QString& caption);
    void onSpecialActionTriggered(int actionCode, bool pressed);
    void onInputDeviceDisconnected();
    void onReconnectTick();
    void onPreviewTick();

private:
    MouseProfile* currentProfile();
    const MouseProfile* currentProfile() const;
    bool wouldLeaveNoLeftClick(int buttonIndex, ButtonActionType nextType, uint16_t nextCode) const;
    void setStatus(const QString& msg);
    void syncRgbToDevice();
    void syncSoftwareEngineState();
    void syncSoftwareInputState();
    QString autostartFilePath() const;

    hid::HidapiTransport m_transport;
    hid::G102Protocol m_protocol;
    ProfileManager m_profileManager;
    SoftwareRgbEngine m_softwareRgb;
    SoftwareInputEngine m_softwareInput;
    ActiveWindowService m_activeWindowService;
    int m_dpiBeforeShift = -1;

    bool m_connected = false;
    QString m_deviceName = QStringLiteral("G102 LIGHTSYNC (未连接)");
    QString m_firmwareVersion = QStringLiteral("-");
    QString m_statusMessage;
    QString m_lastActiveWindow;
    int m_selectedButtonIndex = -1;

    std::array<QColor, 3> m_previewZones{
        QColor(0x00, 0xD2, 0xFF),
        QColor(0x7B, 0x2F, 0xF7),
        QColor(0xFF, 0x2E, 0x93),
    };
    QTimer m_previewTimer;
    QTimer m_reconnectTimer;
    bool m_windowVisible = true;
    double m_previewPhase = 0.0;
};

} // namespace g102::core

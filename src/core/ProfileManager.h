#pragma once

#include "core/ProfileTypes.h"

#include <QObject>
#include <QString>
#include <vector>

namespace g102::core {

class ProfileManager {
public:
    explicit ProfileManager(const QString& configPath = {});

    bool load();
    bool save() const;

    const std::vector<MouseProfile>& profiles() const { return m_profiles; }
    std::vector<MouseProfile>& profiles() { return m_profiles; }

    MouseProfile* findById(const QString& id);
    const MouseProfile* findById(const QString& id) const;

    QString activeProfileId() const { return m_activeProfileId; }
    void setActiveProfileId(const QString& id);

    QString defaultProfileId() const { return m_defaultProfileId; }
    void setDefaultProfileId(const QString& id);

    bool autoSwitchEnabled() const { return m_autoSwitchEnabled; }
    void setAutoSwitchEnabled(bool enabled) { m_autoSwitchEnabled = enabled; }

    bool onboardMemoryMode() const { return m_onboardMemoryMode; }
    void setOnboardMemoryMode(bool onboard) { m_onboardMemoryMode = onboard; }

    MouseProfile& createProfile(const QString& name);
    bool deleteProfile(const QString& id);

    // Match an active window resourceClass against all profiles' appMatchers.
    // Returns matching profile id, or defaultProfileId() if none matched.
    QString matchProfileForWindow(const QString& resourceClass) const;

    QString configFilePath() const { return m_configPath; }

private:
    QString m_configPath;
    std::vector<MouseProfile> m_profiles;
    QString m_activeProfileId = QStringLiteral("default");
    QString m_defaultProfileId = QStringLiteral("default");
    bool m_autoSwitchEnabled = true;
    bool m_onboardMemoryMode = false; // false = Software Host Mode (G HUB default), true = Onboard Memory Mode
};

} // namespace g102::core

#include "core/ProfileManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUuid>

namespace g102::core {

namespace {

QJsonObject rgbToJson(const RgbConfig& rgb) {
    QJsonObject o;
    o["mode"] = static_cast<int>(rgb.mode);
    o["primaryColor"] = rgb.primaryColor.name();
    QJsonArray zones;
    for (const auto& z : rgb.zoneColors) zones.append(z.name());
    o["zoneColors"] = zones;
    o["brightness"] = rgb.brightness;
    o["speedMs"] = rgb.speedMs;
    o["waveDirection"] = static_cast<int>(rgb.waveDirection);
    QJsonArray palette;
    for (const auto& c : rgb.softwarePalette) palette.append(c.name());
    o["softwarePalette"] = palette;
    o["softwareFps"] = rgb.softwareFps;
    o["softwareSpeed"] = rgb.softwareSpeed;
    return o;
}

RgbConfig rgbFromJson(const QJsonObject& o) {
    RgbConfig rgb;
    rgb.mode = static_cast<RgbMode>(o.value("mode").toInt(static_cast<int>(RgbMode::TripleBlend)));
    if (o.contains("primaryColor")) rgb.primaryColor = QColor(o["primaryColor"].toString());
    const auto zones = o.value("zoneColors").toArray();
    for (int i = 0; i < 3 && i < zones.size(); ++i) {
        rgb.zoneColors[i] = QColor(zones[i].toString());
    }
    rgb.brightness = o.value("brightness").toInt(100);
    rgb.speedMs = o.value("speedMs").toInt(3000);
    rgb.waveDirection = static_cast<WaveDirection>(o.value("waveDirection").toInt(0));
    const auto pal = o.value("softwarePalette").toArray();
    if (!pal.isEmpty()) {
        rgb.softwarePalette.clear();
        for (const auto& v : pal) rgb.softwarePalette.emplace_back(v.toString());
    }
    rgb.softwareFps = o.value("softwareFps").toInt(20);
    rgb.softwareSpeed = o.value("softwareSpeed").toInt(50);
    return rgb;
}

QJsonObject dpiToJson(const DpiConfig& dpi) {
    QJsonObject o;
    QJsonArray lvls;
    for (int v : dpi.levels) lvls.append(v);
    o["levels"] = lvls;
    o["activeIndex"] = dpi.activeIndex;
    o["defaultIndex"] = dpi.defaultIndex;
    o["reportRateHz"] = dpi.reportRateHz;
    return o;
}

DpiConfig dpiFromJson(const QJsonObject& o) {
    DpiConfig dpi;
    const auto lvls = o.value("levels").toArray();
    if (!lvls.isEmpty()) {
        dpi.levels.clear();
        for (const auto& v : lvls) dpi.levels.push_back(v.toInt(800));
    }
    dpi.activeIndex = o.value("activeIndex").toInt(0);
    dpi.defaultIndex = o.value("defaultIndex").toInt(0);
    dpi.reportRateHz = o.value("reportRateHz").toInt(1000);
    return sanitizeDpiConfig(dpi);
}

QJsonObject buttonToJson(const ButtonBinding& b) {
    QJsonObject o;
    o["type"] = static_cast<int>(b.type);
    o["code"] = static_cast<int>(b.code);
    o["modifiers"] = static_cast<int>(b.modifiers);
    o["label"] = b.label;
    QJsonArray steps;
    for (const auto& s : b.macroSteps) {
        QJsonObject so;
        so["type"] = static_cast<int>(s.type);
        so["code"] = static_cast<int>(s.code);
        so["modifiers"] = static_cast<int>(s.modifiers);
        so["delayMs"] = s.delayMs;
        steps.append(so);
    }
    o["macroSteps"] = steps;
    o["macroTrigger"] = static_cast<int>(b.macroTrigger);
    return o;
}

ButtonBinding buttonFromJson(const QJsonObject& o, const ButtonBinding& fallback) {
    if (o.isEmpty()) return fallback;
    ButtonBinding b;
    b.type = static_cast<ButtonActionType>(o.value("type").toInt(static_cast<int>(fallback.type)));
    b.code = static_cast<uint16_t>(o.value("code").toInt(fallback.code));
    b.modifiers = static_cast<uint8_t>(o.value("modifiers").toInt(0));
    b.label = o.value("label").toString(fallback.label);
    b.macroTrigger = static_cast<MacroTriggerMode>(o.value("macroTrigger").toInt(0));
    const auto steps = o.value("macroSteps").toArray();
    for (const auto& sv : steps) {
        const auto so = sv.toObject();
        MacroStep s;
        s.type = static_cast<MacroStepType>(so.value("type").toInt(0));
        s.code = static_cast<uint16_t>(so.value("code").toInt(0));
        s.modifiers = static_cast<uint8_t>(so.value("modifiers").toInt(0));
        s.delayMs = so.value("delayMs").toInt(20);
        b.macroSteps.push_back(s);
    }
    return b;
}

QJsonObject profileToJson(const MouseProfile& p) {
    QJsonObject o;
    o["id"] = p.id;
    o["name"] = p.name;
    o["appMatchers"] = QJsonArray::fromStringList(p.appMatchers);
    o["dpi"] = dpiToJson(p.dpi);
    o["rgb"] = rgbToJson(p.rgb);
    QJsonArray btns;
    for (const auto& b : p.buttons) btns.append(buttonToJson(b));
    o["buttons"] = btns;
    return o;
}

MouseProfile profileFromJson(const QJsonObject& o) {
    MouseProfile p = MouseProfile::createDefault(
        o.value("id").toString(QStringLiteral("default")),
        o.value("name").toString(QStringLiteral("默认配置")));
    for (const auto& m : o.value("appMatchers").toArray()) {
        const QString s = m.toString().trimmed();
        if (!s.isEmpty()) p.appMatchers.append(s);
    }
    if (o.contains("dpi")) p.dpi = dpiFromJson(o["dpi"].toObject());
    if (o.contains("rgb")) p.rgb = rgbFromJson(o["rgb"].toObject());
    const auto btns = o.value("buttons").toArray();
    for (int i = 0; i < kButtonCount && i < btns.size(); ++i) {
        p.buttons[i] = buttonFromJson(btns[i].toObject(), p.buttons[i]);
    }
    return p;
}

} // namespace

ProfileManager::ProfileManager(const QString& configPath) {
    if (!configPath.isEmpty()) {
        m_configPath = configPath;
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
        m_configPath = base + QStringLiteral("/g102-hub/profiles.json");
    }
}

bool ProfileManager::load() {
    m_profiles.clear();
    QFile file(m_configPath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        m_profiles.push_back(MouseProfile::createDefault());
        m_activeProfileId = m_profiles.front().id;
        m_defaultProfileId = m_profiles.front().id;
        return save();
    }

    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        m_profiles.push_back(MouseProfile::createDefault());
        return false;
    }
    const QJsonObject root = doc.object();
    m_activeProfileId = root.value("activeProfileId").toString(QStringLiteral("default"));
    m_defaultProfileId = root.value("defaultProfileId").toString(QStringLiteral("default"));
    m_autoSwitchEnabled = root.value("autoSwitchEnabled").toBool(true);
    m_onboardMemoryMode = root.value("onboardMemoryMode").toBool(false);

    for (const auto& pv : root.value("profiles").toArray()) {
        m_profiles.push_back(profileFromJson(pv.toObject()));
    }
    if (m_profiles.empty()) {
        m_profiles.push_back(MouseProfile::createDefault());
    }
    if (!findById(m_activeProfileId)) {
        m_activeProfileId = m_profiles.front().id;
    }
    if (!findById(m_defaultProfileId)) {
        m_defaultProfileId = m_profiles.front().id;
    }
    return true;
}

bool ProfileManager::save() const {
    const QFileInfo fi(m_configPath);
    QDir().mkpath(fi.absolutePath());

    QJsonObject root;
    root["activeProfileId"] = m_activeProfileId;
    root["defaultProfileId"] = m_defaultProfileId;
    root["autoSwitchEnabled"] = m_autoSwitchEnabled;
    root["onboardMemoryMode"] = m_onboardMemoryMode;
    QJsonArray arr;
    for (const auto& p : m_profiles) arr.append(profileToJson(p));
    root["profiles"] = arr;

    QFile file(m_configPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

MouseProfile* ProfileManager::findById(const QString& id) {
    for (auto& p : m_profiles) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

const MouseProfile* ProfileManager::findById(const QString& id) const {
    for (const auto& p : m_profiles) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void ProfileManager::setActiveProfileId(const QString& id) {
    if (findById(id)) {
        m_activeProfileId = id;
    }
}

void ProfileManager::setDefaultProfileId(const QString& id) {
    if (findById(id)) {
        m_defaultProfileId = id;
    }
}

MouseProfile& ProfileManager::createProfile(const QString& name) {
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    MouseProfile p = MouseProfile::createDefault(id, name.isEmpty() ? QStringLiteral("新建配置") : name);
    m_profiles.push_back(std::move(p));
    return m_profiles.back();
}

bool ProfileManager::deleteProfile(const QString& id) {
    if (m_profiles.size() <= 1) return false;
    auto it = std::find_if(m_profiles.begin(), m_profiles.end(), [&](const MouseProfile& p) {
        return p.id == id;
    });
    if (it == m_profiles.end()) return false;
    m_profiles.erase(it);
    if (m_activeProfileId == id) m_activeProfileId = m_profiles.front().id;
    if (m_defaultProfileId == id) m_defaultProfileId = m_profiles.front().id;
    return true;
}

QString ProfileManager::matchProfileForWindow(const QString& resourceClass) const {
    const QString needle = resourceClass.trimmed().toLower();
    if (needle.isEmpty()) {
        return m_defaultProfileId;
    }
    for (const auto& p : m_profiles) {
        for (const QString& matcher : p.appMatchers) {
            const QString m = matcher.trimmed().toLower();
            if (!m.isEmpty() && (needle == m || needle.contains(m))) {
                return p.id;
            }
        }
    }
    return m_defaultProfileId;
}

} // namespace g102::core

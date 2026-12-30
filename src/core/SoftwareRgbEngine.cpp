#include "core/SoftwareRgbEngine.h"

#include <algorithm>
#include <cmath>

namespace g102::core {

SoftwareRgbEngine::SoftwareRgbEngine(QObject* parent) : QObject(parent) {
    connect(&m_timer, &QTimer::timeout, this, &SoftwareRgbEngine::onTick);
}

void SoftwareRgbEngine::configure(const RgbConfig& rgb) {
    m_config = rgb;
    const int fps = std::clamp(m_config.softwareFps, 5, 30);
    m_timer.setInterval(1000 / fps);
    if (m_config.mode == RgbMode::SoftwareFlow) {
        if (!m_timer.isActive()) {
            start();
        }
    } else {
        stop();
    }
}

void SoftwareRgbEngine::start() {
    const int fps = std::clamp(m_config.softwareFps, 5, 30);
    m_timer.setInterval(1000 / fps);
    m_timer.start();
    onTick();
}

void SoftwareRgbEngine::stop() {
    if (m_timer.isActive()) {
        m_timer.stop();
    }
}

QColor SoftwareRgbEngine::samplePalette(double t) const {
    if (m_config.softwarePalette.empty()) {
        return m_config.primaryColor;
    }
    if (m_config.softwarePalette.size() == 1) {
        return m_config.softwarePalette.front();
    }
    double wrapped = t - std::floor(t);
    const double scaled = wrapped * static_cast<double>(m_config.softwarePalette.size());
    const size_t i0 = static_cast<size_t>(std::floor(scaled)) % m_config.softwarePalette.size();
    const size_t i1 = (i0 + 1) % m_config.softwarePalette.size();
    const double frac = scaled - std::floor(scaled);

    const QColor& a = m_config.softwarePalette[i0];
    const QColor& b = m_config.softwarePalette[i1];
    return QColor(
        static_cast<int>(a.red() + (b.red() - a.red()) * frac),
        static_cast<int>(a.green() + (b.green() - a.green()) * frac),
        static_cast<int>(a.blue() + (b.blue() - a.blue()) * frac));
}

void SoftwareRgbEngine::onTick() {
    const double fps = static_cast<double>(std::clamp(m_config.softwareFps, 5, 30));
    const double speed = static_cast<double>(std::clamp(m_config.softwareSpeed, 1, 100)) / 100.0;
    const double delta = (0.08 + speed * 0.45) / fps;
    m_phase += delta;
    if (m_phase >= 1.0) m_phase -= 1.0;

    // 3 spatial zones along the G102 LIGHTSYNC strip (left -> center -> right)
    m_currentZones[0] = samplePalette(m_phase);
    m_currentZones[1] = samplePalette(m_phase + 0.18);
    m_currentZones[2] = samplePalette(m_phase + 0.36);

    emit frameReady(m_currentZones[0], m_currentZones[1], m_currentZones[2], m_config.brightness);
}

} // namespace g102::core

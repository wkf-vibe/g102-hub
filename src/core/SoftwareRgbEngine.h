#pragma once

#include "core/ProfileTypes.h"

#include <QColor>
#include <QObject>
#include <QTimer>
#include <array>

namespace g102::core {

class SoftwareRgbEngine : public QObject {
    Q_OBJECT

public:
    explicit SoftwareRgbEngine(QObject* parent = nullptr);

    void configure(const RgbConfig& rgb);
    void start();
    void stop();
    bool isRunning() const { return m_timer.isActive(); }

    std::array<QColor, 3> currentZones() const { return m_currentZones; }

signals:
    void frameReady(const QColor& left, const QColor& center, const QColor& right, int brightness);

private slots:
    void onTick();

private:
    QColor samplePalette(double t) const;

    QTimer m_timer;
    RgbConfig m_config;
    double m_phase = 0.0;
    std::array<QColor, 3> m_currentZones{};
};

} // namespace g102::core

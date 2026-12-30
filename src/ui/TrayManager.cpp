#include "ui/TrayManager.h"

#include <QAction>
#include <QApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>

namespace g102::ui {

TrayManager::TrayManager(core::AppController* controller, QWindow* mainWindow, QObject* parent)
    : QObject(parent), m_controller(controller), m_mainWindow(mainWindow) {
    m_tray.setIcon(createG102TrayIcon());
    m_tray.setToolTip(QStringLiteral("G102 Hub — Logitech G102 LIGHTSYNC"));
    m_tray.setContextMenu(&m_menu);

    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            toggleWindow();
        }
    });

    connect(m_controller, &core::AppController::profilesChanged, this, &TrayManager::rebuildMenu);
    connect(m_controller, &core::AppController::activeProfileChanged, this, &TrayManager::rebuildMenu);
    connect(m_controller, &core::AppController::deviceStateChanged, this, &TrayManager::rebuildMenu);
    connect(m_controller, &core::AppController::modeChanged, this, &TrayManager::rebuildMenu);

    rebuildMenu();
    m_tray.show();
}

QIcon TrayManager::createG102TrayIcon() const {
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Outer mouse silhouette
    p.setPen(QPen(QColor(0x00, 0xD2, 0xFF), 3.0));
    p.setBrush(QColor(0x1E, 0x22, 0x2B));
    p.drawRoundedRect(14, 6, 36, 52, 18, 22);

    // Scroll wheel
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xE2, 0xE8, 0xF0));
    p.drawRoundedRect(29, 14, 6, 12, 3, 3);

    // LIGHTSYNC RGB arc at bottom
    QLinearGradient grad(18, 42, 46, 42);
    grad.setColorAt(0.0, QColor(0x00, 0xD2, 0xFF));
    grad.setColorAt(0.5, QColor(0x7B, 0x2F, 0xF7));
    grad.setColorAt(1.0, QColor(0xFF, 0x2E, 0x93));
    p.setPen(QPen(QBrush(grad), 4.0, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawArc(20, 26, 24, 24, 210 * 16, 120 * 16);

    return QIcon(pm);
}

void TrayManager::rebuildMenu() {
    m_menu.clear();

    QAction* openAct = m_menu.addAction(QStringLiteral("打开 G102 Hub"));
    connect(openAct, &QAction::triggered, this, &TrayManager::showWindow);

    m_menu.addSeparator();

    // Work mode switch (G HUB style)
    QMenu* modeMenu = m_menu.addMenu(m_controller->onboardMemoryMode()
                                         ? QStringLiteral("模式：板载内存模式")
                                         : QStringLiteral("模式：软件实时模式"));
    QAction* liveAct = modeMenu->addAction(QStringLiteral("软件实时模式 (Host Mode)"));
    liveAct->setCheckable(true);
    liveAct->setChecked(!m_controller->onboardMemoryMode());
    connect(liveAct, &QAction::triggered, this, [this]() {
        m_controller->setOnboardMemoryMode(false);
    });
    QAction* onboardAct = modeMenu->addAction(QStringLiteral("板载内存模式 (Onboard Mode)"));
    onboardAct->setCheckable(true);
    onboardAct->setChecked(m_controller->onboardMemoryMode());
    connect(onboardAct, &QAction::triggered, this, [this]() {
        m_controller->setOnboardMemoryMode(true);
    });

    // Profiles submenu / quick switch
    QMenu* profilesMenu = m_menu.addMenu(QStringLiteral("切换预设 (%1)").arg(m_controller->activeProfileName()));
    const auto list = m_controller->profilesVariant();
    for (const auto& item : list) {
        const auto m = item.toMap();
        const QString id = m["id"].toString();
        const QString name = m["name"].toString();
        QAction* act = profilesMenu->addAction(name);
        act->setCheckable(true);
        act->setChecked(m["isActive"].toBool());
        connect(act, &QAction::triggered, this, [this, id]() {
            m_controller->selectProfile(id, true);
        });
    }

    // Quick DPI switch
    QMenu* dpiMenu = m_menu.addMenu(QStringLiteral("切换 DPI 档位"));
    const auto dpis = m_controller->dpiLevelsVariant();
    const int activeIdx = m_controller->activeDpiIndex();
    for (int i = 0; i < dpis.size(); ++i) {
        QAction* act = dpiMenu->addAction(QStringLiteral("档位 %1: %2 DPI").arg(i + 1).arg(dpis[i].toInt()));
        act->setCheckable(true);
        act->setChecked(i == activeIdx);
        connect(act, &QAction::triggered, this, [this, i]() {
            m_controller->setActiveDpiIndex(i);
        });
    }

    m_menu.addSeparator();

    QAction* quitAct = m_menu.addAction(QStringLiteral("退出 G102 Hub"));
    connect(quitAct, &QAction::triggered, qApp, &QApplication::quit);
}

void TrayManager::showWindow() {
    if (!m_mainWindow) return;
    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->requestActivate();
}

void TrayManager::toggleWindow() {
    if (!m_mainWindow) return;
    if (m_mainWindow->isVisible()) {
        m_mainWindow->hide();
    } else {
        showWindow();
    }
}

} // namespace g102::ui

#pragma once

#include "core/AppController.h"

#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>
#include <QWindow>

namespace g102::ui {

class TrayManager : public QObject {
    Q_OBJECT

public:
    TrayManager(core::AppController* controller, QWindow* mainWindow, QObject* parent = nullptr);

    void rebuildMenu();
    void showWindow();
    void toggleWindow();

private:
    QIcon createG102TrayIcon() const;

    core::AppController* m_controller = nullptr;
    QWindow* m_mainWindow = nullptr;
    QSystemTrayIcon m_tray;
    QMenu m_menu;
};

} // namespace g102::ui

#pragma once

#include <QObject>
#include <QString>

namespace g102::core {

// D-Bus service registered at org.g102hub.Daemon /ActiveWindow
// Receives zero-polling window activation events from the companion KWin 6 script.
class ActiveWindowService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.g102hub.ActiveWindow")

public:
    explicit ActiveWindowService(QObject* parent = nullptr);
    bool registerService();

public slots:
    Q_SCRIPTABLE void notifyActiveWindow(const QString& resourceClass, const QString& caption);

signals:
    void activeWindowChanged(const QString& resourceClass, const QString& caption);
};

} // namespace g102::core

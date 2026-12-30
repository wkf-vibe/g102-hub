#include "core/ActiveWindowService.h"

#include <QDBusConnection>

namespace g102::core {

ActiveWindowService::ActiveWindowService(QObject* parent) : QObject(parent) {}

bool ActiveWindowService::registerService() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return false;
    }
    bus.registerService(QStringLiteral("org.g102hub.Daemon"));
    return bus.registerObject(
        QStringLiteral("/ActiveWindow"),
        this,
        QDBusConnection::ExportScriptableSlots);
}

void ActiveWindowService::notifyActiveWindow(const QString& resourceClass, const QString& caption) {
    emit activeWindowChanged(resourceClass, caption);
}

} // namespace g102::core

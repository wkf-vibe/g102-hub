// KWin 6 script: zero-polling active window change notifier for G102 Hub
function notifyWindow(win) {
    if (!win) {
        return;
    }
    var cls = win.resourceClass ? String(win.resourceClass) : "";
    var caption = win.caption ? String(win.caption) : "";
    if (cls.length === 0) {
        return;
    }
    callDBus(
        "org.g102hub.Daemon",
        "/ActiveWindow",
        "org.g102hub.ActiveWindow",
        "notifyActiveWindow",
        cls,
        caption
    );
}

workspace.windowActivated.connect(notifyWindow);
if (workspace.activeWindow) {
    notifyWindow(workspace.activeWindow);
}

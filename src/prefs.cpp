#include "prefs.h"

#include <QQmlEngine>

Prefs *Prefs::instance() {
    static Prefs *p = new Prefs;
    return p;
}

Prefs *Prefs::create(QQmlEngine *, QJSEngine *) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Prefs::Prefs() {
    m_theme = qBound(0, m_settings.value("theme", 0).toInt(), 3);
    m_filter = qBound(0, m_settings.value("filter", 0).toInt(), 3);
    m_autoCinema = m_settings.value("autoCinema", true).toBool();
    m_pauseInactive = m_settings.value("pauseInactive", false).toBool();
    m_hideCursor = m_settings.value("hideCursor", true).toBool();
    m_checkUpdates = m_settings.value("checkUpdates", true).toBool();
    m_windowState = m_settings.value("windowState").toString();
    m_blur = m_settings.value("blur", true).toBool();
    m_ambient = m_settings.value("ambient", true).toBool();
    m_autoFit = m_settings.value("autoFit", true).toBool();
    m_lockRatio = m_settings.value("lockRatio", true).toBool();
    m_snap = m_settings.value("snap", true).toBool();
    m_volume = qBound(0, m_settings.value("volume", 80).toInt(), 100);
    m_muted = m_settings.value("muted", false).toBool();
    m_layout = m_settings.value("layout").toString();
    m_scale3d = qBound(1, m_settings.value("scale3d", 1).toInt(), 4);
    m_keymap = m_settings.value("keymap").toString();
    m_lastDir = m_settings.value("lastDir").toString();
}

#pragma once
#include <QObject>
#include <QSettings>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

// Préférences de l'appli, exposées à QML (Prefs.theme, Prefs.filter, ...).
class Prefs : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(int filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(bool blur READ blur WRITE setBlur NOTIFY blurChanged)
    Q_PROPERTY(bool ambient READ ambient WRITE setAmbient NOTIFY ambientChanged)
    Q_PROPERTY(bool autoFit READ autoFit WRITE setAutoFit NOTIFY autoFitChanged)
    Q_PROPERTY(bool lockRatio READ lockRatio WRITE setLockRatio NOTIFY lockRatioChanged)
    Q_PROPERTY(bool autoCinema READ autoCinema WRITE setAutoCinema NOTIFY autoCinemaChanged)
    Q_PROPERTY(bool pauseInactive READ pauseInactive WRITE setPauseInactive NOTIFY pauseInactiveChanged)
    Q_PROPERTY(bool hideCursor READ hideCursor WRITE setHideCursor NOTIFY hideCursorChanged)
    Q_PROPERTY(bool checkUpdates READ checkUpdates WRITE setCheckUpdates NOTIFY checkUpdatesChanged)
    Q_PROPERTY(QString windowState READ windowState WRITE setWindowState NOTIFY windowStateChanged)
    Q_PROPERTY(bool snap READ snap WRITE setSnap NOTIFY snapChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString layout READ layout WRITE setLayout NOTIFY layoutChanged)
    Q_PROPERTY(int scale3d READ scale3d WRITE setScale3d NOTIFY scale3dChanged)
    Q_PROPERTY(QString keymap READ keymap WRITE setKeymap NOTIFY keymapChanged)
    Q_PROPERTY(QString lastDir READ lastDir WRITE setLastDir NOTIFY lastDirChanged)

public:
    static Prefs *instance();
    static Prefs *create(QQmlEngine *, QJSEngine *);

    int theme() const { return m_theme; }
    int filter() const { return m_filter; }
    bool blur() const { return m_blur; }
    bool ambient() const { return m_ambient; }
    bool autoFit() const { return m_autoFit; }
    bool lockRatio() const { return m_lockRatio; }
    bool autoCinema() const { return m_autoCinema; }
    bool pauseInactive() const { return m_pauseInactive; }
    bool hideCursor() const { return m_hideCursor; }
    bool checkUpdates() const { return m_checkUpdates; }
    QString windowState() const { return m_windowState; }
    bool snap() const { return m_snap; }
    int volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    QString layout() const { return m_layout; }
    int scale3d() const { return m_scale3d; }
    QString keymap() const { return m_keymap; }
    QString lastDir() const { return m_lastDir; }

    void setTheme(int v) { set(m_theme, v, "theme", &Prefs::themeChanged); }
    void setFilter(int v) { set(m_filter, v, "filter", &Prefs::filterChanged); }
    void setBlur(bool v) { set(m_blur, v, "blur", &Prefs::blurChanged); }
    void setAmbient(bool v) { set(m_ambient, v, "ambient", &Prefs::ambientChanged); }
    void setAutoFit(bool v) { set(m_autoFit, v, "autoFit", &Prefs::autoFitChanged); }
    void setLockRatio(bool v) { set(m_lockRatio, v, "lockRatio", &Prefs::lockRatioChanged); }
    void setAutoCinema(bool v) { set(m_autoCinema, v, "autoCinema", &Prefs::autoCinemaChanged); }
    void setPauseInactive(bool v) { set(m_pauseInactive, v, "pauseInactive", &Prefs::pauseInactiveChanged); }
    void setHideCursor(bool v) { set(m_hideCursor, v, "hideCursor", &Prefs::hideCursorChanged); }
    void setCheckUpdates(bool v) { set(m_checkUpdates, v, "checkUpdates", &Prefs::checkUpdatesChanged); }
    void setWindowState(const QString &v) { set(m_windowState, v, "windowState", &Prefs::windowStateChanged); }
    void setSnap(bool v) { set(m_snap, v, "snap", &Prefs::snapChanged); }
    void setVolume(int v) { set(m_volume, qBound(0, v, 100), "volume", &Prefs::volumeChanged); }
    void setMuted(bool v) { set(m_muted, v, "muted", &Prefs::mutedChanged); }
    void setLayout(const QString &v) { set(m_layout, v, "layout", &Prefs::layoutChanged); }
    void setScale3d(int v) { set(m_scale3d, qBound(1, v, 4), "scale3d", &Prefs::scale3dChanged); }
    void setKeymap(const QString &v) { set(m_keymap, v, "keymap", &Prefs::keymapChanged); }
    void setLastDir(const QString &v) { set(m_lastDir, v, "lastDir", &Prefs::lastDirChanged); }

signals:
    void themeChanged();
    void filterChanged();
    void blurChanged();
    void ambientChanged();
    void autoFitChanged();
    void lockRatioChanged();
    void autoCinemaChanged();
    void pauseInactiveChanged();
    void hideCursorChanged();
    void checkUpdatesChanged();
    void windowStateChanged();
    void snapChanged();
    void volumeChanged();
    void mutedChanged();
    void layoutChanged();
    void scale3dChanged();
    void keymapChanged();
    void lastDirChanged();

private:
    Prefs();
    template <typename T> void set(T &field, const T &v, const char *key, void (Prefs::*sig)()) {
        if (field == v) return;
        field = v;
        m_settings.setValue(QString::fromLatin1(key), v);
        emit(this->*sig)();
    }

    QSettings m_settings;
    int m_theme, m_filter, m_volume, m_scale3d;
    bool m_pauseInactive, m_hideCursor, m_checkUpdates;
    QString m_windowState;
    bool m_autoCinema, m_blur, m_ambient, m_autoFit, m_lockRatio, m_snap, m_muted;
    QString m_layout, m_lastDir, m_keymap;
};

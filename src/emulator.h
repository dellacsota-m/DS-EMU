#pragma once
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <deque>
#include <functional>
#include <thread>

#include "gl_backend.h"
#include "libretro_host.h"

class AudioOut;
class QAudioSink;
class QQmlEngine;
class QJSEngine;

// Chef d'orchestre : thread d'émulation, audio, entrées, sauvegardes.
// Exposé à QML sous le nom « Emulator ».
class Emulator : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString romName READ romName NOTIFY romChanged)
    Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY diagnosticsChanged)
    Q_PROPERTY(QString coreStatus READ coreStatus NOTIFY romChanged)
    Q_PROPERTY(bool cinematic READ cinematic NOTIFY cinematicChanged)
    Q_PROPERTY(QStringList keyLabels READ keyLabels NOTIFY keymapChanged)
    Q_PROPERTY(bool gamepadConnected READ gamepadConnected NOTIFY gamepadChanged)
    Q_PROPERTY(QString systemDir READ systemDir CONSTANT)
    Q_PROPERTY(QString saveDir READ saveDir CONSTANT)

public:
    static Emulator *instance();
    static Emulator *create(QQmlEngine *, QJSEngine *);
    ~Emulator() override;

    bool running() const { return m_running; }
    bool paused() const { return m_paused; }
    double speed() const { return m_speed; }
    int volume() const;
    bool muted() const;
    QString romName() const { return m_romName; }
    QString diagnostics() const { return m_diag; }
    QString coreStatus() const { return m_coreStatus; }
    bool cinematic() const { return m_cinematic; }
    QStringList keyLabels() const;
    bool gamepadConnected() const { return m_gamepad; }
    QString systemDir() const { return m_systemDir; }
    QString saveDir() const { return m_saveDir; }

    void setPaused(bool p);
    void setSpeed(double s);
    void setVolume(int v);
    void setMuted(bool m);

    Q_INVOKABLE void loadRom(const QString &pathOrUrl);
    Q_INVOKABLE void reloadRom();  // relance le jeu courant (ex. après un changement de résolution 3D)
    Q_INVOKABLE void quickSave();
    Q_INVOKABLE void quickLoad();
    Q_INVOKABLE void reset();
    Q_INVOKABLE bool keyEvent(int scanCode, int qtKey, bool down);  // true si la touche est utilisée
    Q_INVOKABLE void bindKey(int uiIndex, int scanCode, int qtKey);  // reconfigure une touche (0..11, ordre de l'écran des réglages)
    Q_INVOKABLE void resetKeys();
    Q_INVOKABLE void touch(double nx, double ny, bool down);        // coordonnées 0..1 dans l'écran du bas
    Q_INVOKABLE void releaseTouch();

    // Utilisé par ScreenItem (thread de rendu)
    quint64 frameSerial() const { return m_serial.load(); }
    QImage screenImage(int index);
    QSize screenSize();

signals:
    void runningChanged();
    void pausedChanged();
    void speedChanged();
    void volumeChanged();
    void mutedChanged();
    void romChanged();
    void diagnosticsChanged();
    void frameReady();
    void keymapChanged();
    void gamepadChanged();
    void cinematicChanged();
    void toast(const QString &message);

private:
    Emulator();
    void post(std::function<void()> fn);
    void toastLater(const QString &msg);
    QString findCore() const;
    void updateAudioVolume();
    void loadKeymap();
    void analyzeFrame(const QImage &img);
    void setCinematic(bool on);
    void saveKeymap();

    // --- code exécuté dans le thread d'émulation uniquement
    void threadMain();
    void runCommands();
    void doLoad(const QString &core, const QString &rom, int scale);
    void doUnload();
    void flushSram();
    void doQuickSave();
    void doQuickLoad();
    QString statePath() const;

    GlBackend m_gl;
    LibretroHost m_host;
    QString m_lastRom;  // thread GUI
    std::thread m_thread;
    std::atomic<bool> m_quit{false};
    QMutex m_cmdMutex;
    std::deque<std::function<void()>> m_cmds;

    // état partagé
    bool m_running = false;
    std::atomic<bool> m_paused{false};
    std::atomic<double> m_speed{1.0};
    QString m_romName, m_diag, m_coreStatus;
    QString m_systemDir, m_saveDir;

    // images
    QMutex m_frameMutex;
    QImage m_frame;
    std::atomic<quint64> m_serial{0};
    bool m_frameDirty = false;  // thread d'émulation

    // détection de cinématiques (thread d'émulation, sauf m_cinematic = côté GUI)
    bool m_cinematic = false;
    bool m_cinWorker = false, m_cinCand = false;
    double m_cinSince = 0;

    // entrées
    struct Binding { int scan = 0; int qt = 0; QString name; };
    Binding m_bind[12];
    std::atomic<uint32_t> m_pad{0};      // clavier
    std::atomic<uint32_t> m_padGamepad{0};  // manette
    std::atomic<bool> m_gamepad{false};
    std::atomic<int> m_touchX{0}, m_touchY{0};
    std::atomic<bool> m_touchDown{false};

    // sauvegardes (thread d'émulation)
    QString m_sramPath, m_romBase;
    QByteArray m_sramShadow;

    // audio
    AudioOut *m_audio = nullptr;
    QAudioSink *m_sink = nullptr;
};

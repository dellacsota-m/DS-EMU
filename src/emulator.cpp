#include "emulator.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMediaDevices>
#include <QQmlEngine>
#include <QUrl>
#include <chrono>

#include "audio_out.h"
#include "prefs.h"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <timeapi.h>
#endif

Emulator *Emulator::instance() {
    static Emulator *e = new Emulator;
    return e;
}
Emulator *Emulator::create(QQmlEngine *, QJSEngine *) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Emulator::Emulator() {
    const QString base = QCoreApplication::applicationDirPath();
    m_systemDir = QDir(base).filePath("system");
    m_saveDir = QDir(base).filePath("saves");
    QDir().mkpath(m_systemDir);
    QDir().mkpath(m_saveDir);
    m_host.systemDir = m_systemDir;
    m_host.saveDir = m_saveDir;
    m_host.onLog = [](const QString &s) { qInfo().noquote() << "[core]" << s; };

    const QString core = findCore();
    m_coreStatus = core.isEmpty()
        ? QStringLiteral("Aucun core trouvé : place melondsds_libretro.dll dans le dossier « cores » à côté de GlassDS.exe.")
        : QStringLiteral("Core : ") + QFileInfo(core).fileName();

    // --- audio : 48 kHz stéréo 16 bits
    m_audio = new AudioOut(this);
    const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (!dev.isNull()) {
        QAudioFormat fmt;
        fmt.setSampleRate(AudioOut::kRate);
        fmt.setChannelCount(2);
        fmt.setSampleFormat(QAudioFormat::Int16);
        if (dev.isFormatSupported(fmt)) {
            m_sink = new QAudioSink(dev, fmt, this);
            m_sink->setBufferSize(AudioOut::kRate * 4 / 12);  // ~80 ms
            m_sink->start(m_audio);
            updateAudioVolume();
        } else {
            qWarning() << "Format audio 48 kHz stéréo non supporté : pas de son.";
        }
    }

    // --- callbacks du core (appelés dans le thread d'émulation)
    m_host.onVideo = [this](const QImage &img) {
        {
            QMutexLocker l(&m_frameMutex);
            m_frame = img;
        }
        m_serial.fetch_add(1);
        m_frameDirty = true;
    };
    m_host.onAudio = [this](const int16_t *d, size_t n) {
        m_audio->push(d, n, m_host.sampleRate(), m_speed.load());
    };
    m_host.onInput = [this](unsigned port, unsigned dev, unsigned idx, unsigned id) -> int16_t {
        if (port != 0) return 0;
        if (dev == RETRO_DEVICE_JOYPAD) {
            const uint32_t pad = m_pad.load();
            if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return int16_t(pad & 0xFFFF);
            return id < 16 ? int16_t((pad >> id) & 1) : int16_t(0);
        }
        if (dev == RETRO_DEVICE_POINTER && idx == 0) {
            switch (id) {
            case RETRO_DEVICE_ID_POINTER_X: return int16_t(m_touchX.load());
            case RETRO_DEVICE_ID_POINTER_Y: return int16_t(m_touchY.load());
            case RETRO_DEVICE_ID_POINTER_PRESSED: return m_touchDown.load() ? 1 : 0;
            }
        }
        return 0;
    };

    m_thread = std::thread([this] { threadMain(); });
}

Emulator::~Emulator() {
    m_quit = true;
    if (m_thread.joinable()) m_thread.join();
    if (m_sink) m_sink->stop();
}

int Emulator::volume() const { return Prefs::instance()->volume(); }
bool Emulator::muted() const { return Prefs::instance()->muted(); }

void Emulator::updateAudioVolume() {
    if (!m_sink) return;
    const qreal v = muted() ? 0.0 : volume() / 100.0;
    m_sink->setVolume(v * v);  // courbe plus naturelle pour l'oreille
}
void Emulator::setVolume(int v) {
    Prefs::instance()->setVolume(v);
    updateAudioVolume();
    emit volumeChanged();
}
void Emulator::setMuted(bool m) {
    Prefs::instance()->setMuted(m);
    updateAudioVolume();
    emit mutedChanged();
}
void Emulator::setPaused(bool p) {
    if (m_paused.exchange(p) == p) return;
    emit pausedChanged();
}
void Emulator::setSpeed(double s) {
    if (qFuzzyCompare(m_speed.load(), s)) return;
    m_speed = s;
    emit speedChanged();
}

// ------------------------------------------------------------ commandes

void Emulator::post(std::function<void()> fn) {
    QMutexLocker l(&m_cmdMutex);
    m_cmds.push_back(std::move(fn));
}
void Emulator::toastLater(const QString &msg) {
    QMetaObject::invokeMethod(this, [this, msg] { emit toast(msg); }, Qt::QueuedConnection);
}

QString Emulator::findCore() const {
    const QByteArray env = qgetenv("GLASSDS_CORE");
    if (!env.isEmpty() && QFileInfo::exists(QString::fromLocal8Bit(env))) return QString::fromLocal8Bit(env);
    const QDir dir(QDir(QCoreApplication::applicationDirPath()).filePath("cores"));
    const QFileInfoList files =
        dir.entryInfoList({"*_libretro.dll", "*_libretro.so"}, QDir::Files, QDir::Name);
    for (const char *prefer : {"melondsds", "melonds", "desmume"})
        for (const QFileInfo &f : files)
            if (f.fileName().contains(QLatin1String(prefer), Qt::CaseInsensitive)) return f.absoluteFilePath();
    return files.isEmpty() ? QString() : files.first().absoluteFilePath();
}

void Emulator::loadRom(const QString &pathOrUrl) {
    QString path = pathOrUrl;
    if (path.startsWith(QLatin1String("file:"))) path = QUrl(path).toLocalFile();
    const QString core = findCore();
    if (core.isEmpty()) {
        emit toast(m_coreStatus);
        return;
    }
    post([this, core, path] { doLoad(core, path); });
}
void Emulator::quickSave() { post([this] { doQuickSave(); }); }
void Emulator::quickLoad() { post([this] { doQuickLoad(); }); }
void Emulator::reset() {
    post([this] {
        m_host.reset();
        toastLater(QStringLiteral("Jeu redémarré"));
    });
}

bool Emulator::keyEvent(int scanCode, int qtKey, bool down) {
    int id = -1;
    // Lettres repérées par leur POSITION physique (même disposition en AZERTY / QWERTY)
    switch (scanCode) {
    case 0x2C: id = RETRO_DEVICE_ID_JOYPAD_B; break;   // touche W (AZERTY) / Z (QWERTY)
    case 0x2D: id = RETRO_DEVICE_ID_JOYPAD_A; break;   // X
    case 0x1F: id = RETRO_DEVICE_ID_JOYPAD_X; break;   // S
    case 0x1E: id = RETRO_DEVICE_ID_JOYPAD_Y; break;   // Q (AZERTY) / A (QWERTY)
    case 0x10: id = RETRO_DEVICE_ID_JOYPAD_L; break;   // A (AZERTY) / Q (QWERTY)
    case 0x11: id = RETRO_DEVICE_ID_JOYPAD_R; break;   // Z (AZERTY) / W (QWERTY)
    default: break;
    }
    if (id < 0) {
        switch (qtKey) {
        case Qt::Key_Up: id = RETRO_DEVICE_ID_JOYPAD_UP; break;
        case Qt::Key_Down: id = RETRO_DEVICE_ID_JOYPAD_DOWN; break;
        case Qt::Key_Left: id = RETRO_DEVICE_ID_JOYPAD_LEFT; break;
        case Qt::Key_Right: id = RETRO_DEVICE_ID_JOYPAD_RIGHT; break;
        case Qt::Key_Return:
        case Qt::Key_Enter: id = RETRO_DEVICE_ID_JOYPAD_START; break;
        case Qt::Key_Backspace:
        case Qt::Key_Shift: id = RETRO_DEVICE_ID_JOYPAD_SELECT; break;
        default: return false;
        }
    }
    const uint32_t bit = 1u << id;
    if (down) m_pad.fetch_or(bit); else m_pad.fetch_and(~bit);
    return true;
}

void Emulator::touch(double nx, double ny, bool down) {
    // L'image du core empile les 2 écrans : le bas occupe la moitié inférieure
    const double fx = qBound(0.0, nx, 1.0);
    const double fy = 0.5 + 0.5 * qBound(0.0, ny, 1.0);
    m_touchX = int((fx * 2.0 - 1.0) * 32767.0);
    m_touchY = int((fy * 2.0 - 1.0) * 32767.0);
    m_touchDown = down;
}
void Emulator::releaseTouch() { m_touchDown = false; }

QImage Emulator::screenImage(int index) {
    QMutexLocker l(&m_frameMutex);
    if (m_frame.isNull()) return {};
    const int w = m_frame.width(), h = m_frame.height();
    if (h < w * 6 / 5) return m_frame;  // une seule image (pas deux écrans empilés)
    const int half = h / 2;
    return m_frame.copy(0, index == 0 ? 0 : half, w, half);
}

// ------------------------------------------------------------ thread d'émulation

QString Emulator::statePath() const { return QDir(m_saveDir).filePath(m_romBase + ".state"); }

void Emulator::runCommands() {
    std::deque<std::function<void()>> cmds;
    {
        QMutexLocker l(&m_cmdMutex);
        cmds.swap(m_cmds);
    }
    for (auto &c : cmds) c();
}

void Emulator::doLoad(const QString &core, const QString &rom) {
    doUnload();
    QString err;
    if (!m_host.loadCore(core, &err) || !m_host.loadGame(rom, &err)) {
        m_host.unload();
        toastLater(err);
        return;
    }
    m_romBase = QFileInfo(rom).completeBaseName();
    m_sramPath = QDir(m_saveDir).filePath(m_romBase + ".sav");
    QFile f(m_sramPath);
    if (f.open(QIODevice::ReadOnly)) m_host.writeSram(f.readAll());
    m_sramShadow = m_host.readSram();
    m_audio->clear();
    {
        QMutexLocker l(&m_frameMutex);
        m_frame = QImage();
    }
    const QString name = m_romBase;
    const QString coreName = m_host.coreName();
    QMetaObject::invokeMethod(
        this,
        [this, name, coreName] {
            m_romName = name;
            m_running = true;
            m_coreStatus = QStringLiteral("Core : ") + coreName;
            emit romChanged();
            emit runningChanged();
        },
        Qt::QueuedConnection);
    toastLater(QStringLiteral("ROM chargée : ") + name);
}

void Emulator::flushSram() {
    if (!m_host.isLoaded() || m_sramPath.isEmpty()) return;
    const QByteArray cur = m_host.readSram();
    if (cur.isEmpty() || cur == m_sramShadow) return;
    QFile f(m_sramPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(cur);
        m_sramShadow = cur;
    }
}

void Emulator::doUnload() {
    if (!m_host.isLoaded()) return;
    flushSram();
    m_host.unload();
    m_sramPath.clear();
    QMetaObject::invokeMethod(
        this,
        [this] {
            m_running = false;
            emit runningChanged();
        },
        Qt::QueuedConnection);
}

void Emulator::doQuickSave() {
    if (!m_host.isLoaded()) return;
    const QByteArray st = m_host.saveState();
    QFile f(statePath());
    if (st.isEmpty() || !f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(st) != st.size()) {
        toastLater(QStringLiteral("Sauvegarde rapide impossible"));
        return;
    }
    flushSram();
    toastLater(QStringLiteral("Sauvegarde rapide effectuée"));
}

void Emulator::doQuickLoad() {
    if (!m_host.isLoaded()) return;
    QFile f(statePath());
    if (!f.open(QIODevice::ReadOnly)) {
        toastLater(QStringLiteral("Aucune sauvegarde rapide pour ce jeu"));
        return;
    }
    if (m_host.loadState(f.readAll())) {
        m_audio->clear();
        toastLater(QStringLiteral("Sauvegarde chargée"));
    } else {
        toastLater(QStringLiteral("Impossible de charger la sauvegarde"));
    }
}

void Emulator::threadMain() {
#ifdef _WIN32
    timeBeginPeriod(1);
#endif
    QElapsedTimer clock;
    clock.start();
    auto ms = [&clock] { return double(clock.nsecsElapsed()) / 1e6; };
    double next = 0, lastPresent = 0, lastSram = 0, lastDiag = 0;
    int framesSinceDiag = 0;
    bool wasActive = false;

    while (!m_quit.load()) {
        runCommands();
        if (!m_host.isLoaded() || m_paused.load()) {
            wasActive = false;
            if (m_frameDirty) {
                m_frameDirty = false;
                emit frameReady();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            continue;
        }
        double now = ms();
        if (!wasActive) {
            next = now;
            lastDiag = now;
            framesSinceDiag = 0;
            wasActive = true;
        }
        const double speed = m_speed.load();
        m_host.fastForwarding = speed > 1.0;
        m_host.runFrame();
        ++framesSinceDiag;

        now = ms();
        if (m_frameDirty && now - lastPresent >= 14.0) {
            m_frameDirty = false;
            lastPresent = now;
            emit frameReady();
        }
        if (now - lastSram > 3000.0) {
            lastSram = now;
            flushSram();
        }
        if (now - lastDiag >= 1000.0) {
            const double fps = framesSinceDiag * 1000.0 / (now - lastDiag);
            const QSize sz = m_host.lastFrameSize();
            const QString d = QStringLiteral("%1 • image %2×%3 • %4 images/s (cible %5) • son %6 Hz • vitesse x%7")
                                  .arg(m_host.coreName())
                                  .arg(sz.width())
                                  .arg(sz.height())
                                  .arg(fps, 0, 'f', 1)
                                  .arg(m_host.fps() * speed, 0, 'f', 1)
                                  .arg(int(m_host.sampleRate()))
                                  .arg(speed);
            lastDiag = now;
            framesSinceDiag = 0;
            QMetaObject::invokeMethod(
                this, [this, d] { m_diag = d; emit diagnosticsChanged(); }, Qt::QueuedConnection);
        }

        // cadence : 1 image toutes les 1/fps secondes (divisé par la vitesse)
        next += 1000.0 / m_host.fps() / speed;
        const double remain = next - ms();
        if (remain > 2.5) std::this_thread::sleep_for(std::chrono::microseconds(int64_t((remain - 1.5) * 1000.0)));
        while (ms() < next && !m_quit.load()) std::this_thread::yield();
        if (ms() - next > 100.0) next = ms();  // trop en retard (machine lente ou x4) : on ne rattrape pas
    }
    doUnload();
#ifdef _WIN32
    timeEndPeriod(1);
#endif
}

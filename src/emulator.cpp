#include "emulator.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMediaDevices>
#include <QQmlEngine>
#include <QUrl>
#include <chrono>

#include <QKeySequence>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "audio_out.h"
#include "gamepad.h"
#include "prefs.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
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

// Dossier des données (system, saves, cores) : à côté de l'appli si c'est modifiable
// (version portable ou installation par utilisateur), sinon dans %APPDATA% (ex. « Program Files »).
static QString dataRoot() {
    const QString exe = QCoreApplication::applicationDirPath();
    QDir d(exe);
    if (d.mkpath(QStringLiteral("saves"))) {
        QFile probe(d.filePath(QStringLiteral("saves/.ecriture")));
        if (probe.open(QIODevice::WriteOnly)) {
            probe.close();
            probe.remove();
            return exe;
        }
    }
    const QString app = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(app);
    return app;
}

Emulator::Emulator() {
    const QString base = dataRoot();
    m_systemDir = QDir(base).filePath("system");
    m_saveDir = QDir(base).filePath("saves");
    QDir().mkpath(m_systemDir);
    QDir().mkpath(m_saveDir);
    m_host.systemDir = m_systemDir;
    m_host.saveDir = m_saveDir;
    m_host.gl = &m_gl;
    m_host.onLog = [](const QString &s) { qInfo().noquote() << "[core]" << s; };

    loadKeymap();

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
        analyzeFrame(img);
    };
    m_host.onAudio = [this](const int16_t *d, size_t n) {
        m_audio->push(d, n, m_host.sampleRate(), m_speed.load());
    };
    m_host.onInput = [this](unsigned port, unsigned dev, unsigned idx, unsigned id) -> int16_t {
        if (port != 0) return 0;
        if (dev == RETRO_DEVICE_JOYPAD) {
            const uint32_t pad = m_pad.load() | m_padGamepad.load();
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
    QFileInfoList files;
    for (const QString &root : {QCoreApplication::applicationDirPath(), QDir(m_systemDir).filePath(QStringLiteral(".."))})
        files += QDir(QDir(root).filePath("cores")).entryInfoList({"*_libretro.dll", "*_libretro.so"}, QDir::Files, QDir::Name);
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
    m_lastRom = path;
    const int scale = Prefs::instance()->scale3d();
    if (scale > 1) m_gl.prepareSurface();  // doit se faire dans le thread GUI
    post([this, core, path, scale] { doLoad(core, path, scale); });
}
void Emulator::reloadRom() {
    if (!m_lastRom.isEmpty()) loadRom(m_lastRom);
}
void Emulator::quickSave() { post([this] { doQuickSave(); }); }
void Emulator::quickLoad() { post([this] { doQuickLoad(); }); }
void Emulator::reset() {
    post([this] {
        m_host.reset();
        toastLater(QStringLiteral("Jeu redémarré"));
    });
}

// Ordre des 12 lignes de l'écran des réglages -> identifiants libretro
static const int kUiButtons[12] = {
    RETRO_DEVICE_ID_JOYPAD_UP,   RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
    RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_A,    RETRO_DEVICE_ID_JOYPAD_B,
    RETRO_DEVICE_ID_JOYPAD_X,    RETRO_DEVICE_ID_JOYPAD_Y,    RETRO_DEVICE_ID_JOYPAD_L,
    RETRO_DEVICE_ID_JOYPAD_R,    RETRO_DEVICE_ID_JOYPAD_START, RETRO_DEVICE_ID_JOYPAD_SELECT};

static QString keyDisplayName(int qtKey) {
    return QKeySequence(qtKey).toString(QKeySequence::NativeText);
}

void Emulator::resetKeys() {
    // Lettres repérées par leur POSITION physique (mêmes positions en AZERTY et QWERTY)
    for (auto &b : m_bind) b = Binding();
    m_bind[0].qt = Qt::Key_Up;    m_bind[0].name = QStringLiteral("↑");
    m_bind[1].qt = Qt::Key_Down;  m_bind[1].name = QStringLiteral("↓");
    m_bind[2].qt = Qt::Key_Left;  m_bind[2].name = QStringLiteral("←");
    m_bind[3].qt = Qt::Key_Right; m_bind[3].name = QStringLiteral("→");
    m_bind[4].scan = 0x2D; m_bind[4].name = QStringLiteral("X");   // A
    m_bind[5].scan = 0x2C; m_bind[5].name = QStringLiteral("W");   // B
    m_bind[6].scan = 0x1F; m_bind[6].name = QStringLiteral("S");   // X
    m_bind[7].scan = 0x1E; m_bind[7].name = QStringLiteral("Q");   // Y
    m_bind[8].scan = 0x10; m_bind[8].name = QStringLiteral("A");   // L
    m_bind[9].scan = 0x11; m_bind[9].name = QStringLiteral("Z");   // R
    m_bind[10].qt = Qt::Key_Return;    m_bind[10].name = QStringLiteral("Entrée");
    m_bind[11].qt = Qt::Key_Backspace; m_bind[11].name = QStringLiteral("Retour arrière");
    m_pad = 0;
    saveKeymap();
    emit keymapChanged();
}

void Emulator::loadKeymap() {
    for (auto &b : m_bind) b = Binding();
    const QJsonArray arr = QJsonDocument::fromJson(Prefs::instance()->keymap().toUtf8()).array();
    if (arr.size() == 12) {
        for (int i = 0; i < 12; ++i) {
            const QJsonObject o = arr[i].toObject();
            m_bind[i].scan = o.value("scan").toInt();
            m_bind[i].qt = o.value("qt").toInt();
            m_bind[i].name = o.value("name").toString();
        }
        return;
    }
    resetKeys();
}

void Emulator::saveKeymap() {
    QJsonArray arr;
    for (const Binding &b : m_bind)
        arr.append(QJsonObject{{"scan", b.scan}, {"qt", b.qt}, {"name", b.name}});
    Prefs::instance()->setKeymap(QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

QStringList Emulator::keyLabels() const {
    QStringList l;
    for (const Binding &b : m_bind) l << (b.name.isEmpty() ? QStringLiteral("—") : b.name);
    return l;
}

void Emulator::bindKey(int ui, int scanCode, int qtKey) {
    if (ui < 0 || ui >= 12) return;
    if (qtKey == Qt::Key_Enter) qtKey = Qt::Key_Return;
    const int scan = scanCode > 0 ? scanCode : 0;
    // une touche ne peut servir qu'à un seul bouton : on libère l'ancien
    for (int i = 0; i < 12; ++i) {
        const Binding &b = m_bind[i];
        const bool same = scan ? (b.scan == scan) : (b.scan == 0 && b.qt == qtKey);
        if (i != ui && same) m_bind[i] = Binding();
    }
    m_bind[ui].scan = scan;
    m_bind[ui].qt = scan ? qtKey : qtKey;
    m_bind[ui].name = keyDisplayName(qtKey);
    m_pad = 0;
    saveKeymap();
    emit keymapChanged();
}

bool Emulator::keyEvent(int scanCode, int qtKey, bool down) {
    if (qtKey == Qt::Key_Enter) qtKey = Qt::Key_Return;
    for (int i = 0; i < 12; ++i) {
        const Binding &b = m_bind[i];
        if (!b.scan && !b.qt) continue;
        const bool hit = b.scan ? (scanCode == b.scan) : (qtKey == b.qt);
        if (!hit) continue;
        const uint32_t bit = 1u << kUiButtons[i];
        if (down) m_pad.fetch_or(bit); else m_pad.fetch_and(~bit);
        return true;
    }
    return false;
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

QSize Emulator::screenSize() {
    QMutexLocker l(&m_frameMutex);
    if (m_frame.isNull()) return {};
    const int w = m_frame.width(), h = m_frame.height();
    return h < w * 6 / 5 ? QSize(w, h) : QSize(w, h / 2);
}

// Cinématique = écran du bas (quasi) noir pendant que l'écran du haut montre quelque chose.
// On ne regarde qu'une grille de 32x24 points par écran : coût négligeable.
void Emulator::analyzeFrame(const QImage &img) {
    const int w = img.width(), h = img.height();
    if (h < w * 6 / 5 || w < 64) return;
    constexpr int GX = 32, GY = 24;
    const int half = h / 2;
    double topSum = 0, botSum = 0;
    for (int gy = 0; gy < GY; ++gy)
        for (int gx = 0; gx < GX; ++gx) {
            const int x = (gx * 2 + 1) * w / (2 * GX), y = (gy * 2 + 1) * half / (2 * GY);
            const QRgb t = img.pixel(x, y), b = img.pixel(x, half + y);
            topSum += (qRed(t) * 3 + qGreen(t) * 6 + qBlue(t)) / 10.0;
            botSum += (qRed(b) * 3 + qGreen(b) * 6 + qBlue(b)) / 10.0;
        }
    const double topMean = topSum / (GX * GY), botMean = botSum / (GX * GY);
    const bool botBlack = botMean < 12.0, topBlack = topMean < 15.0;
    bool cond = botBlack && !topBlack;
    if (botBlack && topBlack) cond = m_cinWorker;  // fondu / chargement : on garde l'état précédent

    static const auto t0 = std::chrono::steady_clock::now();
    const double now = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (cond != m_cinCand) {
        m_cinCand = cond;
        m_cinSince = now;
    } else if (cond != m_cinWorker && now - m_cinSince >= (cond ? 1200.0 : 800.0)) {
        setCinematic(cond);
    }
}

void Emulator::setCinematic(bool on) {
    m_cinWorker = on;
    m_cinCand = on;
    QMetaObject::invokeMethod(
        this,
        [this, on] {
            if (m_cinematic == on) return;
            m_cinematic = on;
            emit cinematicChanged();
        },
        Qt::QueuedConnection);
}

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

void Emulator::doLoad(const QString &core, const QString &rom, int scale) {
    doUnload();
    QString err;
    bool ok = false;
    for (int attempt = 0; attempt < 2 && !ok; ++attempt) {
        m_host.renderScale = attempt == 0 ? scale : 1;
        ok = m_host.loadCore(core, &err) && m_host.loadGame(rom, &err);
        if (!ok) {
            m_host.unload();
            if (scale <= 1) break;
            if (attempt == 0) toastLater(QStringLiteral("OpenGL indisponible : retour au rendu logiciel (") + err + QLatin1Char(')'));
        }
    }
    if (!ok) {
        toastLater(err);
        return;
    }
    if (scale > 1 && !m_host.usingOpenGL() && m_host.renderScale == scale)
        toastLater(QStringLiteral("Ce core n'a pas activé le rendu OpenGL : résolution 3D native."));
    m_romBase = QFileInfo(rom).completeBaseName();
    m_sramPath = QDir(m_saveDir).filePath(m_romBase + ".sav");
    QFile f(m_sramPath);
    if (f.open(QIODevice::ReadOnly)) m_host.writeSram(f.readAll());
    m_sramShadow = m_host.readSram();
    m_audio->clear();
    setCinematic(false);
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
        {
            bool pad = false;
            m_padGamepad = pollGamepad(&pad);
            if (pad != m_gamepad) {
                QMetaObject::invokeMethod(
                    this,
                    [this, pad] {
                        emit gamepadChanged();
                        emit toast(pad ? QStringLiteral("Manette connectée") : QStringLiteral("Manette déconnectée"));
                    },
                    Qt::QueuedConnection);
                m_gamepad = pad;
            }
        }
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
            QString d = QStringLiteral("%1 • image %2×%3 • %4 images/s (cible %5) • son %6 Hz • vitesse x%7")
                                  .arg(m_host.coreName())
                                  .arg(sz.width())
                                  .arg(sz.height())
                                  .arg(fps, 0, 'f', 1)
                                  .arg(m_host.fps() * speed, 0, 'f', 1)
                                  .arg(int(m_host.sampleRate()))
                                  .arg(speed);
            d += m_cinWorker ? QStringLiteral(" • cinématique détectée") : QString();
            d += m_host.usingOpenGL() ? QStringLiteral(" • 3D OpenGL x%1").arg(m_host.renderScale)
                                      : QStringLiteral(" • 3D logicielle");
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

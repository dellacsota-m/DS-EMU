#include "libretro_host.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <cstring>

static LibretroHost *s_self = nullptr;

template <typename T>
bool LibretroHost::resolve(T &fn, const char *name, bool required) {
    fn = reinterpret_cast<T>(m_lib.resolve(name));
    return fn != nullptr || !required;
}

LibretroHost::LibretroHost() { s_self = this; }
LibretroHost::~LibretroHost() {
    unload();
    if (s_self == this) s_self = nullptr;
}

// ---------------------------------------------------------------- chargement

bool LibretroHost::loadCore(const QString &path, QString *error) {
    unload();
    s_self = this;
    m_lib.setFileName(path);
    if (!m_lib.load()) {
        if (error) *error = QStringLiteral("Impossible de charger le core : ") + m_lib.errorString();
        return false;
    }
    bool ok = resolve(c_init, "retro_init") && resolve(c_deinit, "retro_deinit") &&
              resolve(c_api_version, "retro_api_version") &&
              resolve(c_get_system_info, "retro_get_system_info") &&
              resolve(c_get_av_info, "retro_get_system_av_info") &&
              resolve(c_set_env, "retro_set_environment") &&
              resolve(c_set_video, "retro_set_video_refresh") &&
              resolve(c_set_audio, "retro_set_audio_sample") &&
              resolve(c_set_audio_batch, "retro_set_audio_sample_batch") &&
              resolve(c_set_poll, "retro_set_input_poll") &&
              resolve(c_set_input, "retro_set_input_state") &&
              resolve(c_reset, "retro_reset") && resolve(c_run, "retro_run") &&
              resolve(c_serialize_size, "retro_serialize_size") &&
              resolve(c_serialize, "retro_serialize") &&
              resolve(c_unserialize, "retro_unserialize") &&
              resolve(c_load_game, "retro_load_game") &&
              resolve(c_unload_game, "retro_unload_game") &&
              resolve(c_get_memory_data, "retro_get_memory_data") &&
              resolve(c_get_memory_size, "retro_get_memory_size");
    if (!ok) {
        if (error) *error = QStringLiteral("Ce fichier n'est pas un core libretro valide.");
        m_lib.unload();
        return false;
    }
    if (c_api_version() != RETRO_API_VERSION) {
        if (error) *error = QStringLiteral("Version d'API libretro incompatible.");
        m_lib.unload();
        return false;
    }
    m_corePath = path;
    m_corePathUtf8 = path.toUtf8();
    m_systemUtf8 = systemDir.toUtf8();
    m_saveUtf8 = saveDir.toUtf8();

    c_set_env(&LibretroHost::envCb);
    c_set_video(&LibretroHost::videoCb);
    c_set_audio(&LibretroHost::audioCb);
    c_set_audio_batch(&LibretroHost::audioBatchCb);
    c_set_poll(&LibretroHost::pollCb);
    c_set_input(&LibretroHost::inputCb);
    c_init();
    m_coreLoaded = true;

    retro_system_info info;
    std::memset(&info, 0, sizeof(info));
    c_get_system_info(&info);
    m_coreName = QString::fromUtf8(info.library_name ? info.library_name : "?") + QLatin1Char(' ') +
                 QString::fromUtf8(info.library_version ? info.library_version : "");
    return true;
}

bool LibretroHost::loadGame(const QString &romPath, QString *error) {
    if (!m_coreLoaded) {
        if (error) *error = QStringLiteral("Aucun core chargé.");
        return false;
    }
    retro_system_info info;
    std::memset(&info, 0, sizeof(info));
    c_get_system_info(&info);

    QFile f(romPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Impossible d'ouvrir la ROM.");
        return false;
    }
    m_romPathUtf8 = QFileInfo(romPath).absoluteFilePath().toUtf8();
    retro_game_info game;
    std::memset(&game, 0, sizeof(game));
    game.path = m_romPathUtf8.constData();
    if (info.need_fullpath) {
        game.data = nullptr;
        game.size = 0;
    } else {
        m_romData = f.readAll();
        game.data = m_romData.constData();
        game.size = size_t(m_romData.size());
    }
    f.close();

    if (!c_load_game(&game)) {
        if (error)
            *error = QStringLiteral("Le core a refusé la ROM (BIOS/firmware manquant dans le dossier « system » ?).");
        return false;
    }
    retro_system_av_info av;
    std::memset(&av, 0, sizeof(av));
    c_get_av_info(&av);
    if (m_hwRequested) {
        QString glErr;
        const unsigned w = std::max<unsigned>(av.geometry.max_width, 256u * unsigned(renderScale));
        const unsigned h = std::max<unsigned>(av.geometry.max_height, 384u * unsigned(renderScale));
        if (!gl || !gl->create(w, h, m_hw.depth, m_hw.stencil, &glErr)) {
            c_unload_game();
            if (error) *error = glErr.isEmpty() ? QStringLiteral("OpenGL indisponible.") : glErr;
            return false;
        }
        if (m_hw.context_reset) m_hw.context_reset();
    }
    m_gameLoaded = true;
    m_fps = av.timing.fps;
    m_sampleRate = av.timing.sample_rate;
    applyOverrides();
    return true;
}

void LibretroHost::unload() {
    if (m_gameLoaded) {
        c_unload_game();
        m_gameLoaded = false;
    }
    if (m_hwRequested) {
        if (m_hw.context_destroy) m_hw.context_destroy();
        if (gl) gl->destroy();
        m_hwRequested = false;
        std::memset(&m_hw, 0, sizeof(m_hw));
    }
    if (m_coreLoaded) {
        c_deinit();
        m_coreLoaded = false;
    }
    if (m_lib.isLoaded()) m_lib.unload();
    m_options.clear();
    m_romData.clear();
    m_lastSize = QSize();
}

void LibretroHost::runFrame() {
    if (m_gameLoaded) c_run();
}
void LibretroHost::reset() {
    if (m_gameLoaded) c_reset();
}

QByteArray LibretroHost::saveState() {
    if (!m_gameLoaded) return {};
    size_t n = c_serialize_size();
    if (n == 0) return {};
    QByteArray b(int(n), 0);
    if (!c_serialize(b.data(), n)) return {};
    return b;
}
bool LibretroHost::loadState(const QByteArray &data) {
    if (!m_gameLoaded || data.isEmpty()) return false;
    return c_unserialize(data.constData(), size_t(data.size()));
}

QByteArray LibretroHost::readSram() const {
    if (!m_gameLoaded) return {};
    void *p = c_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t n = c_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!p || n == 0) return {};
    return QByteArray(static_cast<const char *>(p), int(n));
}
void LibretroHost::writeSram(const QByteArray &data) {
    if (!m_gameLoaded) return;
    void *p = c_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t n = c_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!p || n == 0) return;
    std::memcpy(p, data.constData(), std::min(n, size_t(data.size())));
}

// ---------------------------------------------------------------- options

static QString norm(const QString &s) {
    QString r;
    for (QChar c : s.toLower())
        if (c.isLetterOrNumber()) r += c;
    return r;
}

void LibretroHost::setLegacyVariables(const retro_variable *vars) {
    for (; vars && vars->key; ++vars) {
        CoreOption o;
        o.key = QString::fromUtf8(vars->key);
        const QString v = QString::fromUtf8(vars->value ? vars->value : "");
        const int semi = v.indexOf(QLatin1Char(';'));
        if (semi >= 0) o.values = v.mid(semi + 1).trimmed().split(QLatin1Char('|'));
        if (!o.values.isEmpty()) o.value = o.values.first();
        m_options.insert(o.key, o);
    }
    applyOverrides();
}

void LibretroHost::setOptionsV1(const retro_core_option_definition *defs) {
    for (; defs && defs->key; ++defs) {
        CoreOption o;
        o.key = QString::fromUtf8(defs->key);
        for (int i = 0; i < RETRO_NUM_CORE_OPTION_VALUES_MAX && defs->values[i].value; ++i)
            o.values << QString::fromUtf8(defs->values[i].value);
        o.value = defs->default_value ? QString::fromUtf8(defs->default_value)
                                      : (o.values.isEmpty() ? QString() : o.values.first());
        m_options.insert(o.key, o);
    }
    applyOverrides();
}

void LibretroHost::setOptionsV2(const retro_core_options_v2 *opts) {
    if (!opts) return;
    for (const retro_core_option_v2_definition *d = opts->definitions; d && d->key; ++d) {
        CoreOption o;
        o.key = QString::fromUtf8(d->key);
        for (int i = 0; i < RETRO_NUM_CORE_OPTION_VALUES_MAX && d->values[i].value; ++i)
            o.values << QString::fromUtf8(d->values[i].value);
        o.value = d->default_value ? QString::fromUtf8(d->default_value)
                                   : (o.values.isEmpty() ? QString() : o.values.first());
        m_options.insert(o.key, o);
    }
    applyOverrides();
}

// Notre interface sépare les deux écrans elle-même : on demande donc au core
// une disposition « haut/bas » sans espace entre les écrans.
void LibretroHost::applyOverrides() {
    for (auto it = m_options.begin(); it != m_options.end(); ++it) {
        CoreOption &o = it.value();
        if (o.key.contains(QLatin1String("screen_layout"))) {
            for (const QString &v : o.values)
                if (norm(v) == QLatin1String("topbottom")) o.value = v;
        } else if (o.key.contains(QLatin1String("screen_gap"))) {
            for (const QString &v : o.values)
                if (norm(v) == QLatin1String("0") || norm(v) == QLatin1String("0px")) o.value = v;
        } else if (o.key.endsWith(QLatin1String("opengl_renderer"))) {
            o.value = renderScale > 1 ? QStringLiteral("enabled") : QStringLiteral("disabled");
        } else if (o.key.contains(QLatin1String("render_mode"))) {
            for (const QString &v : o.values) {
                const bool isGl = norm(v).contains(QLatin1String("opengl"));
                if (isGl == (renderScale > 1)) o.value = v;
            }
        } else if (o.key.contains(QLatin1String("opengl_resolution")) && renderScale > 1) {
            for (const QString &v : o.values)
                if (v.trimmed().startsWith(QString::number(renderScale) + QLatin1Char('x'))) o.value = v;
        }
        o.valueUtf8 = o.value.toUtf8();
    }
    m_optionsDirty = true;
}

// ---------------------------------------------------------------- callbacks

static void logCallback(enum retro_log_level level, const char *fmt, ...) {
    if (level < RETRO_LOG_INFO || !s_self || !s_self->onLog) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    s_self->onLog(QString::fromUtf8(buf).trimmed());
}

bool LibretroHost::envCb(unsigned cmd, void *data) {
    return s_self ? s_self->handleEnv(cmd, data) : false;
}

bool LibretroHost::handleEnv(unsigned cmd, void *data) {
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        auto *cb = static_cast<retro_hw_render_callback *>(data);
        if (!gl || renderScale <= 1 || !gl->hasSurface() || cb->context_type != RETRO_HW_CONTEXT_OPENGL_CORE) return false;
        cb->get_current_framebuffer = &LibretroHost::hwFbo;
        cb->get_proc_address = &LibretroHost::hwProc;
        m_hw = *cb;
        m_hwRequested = true;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        if (!gl || renderScale <= 1) return false;
        *static_cast<unsigned *>(data) = RETRO_HW_CONTEXT_OPENGL_CORE;
        return true;
    case RETRO_ENVIRONMENT_SET_ROTATION: return true;
    case RETRO_ENVIRONMENT_GET_OVERSCAN: *static_cast<bool *>(data) = false; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *static_cast<bool *>(data) = true; return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: {
        auto *m = static_cast<const retro_message *>(data);
        if (m && m->msg) log(QString::fromUtf8(m->msg));
        return true;
    }
    case RETRO_ENVIRONMENT_SET_MESSAGE_EXT: {
        auto *m = static_cast<const retro_message_ext *>(data);
        if (m && m->msg) log(QString::fromUtf8(m->msg));
        return true;
    }
    case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION: *static_cast<unsigned *>(data) = 1; return true;
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL: return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
        *static_cast<const char **>(data) = m_systemUtf8.constData();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char **>(data) = m_saveUtf8.constData();
        return true;
    case RETRO_ENVIRONMENT_GET_LIBRETRO_PATH:
        *static_cast<const char **>(data) = m_corePathUtf8.constData();
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        auto fmt = *static_cast<const retro_pixel_format *>(data);
        if (fmt == RETRO_PIXEL_FORMAT_XRGB8888 || fmt == RETRO_PIXEL_FORMAT_RGB565 ||
            fmt == RETRO_PIXEL_FORMAT_0RGB1555) {
            m_pixelFormat = fmt;
            return true;
        }
        return false;
    }
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: return true;
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO: return true;
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS: return true;
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS: return true;
    case RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY: return true;
    case RETRO_ENVIRONMENT_SET_FASTFORWARDING_OVERRIDE: return true;
    case RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE: return true;
    case RETRO_ENVIRONMENT_GET_INPUT_DEVICE_CAPABILITIES:
        *static_cast<uint64_t *>(data) = (1ull << RETRO_DEVICE_JOYPAD) | (1ull << RETRO_DEVICE_POINTER);
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback *>(data)->log = &logCallback;
        return true;
    case RETRO_ENVIRONMENT_GET_USERNAME: *static_cast<const char **>(data) = "GlassDS"; return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE: *static_cast<unsigned *>(data) = RETRO_LANGUAGE_FRENCH; return true;
    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE: *static_cast<int *>(data) = 3; return true;
    case RETRO_ENVIRONMENT_GET_FASTFORWARDING: *static_cast<bool *>(data) = fastForwarding; return true;
    case RETRO_ENVIRONMENT_GET_TARGET_REFRESH_RATE: *static_cast<float *>(data) = float(fps()); return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
        auto *av = static_cast<const retro_system_av_info *>(data);
        m_fps = av->timing.fps;
        m_sampleRate = av->timing.sample_rate;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_GEOMETRY: return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *static_cast<unsigned *>(data) = 2; return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: setLegacyVariables(static_cast<const retro_variable *>(data)); return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS: setOptionsV1(static_cast<const retro_core_option_definition *>(data)); return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
        setOptionsV1(static_cast<const retro_core_options_intl *>(data)->us);
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2: setOptionsV2(static_cast<const retro_core_options_v2 *>(data)); return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
        setOptionsV2(static_cast<const retro_core_options_v2_intl *>(data)->us);
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY: return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto *v = static_cast<retro_variable *>(data);
        if (!v || !v->key) return false;
        auto it = m_options.find(QString::fromUtf8(v->key));
        if (it == m_options.end()) return false;
        it->valueUtf8 = it->value.toUtf8();
        v->value = it->valueUtf8.constData();
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool *>(data) = m_optionsDirty;
        m_optionsDirty = false;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLE: {
        auto *v = static_cast<const retro_variable *>(data);
        if (!v || !v->key) return true;
        auto it = m_options.find(QString::fromUtf8(v->key));
        if (it == m_options.end()) return false;
        it->value = QString::fromUtf8(v->value);
        it->valueUtf8 = it->value.toUtf8();
        return true;
    }
    default: return false;  // rendu matériel, VFS, etc. : non pris en charge
    }
}

uintptr_t LibretroHost::hwFbo() { return (s_self && s_self->gl) ? s_self->gl->currentFbo() : 0; }
retro_proc_address_t LibretroHost::hwProc(const char *sym) {
    return (s_self && s_self->gl) ? reinterpret_cast<retro_proc_address_t>(s_self->gl->procAddress(sym)) : nullptr;
}

void LibretroHost::videoCb(const void *data, unsigned w, unsigned h, size_t pitch) {
    LibretroHost *s = s_self;
    if (s && data == RETRO_HW_FRAME_BUFFER_VALID && s->m_hwRequested && s->gl && s->gl->isCreated() && w && h) {
        QImage img = s->gl->readback(w, h, s->m_hw.bottom_left_origin);
        if (!img.isNull()) {
            s->m_lastSize = img.size();
            if (s->onVideo) s->onVideo(img);
        }
        return;
    }
    if (!s || !data || data == RETRO_HW_FRAME_BUFFER_VALID || w == 0 || h == 0) return;
    QImage img(int(w), int(h), QImage::Format_RGB32);
    const auto *src = static_cast<const uint8_t *>(data);
    switch (s->m_pixelFormat) {
    case RETRO_PIXEL_FORMAT_XRGB8888:
        for (unsigned y = 0; y < h; ++y) std::memcpy(img.scanLine(int(y)), src + y * pitch, w * 4);
        break;
    case RETRO_PIXEL_FORMAT_RGB565:
        for (unsigned y = 0; y < h; ++y) {
            auto *row = reinterpret_cast<const uint16_t *>(src + y * pitch);
            auto *dst = reinterpret_cast<uint32_t *>(img.scanLine(int(y)));
            for (unsigned x = 0; x < w; ++x) {
                const uint32_t p = row[x];
                const uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
                dst[x] = 0xFF000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) |
                         ((b << 3) | (b >> 2));
            }
        }
        break;
    default:  // 0RGB1555
        for (unsigned y = 0; y < h; ++y) {
            auto *row = reinterpret_cast<const uint16_t *>(src + y * pitch);
            auto *dst = reinterpret_cast<uint32_t *>(img.scanLine(int(y)));
            for (unsigned x = 0; x < w; ++x) {
                const uint32_t p = row[x];
                const uint32_t r = (p >> 10) & 31, g = (p >> 5) & 31, b = p & 31;
                dst[x] = 0xFF000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 3) | (g >> 2)) << 8) |
                         ((b << 3) | (b >> 2));
            }
        }
        break;
    }
    s->m_lastSize = img.size();
    if (s->onVideo) s->onVideo(img);
}

void LibretroHost::audioCb(int16_t l, int16_t r) {
    int16_t f[2] = {l, r};
    if (s_self && s_self->onAudio) s_self->onAudio(f, 1);
}
size_t LibretroHost::audioBatchCb(const int16_t *data, size_t frames) {
    if (s_self && s_self->onAudio) s_self->onAudio(data, frames);
    return frames;
}
void LibretroHost::pollCb() {}
int16_t LibretroHost::inputCb(unsigned port, unsigned device, unsigned index, unsigned id) {
    return (s_self && s_self->onInput) ? s_self->onInput(port, device, index, id) : 0;
}

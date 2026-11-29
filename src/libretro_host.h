#pragma once
// Hôte libretro minimal : charge un core (.dll), le fait tourner image par image,
// et relaie vidéo / audio / entrées. Tout doit être appelé depuis le MÊME thread.
#include <QByteArray>
#include <QImage>
#include <QLibrary>
#include <QMap>
#include <QString>
#include <QStringList>
#include <cstdint>
#include <functional>

#include "gl_backend.h"
#include "libretro.h"

struct CoreOption {
    QString key;
    QStringList values;
    QString value;       // valeur courante
    QByteArray valueUtf8;  // buffer renvoyé au core
};

class LibretroHost {
public:
    using VideoFn = std::function<void(const QImage &)>;
    using AudioFn = std::function<void(const int16_t *, size_t)>;
    using InputFn = std::function<int16_t(unsigned port, unsigned device, unsigned index, unsigned id)>;
    using LogFn = std::function<void(const QString &)>;

    LibretroHost();
    ~LibretroHost();

    VideoFn onVideo;
    AudioFn onAudio;
    InputFn onInput;
    LogFn onLog;

    QString systemDir, saveDir;
    bool fastForwarding = false;
    int renderScale = 1;         // 1 = rendu logiciel ; 2..8 = OpenGL (résolution interne x N)
    GlBackend *gl = nullptr;     // fourni par l'appli pour le rendu OpenGL
    bool usingOpenGL() const { return m_hwRequested; }

    bool loadCore(const QString &path, QString *error);
    bool loadGame(const QString &romPath, QString *error);
    void unload();
    bool isLoaded() const { return m_gameLoaded; }

    void runFrame();
    void reset();

    QByteArray saveState();
    bool loadState(const QByteArray &data);

    // SRAM (sauvegarde in-game) gérée par le frontend
    QByteArray readSram() const;
    void writeSram(const QByteArray &data);

    QString coreName() const { return m_coreName; }
    double fps() const { return m_fps > 1.0 ? m_fps : 60.0; }
    double sampleRate() const { return m_sampleRate > 1.0 ? m_sampleRate : 32768.0; }
    QSize lastFrameSize() const { return m_lastSize; }

    // Pour les tests / diagnostics
    const QMap<QString, CoreOption> &options() const { return m_options; }

private:
    static bool envCb(unsigned cmd, void *data);
    static uintptr_t hwFbo();
    static retro_proc_address_t hwProc(const char *sym);
    static void videoCb(const void *data, unsigned w, unsigned h, size_t pitch);
    static void audioCb(int16_t l, int16_t r);
    static size_t audioBatchCb(const int16_t *data, size_t frames);
    static void pollCb();
    static int16_t inputCb(unsigned port, unsigned device, unsigned index, unsigned id);

    bool handleEnv(unsigned cmd, void *data);
    void setLegacyVariables(const retro_variable *vars);
    void setOptionsV1(const retro_core_option_definition *defs);
    void setOptionsV2(const retro_core_options_v2 *opts);
    void applyOverrides();
    void log(const QString &s) { if (onLog) onLog(s); }
    template <typename T> bool resolve(T &fn, const char *name, bool required = true);

    QLibrary m_lib;
    bool m_coreLoaded = false, m_gameLoaded = false;
    QString m_corePath, m_coreName;
    QByteArray m_corePathUtf8, m_systemUtf8, m_saveUtf8;
    QByteArray m_romData;
    QByteArray m_romPathUtf8;

    retro_hw_render_callback m_hw{};
    bool m_hwRequested = false;

    retro_pixel_format m_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
    double m_fps = 60.0, m_sampleRate = 32768.0;
    QSize m_lastSize;
    QMap<QString, CoreOption> m_options;
    bool m_optionsDirty = false;

    // pointeurs de fonctions du core
    void (*c_init)() = nullptr;
    void (*c_deinit)() = nullptr;
    unsigned (*c_api_version)() = nullptr;
    void (*c_get_system_info)(retro_system_info *) = nullptr;
    void (*c_get_av_info)(retro_system_av_info *) = nullptr;
    void (*c_set_env)(retro_environment_t) = nullptr;
    void (*c_set_video)(retro_video_refresh_t) = nullptr;
    void (*c_set_audio)(retro_audio_sample_t) = nullptr;
    void (*c_set_audio_batch)(retro_audio_sample_batch_t) = nullptr;
    void (*c_set_poll)(retro_input_poll_t) = nullptr;
    void (*c_set_input)(retro_input_state_t) = nullptr;
    void (*c_reset)() = nullptr;
    void (*c_run)() = nullptr;
    size_t (*c_serialize_size)() = nullptr;
    bool (*c_serialize)(void *, size_t) = nullptr;
    bool (*c_unserialize)(const void *, size_t) = nullptr;
    bool (*c_load_game)(const retro_game_info *) = nullptr;
    void (*c_unload_game)() = nullptr;
    void *(*c_get_memory_data)(unsigned) = nullptr;
    size_t (*c_get_memory_size)(unsigned) = nullptr;
};

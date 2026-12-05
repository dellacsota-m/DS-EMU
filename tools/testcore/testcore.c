/* Faux core libretro de démonstration : deux "écrans" 256x192 empilés (256x384),
 * un son, des états sauvegardés et une SRAM. Sert à tester l'interface sans émulateur.
 * Licence : domaine public. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "libretro.h"

#if defined(_WIN32)
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif

#define W 256
#define H 384

static retro_environment_t env_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t poll_cb;
static retro_input_state_t input_cb;

/* --- chemin OpenGL (facultatif) : 2 moitiés colorées dessinées avec glClear + scissor --- */
static struct retro_hw_render_callback hw;
static bool use_gl = false;
static int gl_scale = 1;
typedef void (*fn_bindfb)(unsigned, unsigned);
typedef void (*fn_viewport)(int, int, int, int);
typedef void (*fn_enable)(unsigned);
typedef void (*fn_scissor)(int, int, int, int);
typedef void (*fn_clearcolor)(float, float, float, float);
typedef void (*fn_clear)(unsigned);
static fn_bindfb p_bindfb; static fn_viewport p_viewport; static fn_enable p_enable;
static fn_scissor p_scissor; static fn_clearcolor p_clearcolor; static fn_clear p_clear;
static void ctx_reset(void) {
    p_bindfb = (fn_bindfb)hw.get_proc_address("glBindFramebuffer");
    p_viewport = (fn_viewport)hw.get_proc_address("glViewport");
    p_enable = (fn_enable)hw.get_proc_address("glEnable");
    p_scissor = (fn_scissor)hw.get_proc_address("glScissor");
    p_clearcolor = (fn_clearcolor)hw.get_proc_address("glClearColor");
    p_clear = (fn_clear)hw.get_proc_address("glClear");
}
static void ctx_destroy(void) {}
static int read_scale(void) {
    struct retro_variable v = {"melonds_opengl_resolution", NULL};
    if (env_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &v) && v.value && v.value[0] >= '1' && v.value[0] <= '8') return v.value[0] - '0';
    return 1;
}

static uint32_t frame_buf[W * H];
static uint32_t frame_count;
static double phase;
static uint8_t sram[8192];
static struct retro_variable vars[] = {
    {"melonds_screen_layout", "Disposition; top-bottom|left-right"},
    {"melonds_screen_gap", "Ecart; 0|8|16"},
    {"melonds_opengl_renderer", "OpenGL; disabled|enabled"},
    {"melonds_opengl_resolution", "Resolution; 1x native (256x192)|2x native (512x384)|3x native (768x576)|4x native (1024x768)"},
    {NULL, NULL}};

EXPORT unsigned retro_api_version(void) { return RETRO_API_VERSION; }
EXPORT void retro_set_environment(retro_environment_t cb) {
    env_cb = cb;
    cb(RETRO_ENVIRONMENT_SET_VARIABLES, vars);
}
EXPORT void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
EXPORT void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
EXPORT void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
EXPORT void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
EXPORT void retro_set_input_state(retro_input_state_t cb) { input_cb = cb; }
EXPORT void retro_init(void) {}
EXPORT void retro_deinit(void) {}
EXPORT void retro_set_controller_port_device(unsigned p, unsigned d) { (void)p; (void)d; }
EXPORT void retro_get_system_info(struct retro_system_info *info) {
    memset(info, 0, sizeof(*info));
    info->library_name = "GlassDS TestCore";
    info->library_version = "1.0";
    info->valid_extensions = "nds";
    info->need_fullpath = false;
}
EXPORT void retro_get_system_av_info(struct retro_system_av_info *info) {
    memset(info, 0, sizeof(*info));
    int sc = use_gl ? gl_scale : 1;
    info->geometry.base_width = W * sc;
    info->geometry.base_height = H * sc;
    info->geometry.max_width = W * 4;
    info->geometry.max_height = H * 4;
    info->geometry.aspect_ratio = (float)W / H;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 48000.0;
}
EXPORT bool retro_load_game(const struct retro_game_info *game) {
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
    (void)game;
    struct retro_variable gv = {"melonds_opengl_renderer", NULL};
    env_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    frame_count = 0;
    use_gl = false;
    if (env_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &gv) && gv.value && gv.value[0] == 'e') {
        memset(&hw, 0, sizeof(hw));
        hw.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
        hw.version_major = 3;
        hw.version_minor = 3;
        hw.context_reset = ctx_reset;
        hw.context_destroy = ctx_destroy;
        hw.depth = true;
        hw.stencil = true;
        hw.bottom_left_origin = true;
        if (env_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw)) {
            use_gl = true;
            gl_scale = read_scale();
        }
    }
    return true;
}
EXPORT void retro_unload_game(void) {}
EXPORT void retro_reset(void) { frame_count = 0; }
EXPORT unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
EXPORT bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) {
    (void)t; (void)g; (void)n; return false;
}
EXPORT size_t retro_serialize_size(void) { return sizeof(frame_count); }
EXPORT bool retro_serialize(void *data, size_t size) {
    if (size < sizeof(frame_count)) return false;
    memcpy(data, &frame_count, sizeof(frame_count));
    return true;
}
EXPORT bool retro_unserialize(const void *data, size_t size) {
    if (size < sizeof(frame_count)) return false;
    memcpy(&frame_count, data, sizeof(frame_count));
    return true;
}
EXPORT void retro_cheat_reset(void) {}
EXPORT void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
EXPORT void *retro_get_memory_data(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? sram : NULL; }
EXPORT size_t retro_get_memory_size(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? sizeof(sram) : 0; }

static void fill_rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < W && j >= 0 && j < H) frame_buf[j * W + i] = c;
}

static void run_gl(void) {
    const int w = W * gl_scale, h = H * gl_scale;
    const int half = h / 2;
    const float t = (float)(frame_count % 120) / 120.0f;
    p_bindfb(0x8D40, (unsigned)hw.get_current_framebuffer());
    p_viewport(0, 0, w, h);
    p_enable(0x0C11);
    /* écran du haut = moitié HAUTE de l'image (origine en bas à gauche en GL) : bleu -> vert */
    p_scissor(0, half, w, half);
    p_clearcolor(0.1f, 0.2f + 0.6f * t, 0.8f - 0.5f * t, 1.0f);
    p_clear(0x4000);
    p_scissor((int)(t * (float)(w - 8 * gl_scale)), half, 8 * gl_scale, half);  /* barre blanche mobile */
    p_clearcolor(1, 1, 1, 1);
    p_clear(0x4000);
    /* écran du bas : orange, avec un carré rouge dans le coin BAS-GAUCHE */
    p_scissor(0, 0, w, half);
    p_clearcolor(0.8f, 0.4f, 0.1f, 1.0f);
    p_clear(0x4000);
    p_scissor(0, 0, 40 * gl_scale, 40 * gl_scale);
    p_clearcolor(1, 0, 0, 1);
    p_clear(0x4000);
    video_cb(RETRO_HW_FRAME_BUFFER_VALID, (unsigned)w, (unsigned)h, 0);
}

EXPORT void retro_run(void) {
    poll_cb();
    if (use_gl) {
        run_gl();
        int16_t snd[800 * 2];
        for (int i = 0; i < 800; i++) {
            int16_t v = (int16_t)(sin(phase) * 3000.0);
            phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
            snd[i * 2] = v; snd[i * 2 + 1] = v;
        }
        audio_batch_cb(snd, 800);
        frame_count++;
        return;
    }
    /* écran du haut : dégradé bleu qui défile + barre mobile */
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < W; x++) {
            int v = (x + frame_count) & 255;
            frame_buf[y * W + x] = (uint32_t)((40 << 16) | ((y + 40) << 8) | (120 + v / 3));
        }
    fill_rect((int)((frame_count * 3) % W), 0, 6, 192, 0xFFFFFF);
    fill_rect(0, 0, W, 2, 0xFFFFFF); fill_rect(0, 190, W, 2, 0xFFFFFF);
    fill_rect(0, 0, 2, 192, 0xFFFFFF); fill_rect(254, 0, 2, 192, 0xFFFFFF);
    /* écran du bas : quadrillage orange (noir entre les images 300 et 480 de chaque cycle de 600 = fausse « cinématique ») */
    int cinematic = (frame_count % 600) >= 300 && (frame_count % 600) < 480;
    for (int y = 192; y < H; y++)
        for (int x = 0; x < W; x++) {
            int g = (x % 32 == 0) || ((y - 192) % 32 == 0);
            frame_buf[y * W + x] = cinematic ? 0x000000 : (g ? 0xFFD080 : 0x603010);
        }
    /* boutons pressés = petits carrés en haut à gauche de l'écran du haut */
    for (unsigned id = 0; id < 12; id++)
        if (input_cb(0, RETRO_DEVICE_JOYPAD, 0, id))
            fill_rect(8 + (int)id * 10, 8, 8, 8, 0xFFFF00);
    /* pointeur tactile = croix rouge */
    if (input_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED)) {
        int px = (input_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X) + 32768) * W / 65536;
        int py = (input_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y) + 32768) * H / 65536;
        fill_rect(px - 6, py - 1, 13, 3, 0xFF0000);
        fill_rect(px - 1, py - 6, 3, 13, 0xFF0000);
        sram[0]++;
    }
    video_cb(frame_buf, W, H, W * 4);

    /* son : sinus 440 Hz */
    int16_t snd[800 * 2];
    for (int i = 0; i < 800; i++) {
        int16_t s = (int16_t)(sin(phase) * 3000.0);
        phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
        snd[i * 2] = s; snd[i * 2 + 1] = s;
    }
    audio_batch_cb(snd, 800);
    frame_count++;
}

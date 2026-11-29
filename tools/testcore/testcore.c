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

static uint32_t frame_buf[W * H];
static uint32_t frame_count;
static double phase;
static uint8_t sram[8192];
static struct retro_variable vars[] = {
    {"melonds_screen_layout", "Disposition; top-bottom|left-right"},
    {"melonds_screen_gap", "Ecart; 0|8|16"},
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
    info->geometry.base_width = W;
    info->geometry.base_height = H;
    info->geometry.max_width = W;
    info->geometry.max_height = H;
    info->geometry.aspect_ratio = (float)W / H;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 48000.0;
}
EXPORT bool retro_load_game(const struct retro_game_info *game) {
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
    (void)game;
    env_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    frame_count = 0;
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

EXPORT void retro_run(void) {
    poll_cb();
    /* écran du haut : dégradé bleu qui défile + barre mobile */
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < W; x++) {
            int v = (x + frame_count) & 255;
            frame_buf[y * W + x] = (uint32_t)((40 << 16) | ((y + 40) << 8) | (120 + v / 3));
        }
    fill_rect((int)((frame_count * 3) % W), 0, 6, 192, 0xFFFFFF);
    fill_rect(0, 0, W, 2, 0xFFFFFF); fill_rect(0, 190, W, 2, 0xFFFFFF);
    fill_rect(0, 0, 2, 192, 0xFFFFFF); fill_rect(254, 0, 2, 192, 0xFFFFFF);
    /* écran du bas : quadrillage orange */
    for (int y = 192; y < H; y++)
        for (int x = 0; x < W; x++) {
            int g = (x % 32 == 0) || ((y - 192) % 32 == 0);
            frame_buf[y * W + x] = g ? 0xFFD080 : 0x603010;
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

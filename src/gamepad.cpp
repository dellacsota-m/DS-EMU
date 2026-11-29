#include "gamepad.h"

#include "libretro.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <xinput.h>

#include <chrono>

uint32_t pollGamepad(bool *connected) {
    using clock = std::chrono::steady_clock;
    static bool present = false;
    static clock::time_point lastScan{};
    const auto now = clock::now();
    // Interroger une manette absente est lent : on ne réessaie qu'une fois par seconde
    if (!present && now - lastScan < std::chrono::seconds(1)) {
        *connected = false;
        return 0;
    }
    lastScan = now;

    XINPUT_STATE st;
    ZeroMemory(&st, sizeof(st));
    if (XInputGetState(0, &st) != ERROR_SUCCESS) {
        present = false;
        *connected = false;
        return 0;
    }
    present = true;
    *connected = true;

    const WORD b = st.Gamepad.wButtons;
    uint32_t m = 0;
    auto set = [&m](bool on, unsigned id) {
        if (on) m |= (1u << id);
    };
    set((b & XINPUT_GAMEPAD_DPAD_UP) != 0, RETRO_DEVICE_ID_JOYPAD_UP);
    set((b & XINPUT_GAMEPAD_DPAD_DOWN) != 0, RETRO_DEVICE_ID_JOYPAD_DOWN);
    set((b & XINPUT_GAMEPAD_DPAD_LEFT) != 0, RETRO_DEVICE_ID_JOYPAD_LEFT);
    set((b & XINPUT_GAMEPAD_DPAD_RIGHT) != 0, RETRO_DEVICE_ID_JOYPAD_RIGHT);

    // Le stick gauche fait aussi office de croix directionnelle
    const int dz = 14000;
    set(st.Gamepad.sThumbLY > dz, RETRO_DEVICE_ID_JOYPAD_UP);
    set(st.Gamepad.sThumbLY < -dz, RETRO_DEVICE_ID_JOYPAD_DOWN);
    set(st.Gamepad.sThumbLX < -dz, RETRO_DEVICE_ID_JOYPAD_LEFT);
    set(st.Gamepad.sThumbLX > dz, RETRO_DEVICE_ID_JOYPAD_RIGHT);

    // Boutons repérés par leur POSITION (disposition Nintendo) : B Xbox (droite) = A DS, etc.
    set((b & XINPUT_GAMEPAD_B) != 0, RETRO_DEVICE_ID_JOYPAD_A);
    set((b & XINPUT_GAMEPAD_A) != 0, RETRO_DEVICE_ID_JOYPAD_B);
    set((b & XINPUT_GAMEPAD_Y) != 0, RETRO_DEVICE_ID_JOYPAD_X);
    set((b & XINPUT_GAMEPAD_X) != 0, RETRO_DEVICE_ID_JOYPAD_Y);
    set((b & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0 || st.Gamepad.bLeftTrigger > 100, RETRO_DEVICE_ID_JOYPAD_L);
    set((b & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0 || st.Gamepad.bRightTrigger > 100, RETRO_DEVICE_ID_JOYPAD_R);
    set((b & XINPUT_GAMEPAD_START) != 0, RETRO_DEVICE_ID_JOYPAD_START);
    set((b & XINPUT_GAMEPAD_BACK) != 0, RETRO_DEVICE_ID_JOYPAD_SELECT);
    return m;
}
#else
uint32_t pollGamepad(bool *connected) {
    *connected = false;
    return 0;
}
#endif

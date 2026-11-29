#pragma once
#include <cstdint>

// Lit la première manette (Windows : XInput = Xbox et compatibles).
// Retourne un masque de boutons DS au format libretro (bit n = RETRO_DEVICE_ID_JOYPAD_n).
// *connected indique si une manette est branchée.
uint32_t pollGamepad(bool *connected);

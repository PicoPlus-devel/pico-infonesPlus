#pragma once

#include <stdint.h>

// Advance once per emulated frame and return synthetic buttons in NES order.
uint8_t ps2pad_combo_buttons(unsigned port);
void ps2pad_reset_combos();

// Native PS2 backend for the existing two-port GPIO pad interface.
#include "nespad.h"
#include "ps2pad.h"

#include "hardware/gpio.h"
#include "pico/time.h"

uint8_t nespad_states[2]{};
uint16_t nespad_states_ext[2]{};
uint16_t nespad_raw_ext[2]{};
uint8_t nespad_padtype[2]{};
nespad_mouse_state nespad_mouse[2]{};

namespace
{
constexpr uint commandPin = PS2_CMD_PIN;
constexpr uint32_t halfCycleUs = 2;
constexpr uint32_t byteGapUs = 20;

struct Port
{
    uint clock;
    uint data;
    uint select;
    bool enabled;
};

Port ports[2]{};
bool readPending = false;

enum class ComboPhase { Idle, AddB, Held };
ComboPhase comboPhase[2]{};
constexpr uint16_t triangleButton = 1u << 9; // X in the shared SNES-order state.
constexpr uint8_t nesA = 1u << 0;
constexpr uint8_t nesB = 1u << 1;

void initOutput(uint pin)
{
    gpio_init(pin);
    gpio_put(pin, 1);
    gpio_set_dir(pin, GPIO_OUT);
}

uint8_t transfer(const Port &port, uint8_t command)
{
    uint8_t reply = 0;
    for (unsigned bit = 0; bit < 8; ++bit)
    {
        gpio_put(port.clock, 0);
        gpio_put(commandPin, (command >> bit) & 1u);
        busy_wait_us_32(halfCycleUs);
        gpio_put(port.clock, 1);
        busy_wait_us_32(halfCycleUs);
        reply |= static_cast<uint8_t>(gpio_get(port.data) << bit);
    }
    return reply;
}

// Indexed by bit in the PS2 reply, with the result in SNES serial button order.
// Circle/Cross are the right/bottom face buttons; Triangle/Square are top/left.
constexpr uint16_t buttonMap[16] = {
    1u << 2, 0, 0, 1u << 3, 1u << 4, 1u << 7, 1u << 5, 1u << 6,
    1u << 10, 1u << 11, 1u << 10, 1u << 11, triangleButton, 1u << 8, 1u << 0, 1u << 1,
};

void readPad(unsigned index)
{
    const Port &port = ports[index];
    gpio_put(port.select, 0);
    busy_wait_us_32(byteGapUs / 2);
    transfer(port, 0x01);
    busy_wait_us_32(byteGapUs);
    const uint8_t mode = transfer(port, 0x42);
    busy_wait_us_32(byteGapUs);
    const uint8_t marker = transfer(port, 0);
    const bool valid = marker == 0x5a && (mode == 0x41 || mode == 0x73 || mode == 0x79);
    uint16_t raw = 0;
    if (valid)
    {
        // Drain the entire report in digital, analog or pressure mode.
        const unsigned count = 2u * (mode & 0x0fu);
        for (unsigned byte = 0; byte < count; ++byte)
        {
            busy_wait_us_32(byteGapUs);
            const uint8_t value = transfer(port, 0);
            if (byte < 2)
                raw |= static_cast<uint16_t>(value) << (byte * 8);
        }
    }
    gpio_put(port.select, 1);

    // A malformed or missing reply releases the buttons, including on unplug.
    uint16_t buttons = 0;
    if (valid)
    {
        for (unsigned bit = 0; bit < 16; ++bit)
        {
            if (!(raw & (1u << bit)))
                buttons |= buttonMap[bit];
        }
    }
    nespad_raw_ext[index] = valid ? static_cast<uint16_t>(~raw) : 0;
    nespad_states_ext[index] = buttons;
    nespad_states[index] = static_cast<uint8_t>(buttons);
    nespad_padtype[index] = valid ? NESPAD_TYPE_SNES : NESPAD_TYPE_UNKNOWN;
}
}

bool nespad_begin(uint8_t padnum, uint32_t, uint8_t clkPin, uint8_t dataPin,
                  uint8_t latPin, PIO)
{
    // The old second-port clock pin is shared CMD in the PS2 harness.
    const uint clock = padnum == 0 ? clkPin : ports[0].clock;
    ports[padnum] = {clock, dataPin, latPin, true};
    if (padnum == 0)
    {
        initOutput(clock);
        initOutput(commandPin);
    }
    initOutput(latPin);
    gpio_init(dataPin);
    gpio_pull_up(dataPin);
    return true;
}

void nespad_read_start()
{
    readPending = true;
}

void nespad_read_finish()
{
    if (!readPending)
        return;

    readPending = false;
    for (unsigned index = 0; index < 2; ++index)
    {
        if (ports[index].enabled)
            readPad(index);
    }
}

uint8_t ps2pad_combo_buttons(unsigned port)
{
    auto &phase = comboPhase[port];
    if (nespad_padtype[port] == NESPAD_TYPE_UNKNOWN)
    {
        phase = ComboPhase::Idle;
        return 0;
    }

    const bool triangle = nespad_states_ext[port] & triangleButton;
    if (phase == ComboPhase::AddB)
    {
        // Complete the second frame even if Triangle was released after frame one.
        phase = triangle ? ComboPhase::Held : ComboPhase::Idle;
        return nesA | nesB;
    }
    if (!triangle)
    {
        phase = ComboPhase::Idle;
        return 0;
    }
    if (phase == ComboPhase::Idle)
    {
        phase = ComboPhase::AddB;
        return nesA;
    }
    return nesA | nesB;
}

void ps2pad_reset_combos()
{
    for (auto &phase : comboPhase)
        phase = ComboPhase::Idle;
}

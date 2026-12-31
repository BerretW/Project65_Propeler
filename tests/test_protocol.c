#include <assert.h>
#include "../Firmware/protocol.h"

static bool selected;
static unsigned count;
static uint8_t last;

static void select_flash(bool value) { selected = value; }
static uint8_t transfer(uint8_t value) {
    assert(selected);
    ++count;
    last = value;
    return value ^ 0xff;
}

int main(void) {
    propeler_state state;
    const propeler_spi spi = { select_flash, transfer };
    propeler_reset(&state);
    assert(propeler_registers(&state) == 0xff10);
    propeler_write(&state, &spi, false, 0x02);
    assert(propeler_registers(&state) == 0x0210);
    propeler_write(&state, &spi, true, 0x9f);
    assert(count == 0 && propeler_registers(&state) == 0x0214);
    propeler_write(&state, &spi, false, 0x03);
    assert(propeler_registers(&state) == 0x0210);
    propeler_write(&state, &spi, false, 0x01);
    assert(selected && propeler_registers(&state) == 0x0211);
    propeler_write(&state, &spi, true, 0x9f);
    assert(count == 1 && last == 0x9f && propeler_registers(&state) == 0x6011);
    propeler_write(&state, &spi, false, 0x00);
    assert(!selected && propeler_registers(&state) == 0x6010);
    propeler_write(&state, &spi, false, 0x55);
    assert(propeler_registers(&state) == 0x6014);
    propeler_reset(&state);
    assert(propeler_registers(&state) == 0xff10);
}

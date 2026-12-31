#include "protocol.h"

void propeler_reset(propeler_state *state) {
    *state = (propeler_state){.response = 0xff};
}

void propeler_write(propeler_state *state, const propeler_spi *spi,
                    bool data_register, uint8_t value) {
    if (data_register) {
        if (state->selected) {
            state->response = spi->transfer(value);
        } else {
            state->error = true;
        }
        return;
    }
    switch (value) {
    case 0x00:
        spi->select(false);
        state->selected = false;
        break;
    case 0x01:
        spi->select(true);
        state->selected = true;
        break;
    case 0x02:
        state->response = PROPELER_VERSION;
        break;
    case 0x03:
        state->error = false;
        break;
    default:
        state->error = true;
        break;
    }
}

uint16_t propeler_registers(const propeler_state *state) {
    const uint8_t status = PROPELER_REVISION |
        (state->selected ? PROPELER_SELECTED : 0) |
        (state->error ? PROPELER_ERROR : 0);
    return (uint16_t)status | ((uint16_t)state->response << 8);
}

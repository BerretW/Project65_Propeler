#ifndef PROPELER_PROTOCOL_H
#define PROPELER_PROTOCOL_H
#include <stdbool.h>
#include <stdint.h>

enum {
    PROPELER_REVISION = 0x10,
    PROPELER_VERSION = 0x02,
    PROPELER_SELECTED = 0x01,
    PROPELER_BUSY = 0x02,
    PROPELER_ERROR = 0x04
};

typedef struct {
    bool selected;
    bool error;
    uint8_t response;
} propeler_state;

typedef struct {
    void (*select)(bool selected);
    uint8_t (*transfer)(uint8_t tx);
} propeler_spi;

void propeler_reset(propeler_state *state);
void propeler_write(propeler_state *state, const propeler_spi *spi,
                     bool data_register, uint8_t value);
uint16_t propeler_registers(const propeler_state *state);

#endif

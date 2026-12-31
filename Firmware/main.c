#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/spi.h"
#include "host_bus.pio.h"
#include "protocol.h"
#include "activity_led.h"

enum {
    DATA_BASE = 0,
    DATA_COUNT = 8,
    A0 = 8,
    PS2_CLK = 9,
    PS2_DATA = 10,
    MEM_R = 11,
    HOST_CS = 12,
    RESERVED = 13,
    FLASH_CS = 14,
    HOST_IRQ = 15,
    SPI_SCK = 26,
    SPI_MOSI = 27,
    SPI_MISO = 28,
    RESET_N = 29
};

static const uint32_t DATA_MASK = 0xffu;
static PIO const bus_pio = pio0;
static uint bus_sm;
static uint bus_offset;
static pio_sm_config bus_config;

static void flash_select(bool selected) {
    gpio_put(FLASH_CS, !selected);
}

static uint8_t flash_transfer(uint8_t value) {
    uint8_t received = 0xff;
    spi_write_read_blocking(spi1, &value, &received, 1);
    return received;
}

static const propeler_spi flash_spi = {
    .select = flash_select,
    .transfer = flash_transfer
};

static void init_pins(void) {
    // All host-facing signals start as inputs, including unused IRQ and PS/2.
    for (uint pin = DATA_BASE; pin <= HOST_IRQ; ++pin) {
        gpio_init(pin);
        gpio_disable_pulls(pin);
    }
    gpio_init(RESET_N);
    gpio_pull_up(RESET_N);
    gpio_pull_up(HOST_CS);
    gpio_pull_up(MEM_R);

    // Deselect external NOR before enabling the SPI peripheral.
    gpio_put(FLASH_CS, true);
    gpio_set_dir(FLASH_CS, GPIO_OUT);
    spi_init(spi1, 1000000);
    spi_set_format(spi1, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SPI_MISO, GPIO_FUNC_SPI);
}

static void bus_prepare(void) {
    bus_sm = pio_claim_unused_sm(bus_pio, true);
    bus_offset = pio_add_program(bus_pio, &host_bus_program);
    bus_config = host_bus_program_get_default_config(bus_offset);
    sm_config_set_in_pins(&bus_config, A0);
    sm_config_set_out_pins(&bus_config, DATA_BASE, DATA_COUNT);
    sm_config_set_jmp_pin(&bus_config, HOST_CS);
    sm_config_set_out_shift(&bus_config, true, false, 32);
    sm_config_set_in_shift(&bus_config, true, false, 32);
    sm_config_set_clkdiv(&bus_config, 1.0f);
    for (uint pin = DATA_BASE; pin < DATA_COUNT; ++pin) {
        // Force input until PIO is initialized. No internal pulls on the data bus.
        pio_gpio_init(bus_pio, pin);
        gpio_set_oeover(pin, GPIO_OVERRIDE_LOW);
    }
}

static void bus_stop(void) {
    for (uint pin = DATA_BASE; pin < DATA_COUNT; ++pin) {
        gpio_set_oeover(pin, GPIO_OVERRIDE_LOW);
    }
    pio_sm_set_enabled(bus_pio, bus_sm, false);
    pio_sm_set_pindirs_with_mask(bus_pio, bus_sm, 0, DATA_MASK);
    pio_sm_clear_fifos(bus_pio, bus_sm);
}

static void bus_start(const propeler_state *state) {
    pio_sm_init(bus_pio, bus_sm, bus_offset, &bus_config);
    pio_sm_set_pindirs_with_mask(bus_pio, bus_sm, 0, DATA_MASK);
    pio_sm_put(bus_pio, bus_sm, propeler_registers(state));
    for (uint pin = DATA_BASE; pin < DATA_COUNT; ++pin) {
        gpio_set_oeover(pin, GPIO_OVERRIDE_NORMAL);
    }
    pio_sm_set_enabled(bus_pio, bus_sm, true);
}

int main(void) {
    // Do not call stdio_init_all: default UART pins are on the host data bus.
    init_pins();
    bus_prepare();
    activity_led_init(HOST_CS);

    propeler_state state;
    propeler_reset(&state);
    bool running = false;
    while (true) {
        activity_led_poll();
        if (!gpio_get(RESET_N)) {
            if (running) {
                bus_stop();
                flash_select(false);
                propeler_reset(&state);
                running = false;
            }
            tight_loop_contents();
            continue;
        }

        if (!running) {
            // Start only between complete host cycles.
            if (!gpio_get(HOST_CS)) {
                tight_loop_contents();
                continue;
            }
            bus_start(&state);
            running = true;
        }

        if (pio_sm_is_rx_fifo_empty(bus_pio, bus_sm)) {
            tight_loop_contents();
            continue;
        }
        const uint32_t event = pio_sm_get(bus_pio, bus_sm);
        // MOV ISR, PINS is rotated by IN_BASE=8:
        // GP8 becomes bit 0; GP0..7 become bits 24..31.
        const bool data_register = (event & 1u) != 0;
        const uint8_t value = (uint8_t)(event >> 24);
        propeler_write(&state, &flash_spi, data_register, value);
        // A reset during SPI is handled before exposing a completed result.
        if (!gpio_get(RESET_N)) {
            continue;
        }
        // Only one write outstanding is supported. Never block the CPU on TX.
        // On compliant hosts the prior update has already been consumed at CS.
        if (!pio_sm_is_rx_fifo_empty(bus_pio, bus_sm)) {
            state.error = true;
            while (!pio_sm_is_rx_fifo_empty(bus_pio, bus_sm)) {
                (void)pio_sm_get(bus_pio, bus_sm);
            }
        }
        if (!pio_sm_is_tx_fifo_full(bus_pio, bus_sm)) {
            pio_sm_put(bus_pio, bus_sm, propeler_registers(&state));
        }
    }
}

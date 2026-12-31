#include "activity_led.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/structs/io_bank0.h"
#include "activity_pixel.pio.h"

enum {
    LED_PIN = 16,             // onboard RP2040-Zero WS2812
    LED_HOLD_US = 100000,
    LED_BOOT_US = 150000,
    LED_FRAME_GAP_US = 400
};

// Low-brightness GRB, left-aligned for a 24-bit PIO transfer.
static const uint32_t LED_OFF = 0;
static const uint32_t LED_GREEN = 0x20000000u;
static const uint32_t LED_BLUE = 0x00002000u;
static PIO const led_pio = pio1;
static uint led_sm;
static uint host_cs_pin;
static uint32_t displayed;
static uint32_t boot_at;
static uint32_t last_active_at;
static uint32_t last_frame_at;
static bool booting;
static bool activity;

void activity_led_init(uint cs_pin) {
    host_cs_pin = cs_pin;
    const uint offset = pio_add_program(led_pio, &activity_pixel_program);
    led_sm = pio_claim_unused_sm(led_pio, true);
    pio_sm_config c = activity_pixel_program_get_default_config(offset);
    sm_config_set_sideset_pins(&c, LED_PIN);
    sm_config_set_out_shift(&c, false, true, 24);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / 8000000.0f);
    pio_gpio_init(led_pio, LED_PIN);
    pio_sm_init(led_pio, led_sm, offset, &c);
    pio_sm_set_pins_with_mask(led_pio, led_sm, 0, 1u << LED_PIN);
    pio_sm_set_consecutive_pindirs(led_pio, led_sm, LED_PIN, 1, true);
    pio_sm_set_enabled(led_pio, led_sm, true);

    // Independent boot indication. No delays or interrupts on the bus CPU.
    boot_at = last_frame_at = time_us_32();
    booting = true;
    displayed = LED_BLUE;
    pio_sm_put(led_pio, led_sm, LED_BLUE);
    gpio_acknowledge_irq(host_cs_pin, GPIO_IRQ_EDGE_FALL);
}

void activity_led_poll(void) {
    // The raw GPIO interrupt register latches falling edges even if the CPU
    // IRQ is disabled. Observe short CS pulses that finish between CPU polls.
    const uint32_t mask = (uint32_t)GPIO_IRQ_EDGE_FALL << (4 * (host_cs_pin % 8));
    const bool edge = (io_bank0_hw->intr[host_cs_pin / 8] & mask) != 0;
    if (edge) {
        gpio_acknowledge_irq(host_cs_pin, GPIO_IRQ_EDGE_FALL);
    }
    const uint32_t now = time_us_32();
    if (edge || !gpio_get(host_cs_pin)) {
        activity = true;
        last_active_at = now;
    } else if (activity && (uint32_t)(now - last_active_at) >= LED_HOLD_US) {
        activity = false;
    }
    if (booting && (uint32_t)(now - boot_at) >= LED_BOOT_US) {
        booting = false;
    }

    const uint32_t wanted = activity ? LED_GREEN : (booting ? LED_BLUE : LED_OFF);
    // Allow time for the previous 30 us frame and WS2812 reset/latch interval.
    // Never block the CPU or disturb PIO0 host transactions.
    if (wanted != displayed &&
        (uint32_t)(now - last_frame_at) >= LED_FRAME_GAP_US &&
        !pio_sm_is_tx_fifo_full(led_pio, led_sm)) {
        pio_sm_put(led_pio, led_sm, wanted);
        displayed = wanted;
        last_frame_at = now;
    }
}

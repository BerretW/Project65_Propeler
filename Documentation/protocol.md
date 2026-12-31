# Propeler protocol 1 / firmware 0.2

The V1 card and V12 module share two mirrored registers selected by A0.
The motherboard GAL/decoder determines the base address (DEV1_CS on the card).
This release implements a raw, hardware-SPI bridge to the external W25Q64 (8 MiB SPI NOR).
It does not format the flash, implement LittleFS, or use the RP2040's own program flash.

| A0 | Read | Write |
|---|---|---|
| 0 | Status register | Command |
| 1 | Last response byte | SPI transmit byte |

## Status (read A0=0)

| Bits | Meaning |
|---|---|
| 7:4 | Protocol revision = 1 |
| 3 | Reserved (0) |
| 2 | Sticky command error; check only when BUSY=0 |
| 1 | BUSY: write accepted, completion pending |
| 0 | External flash selected, valid when BUSY=0 |

During BUSY, status is 0x12 and the data register is not valid.
The PIO marks BUSY at the end of each write cycle, independently of the CPU.
Poll until BUSY=0 after **every** command or data write. Only one outstanding
write is supported. Never issue another write while BUSY is set. Do not rely on
recovery from protocol violations; reset the module if necessary.
Reset state: STATUS=0x10, DATA=0xFF, flash deselected.

## Commands (write A0=0)

| Value | Operation |
|---|---|
| 0x00 | Deassert flash CS |
| 0x01 | Assert flash CS |
| 0x02 | Put firmware version (0x02) into DATA |
| 0x03 | Clear sticky error |
| Other | Set sticky error; no flash operation |

Writing DATA while flash is deselected sets ERROR and does not transmit.
Writing DATA while selected clocks one byte, saving the received byte in DATA.
SPI1, 1 MHz, mode 0, MSB first. Flash stays selected between byte transfers
until the deselect command. The W25Q64 is NOR flash, not byte-erasable EEPROM.
65C02 software handles WREN, erase-before-program, page boundaries and WIP
polling. Propeler BUSY indicates bridge completion, **not** flash WIP.
No erase/program is issued automatically, including at startup.

## Non-destructive smoke test

Let STATUS be the base and DATA=STATUS+1. Use wait_ready after each write:

```asm
wait_ready:
    lda STATUS
    and #$02
    bne wait_ready
    rts
```

1. Read STATUS: expect $10 after reset.
2. Write $02 to STATUS; wait_ready; read DATA: expect $02.
3. Write $01 to STATUS; wait_ready; write $9F to DATA; wait_ready.
4. Three times: write $FF to DATA, wait_ready, read DATA.
   Expected JEDEC ID for W25Q64FV is EF 40 17.
5. Write $00 to STATUS; wait_ready. STATUS should be $10.
   No persistent flash contents are modified by this test.

## Physical pins

| RP2040 GPIO | Signal |
|---|---|
| 0–7 | D0–D7 (bidirectional) |
| 8 | A0 |
| 9, 10 | PS/2 CLK, DATA (reserved, high impedance for now) |
| 11 | active-low MEM_R |
| 12 | active-low host CS |
| 13 | reserved (MEM_W not used) |
| 14 | external flash CS, active low |
| 15 | active-low IRQ (reserved, high impedance) |
| 26, 27, 28 | SPI1 SCK, MOSI, MISO |
| 29 | active-low RESET |

## Timing contract and hardware validation

The PIO services the host bus independently of SPI transfers; it cannot stall
the 65C02 because RDY is not wired. The asynchronous inputs retain the RP2040
input synchronizers. The external level translators must gate bus ownership:

- CS must qualify each individual bus cycle and deassert between cycles.
- CS low + MEM_R low = read; CS low + MEM_R high = write. MEM_R and A0
  must be stable before CS assertion and stay stable until CS deasserts.
- On reads PIO drives D0–D7 only for the selected cycle. On writes the
  data pins remain inputs; PIO samples the last active data before CS ends.
- The PIO releases output direction after detecting CS high. Host decode
  and translator direction/OE must allow that turnaround; no contention is allowed.
- RESET must be held low long enough for the CPU to see it, including a
  single in-flight 1 MHz SPI byte (allow at least 20 us). Reset discards pending
  writes, deselects flash and restores the register state; start up with CS high.

**Bench validation is required.** A 4 MHz host cycle may be too short depending
on actual CS width, translator delays and setup/hold; neither 4 MHz nor 8 MHz
is certified. Start at 1 MHz, test repeated reads/writes and check CS, MEM_R,
D0–D7 and data-direction turnaround on an oscilloscope/logic analyzer before
raising the clock. If CS is a raw address select (not cycle-qualified), GAL
logic must be corrected first: the firmware cannot infer individual writes
from an address select and gated MEM_R alone.

## Onboard diagnostic LED

The RP2040-Zero onboard RGB LED on GP16 briefly lights blue at boot (150 ms).
It turns green whenever host CS (GP12) goes low, regardless of whether the
bus PIO successfully decodes the transaction. Green stays on for at least
100 ms after the last activity so short bus cycles are visible. A steady
green LED means ongoing selection or repeated accesses, not necessarily
successful communication. PIO1 drives the LED independently of PIO0.

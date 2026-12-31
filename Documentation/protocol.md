# Experimental protocol 0.1
Two mirrored registers selected by A0. Card uses DEV1_CS; absolute address depends on motherboard decoding.

| Offset | Read | Write |
|---|---|---|
| 0 | Status: high nibble 1 (protocol revision), bit 0 SPI selected | 0 deselect, 1 select, 2 return firmware version (0x01) in data register |
| 1 | Last received SPI byte | Transfer SPI byte while selected |

Prototype uses polling and synchronous hardware SPI1 (1 MHz, mode 0), not PIO. SPI transfer takes more than one host bus cycle. Do not issue back-to-back transactions; use generous delays during bench testing. No validated timing, busy handshake, or protection against missed cycles yet. Do not use for production or connect to a live bus until level translator direction and enable timing are verified. No automatic erase or writes. Current V1 schematic connects W25Q64-compatible SPI NOR: CS GP14, SCK GP26, MISO GP28, MOSI GP27. This assumes the agreed PCB pin swap; the previously supplied schematic has these two pins reversed; IRQ5 GP15 remains high impedance. Raw SPI permits device-specific commands once hardware is confirmed.

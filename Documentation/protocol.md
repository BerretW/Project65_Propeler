# Experimental protocol 0.1
Two mirrored registers selected by A0. Card uses DEV1_CS; absolute address depends on motherboard decoding.

| Offset | Read | Write |
|---|---|---|
| 0 | Status: high nibble 1 (protocol revision), bit 0 SPI selected | 0 deselect, 1 select, 2 return firmware version (0x01) in data register |
| 1 | Last received SPI byte | Transfer SPI byte while selected |

Prototype uses polling and synchronous bit-banged SPI, not PIO. SPI transfer takes more than one host bus cycle. Do not issue back-to-back transactions; use generous delays during bench testing. No validated timing, busy handshake, or protection against missed cycles yet. Do not use for production or connect to a live bus until level translator direction and enable timing are verified. No automatic erase or writes. AT25 exact part number is unspecified; W25Q64 symbol is not wired in supplied schematic. Raw SPI permits device-specific commands once hardware is confirmed.

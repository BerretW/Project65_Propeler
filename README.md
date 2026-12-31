# Project65 Propeler

System I/O coprocessor for Project65, based on the RP2040-Zero.

## Hardware

- V1: custom Project65 ISA-8 expansion card (not IBM PC compatible).
- V12: planned motherboard integration.
- W25Q64 SPI NOR flash, 8 MiB.
- PS/2 keyboard with bidirectional level shifting.
- 5 V host bus with level translation and shared active-low IRQ.
- No SD card on Propeler; SD remains a separate peripheral.
- VIA 6522 remains available to applications.

## Firmware goals

PIO host interface, PS/2 keyboard input, hardware SPI flash access, LittleFS, and AppartusOS FLASH:/ VFS integration. The host protocol should remain identical across card and integrated versions.

## Status

Initial project skeleton. Original EAGLE hardware files, verified pin mapping, firmware, CI and hardware timing validation are pending. Not yet ready for use.

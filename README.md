# Project65 Propeler

System I/O coprocessor for Project65, using RP2040-Zero.

- V1: custom Project65 ISA-8 expansion card (not IBM PC compatible).
- V12: planned motherboard integration, using the same firmware.
- External W25Q64 SPI NOR flash (8 MiB), accessed through hardware SPI1.
- PS/2 keyboard and shared active-low IRQ are reserved for later firmware.
- No SD card on Propeler; SD remains a separate PicoVGA/PicoSD peripheral.
- VIA 6522 remains available to applications.

## Firmware 0.2

PIO host-bus interface with two registers, BUSY polling, firmware version,
sticky error, reset handling, and byte-oriented SPI transfers. MEM_W is not
required. See [the full register map, pinout and JEDEC test](Documentation/protocol.md).
LittleFS, FLASH:/ VFS integration and PS/2 input are future work.

## Build on Windows

From this repository root, run:

```bat
build.bat
```

Requires Pico SDK (default C:\pico-sdk-2.3.1), ARM GCC (default
C:\arm-none-eabi\bin when present), CMake, Ninja, Git, and Visual Studio C++
Build Tools for SDK host utilities. The script respects existing
PICO_SDK_PATH and PICO_TOOLCHAIN_PATH environment variables.

```bat
build.bat clean
```

The UF2 is written to `build\propeler.uf2`. Connect the RP2040-Zero
in BOOTSEL mode and copy the UF2 to RPI-RP2.

## Linux / CI

```sh
cmake -S Firmware -B build -G Ninja -DPICO_SDK_PATH=/path/to/pico-sdk -DPICO_BOARD=waveshare_rp2040_zero -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

CI builds the UF2 and runs the register-protocol tests.

## Hardware status

Initial SPI firmware for bench testing. The real bus timings and translator
turnaround still require physical validation. Do not assume 4 or 8 MHz is
supported until measured. Read the protocol timing contract before connecting
to the host. The hardware files are independent of this firmware update.

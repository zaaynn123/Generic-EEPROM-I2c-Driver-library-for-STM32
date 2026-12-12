# Generic I2C EEPROM driver for STM32

[![tests](https://github.com/zaaynn123/Generic-EEPROM-I2c-Driver-library-for-STM32/actions/workflows/tests.yml/badge.svg)](https://github.com/zaaynn123/Generic-EEPROM-I2c-Driver-library-for-STM32/actions/workflows/tests.yml)

A C driver for 24Cxx-family I2C EEPROMs (Microchip 24LC, ST M24C, Atmel AT24C and compatible parts) on STM32 microcontrollers, built on the STM32 HAL. It provides safe byte-level reads and writes, and divides the memory into **sections that work as persistent FIFOs**. Data written to a section is read back in order, and the FIFO state survives resets and power loss.

## Features

- Writes of any length, automatically split at page boundaries, so data is never wrapped and overwritten
- Waits for each internal write cycle by acknowledge polling, rather than a fixed 5 ms delay
- Write-control (WC) pin held low only while writing, and released even when an error occurs
- FIFO sections that accept records of any length and return them in order
- FIFO state stored in the EEPROM itself: rebuilt at start-up, and repaired if it is blank or corrupt
- Every call returns a status: I2C error, timeout, out of range, invalid argument, section full or section empty
- Chip size, page size, address width, bus, pin and section layout set in one configuration header, with compile-time checks on the layout
- Optional lock hooks for RTOS use
- Portable across STM32 families: includes `main.h` instead of a family-specific HAL header
- Host test suite with 11 tests against a simulated EEPROM, run on every push by GitHub Actions

## How it works

```
Application
    │
eepromCommandHandler    raw access and FIFO sections with stored state
    │
eepromProtocolHandler   page splitting, write-cycle polling, WC pin, range checks
    │
STM32 HAL (I2C, GPIO)
```

**Page writes.** An EEPROM writes one page (for example 32 bytes) at a time. If a single transfer runs past the end of a page, the chip wraps to the start of that page and overwrites it. The driver therefore splits every write into page-sized pieces. After each piece it polls the chip until it acknowledges again, which signals that the internal write cycle (up to 5 ms) has finished.

**Sections.** Each section begins with a 4-byte header holding its write and read offsets, followed by the data:

```
| write offset (2 B) | read offset (2 B) | data ...                          |
```

Writing appends a record at the write offset. Reading returns the oldest unread bytes from the read offset. When everything written has been read, both offsets go back to zero and the section is reused from its start. The header is saved after every operation, so after a reset `EepromInitCommand()` restores each FIFO exactly where it was. A blank chip reads as all `0xFF`; any header that cannot be valid is detected and reset to an empty section.

```
Inc/
  eeprom_config.h            all build-time settings
  eepromCommandHandler.h     application API (the only header you need)
  eepromProtocolHandler.h
Src/
  eepromCommandHandler.c
  eepromProtocolHandler.c
tests/                       host test suite with a simulated EEPROM
```

## Adding the driver to a project

1. **Configure I2C in STM32CubeMX** in standard (100 kHz) or fast (400 kHz) mode. The EEPROM needs pull-up resistors on SDA and SCL; 4.7 kΩ is typical.
2. **Configure the WC pin** (PA12 by default) as a GPIO output with initial level **high**, so the chip is write-protected from power-up. If WC is tied to ground on your board, skip this step.
3. **Copy the files.** Copy `Inc/*.h` into `Core/Inc` and `Src/*.c` into `Core/Src`.
4. **Check `eeprom_config.h`** against your chip's datasheet:

   | Chip | `EEPROM_SIZE` | `EEPROM_PAGE_SIZE` | `EEPROM_MEM_ADDRESS_SIZE` |
   |---|---|---|---|
   | 24C02 | 256 | 8 | `I2C_MEMADD_SIZE_8BIT` |
   | 24C32 (default) | 4096 | 32 | `I2C_MEMADD_SIZE_16BIT` |
   | 24C64 | 8192 | 32 | `I2C_MEMADD_SIZE_16BIT` |
   | 24C256 | 32768 | 64 | `I2C_MEMADD_SIZE_16BIT` |

   Also set `EEPROM_I2C_ADDRESS` to match the chip's A0 to A2 pins (default `0xAE`, all high).
5. **Call `EepromInitCommand()` once** at start-up, after the CubeMX `MX_GPIO_Init()` and `MX_I2Cx_Init()` calls.

## Usage

```c
#include "eepromCommandHandler.h"

EepromInitCommand();

/* Raw access: any address, any length */
uint8_t config[3] = {0x01, 0x20, 0x7F};
if (EepromWriteCommand(0x0400, config, sizeof config) != EEPROM_OK)
{
    /* handle the error */
}
EepromReadCommand(0x0400, config, sizeof config);

/* FIFO sections: store records now, read them back later, even after a reset */
uint8_t sample[6] = {0};
EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, sample, sizeof sample);

if (EepromSectionBytesStored(SECTION1) >= sizeof sample)
{
    EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, sample, sizeof sample);
}

EepromSectionClear(SECTION2); /* discard everything in section 2 */
```

| Status | Meaning |
|---|---|
| `EEPROM_OK` | Success |
| `EEPROM_ERROR_I2C` | The chip did not respond or a transfer failed |
| `EEPROM_ERROR_TIMEOUT` | The internal write cycle did not finish in time |
| `EEPROM_ERROR_RANGE` | Address and length run past the end of the chip |
| `EEPROM_ERROR_PARAM` | Invalid argument, such as a NULL buffer or unknown section |
| `EEPROM_ERROR_FULL` | The section has no room for this record |
| `EEPROM_ERROR_EMPTY` | The section holds less data than requested |

## Configuration

All settings are in `Inc/eeprom_config.h`. Each one can also be overridden with a compiler flag such as `-DEEPROM_SIZE=8192`.

| Setting | Default | Meaning |
|---|---|---|
| `EEPROM_I2C` | `hi2c1` | I2C handle |
| `EEPROM_I2C_ADDRESS` | `0xAE` | 8-bit device address |
| `EEPROM_SIZE` | `4096` | Capacity in bytes |
| `EEPROM_PAGE_SIZE` | `32` | Page size in bytes |
| `EEPROM_MEM_ADDRESS_SIZE` | 16-bit | Memory address width |
| `EEPROM_WC_PORT` / `EEPROM_WC_PIN` | `GPIOA`, `GPIO_PIN_12` | Write-control pin |
| `EEPROM_NO_WC_PIN` | not set | Define if WC is tied to ground |
| `EEPROM_I2C_TIMEOUT_MS` | `100` | Timeout of one I2C transfer |
| `EEPROM_WRITE_CYCLE_TIMEOUT_MS` | `10` | Longest wait for a write cycle |
| `SECTION1_START` / `SECTION1_SIZE` | `0` / `128` | Section 1 layout, header included |
| `SECTION2_START` / `SECTION2_SIZE` | `128` / `128` | Section 2 layout, header included |
| `EEPROM_LOCK()` / `EEPROM_UNLOCK()` | empty | Mutex hooks for RTOS use |

Sections that overlap or run past the end of the chip stop the build with an error.

## Testing

The `tests` folder builds the driver on a PC against a simulated 24C32. The simulation reproduces the behaviour that matters: page writes wrap inside the page, the chip does not acknowledge during its write cycle, and writes are refused while WC is high. The tests cover page splitting, range and parameter checks, missing and busy devices, write-cycle timeout, FIFOs with mixed record lengths, full and empty sections, recovery after a reset, and corrupt-header repair. They run with AddressSanitizer and UndefinedBehaviorSanitizer enabled.

```sh
make -C tests
```

## Limitations

- Sections are linear FIFOs, not ring buffers. Space is reclaimed only once a section has been read empty, so a section that is never fully drained eventually fills up.
- Every section operation also rewrites the 4-byte header. EEPROM cells typically last about one million writes, which is ample for logging settings or events. For very frequent writes, spread data across sections or batch records.
- Calls are blocking. A full-page write takes up to about 5 ms.
- Two sections are defined. Adding more means adding entries to the `Sections` table and the `SectionPortion` enum.

## Licence

Released under the [MIT Licence](LICENSE).

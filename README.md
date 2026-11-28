# JKBMS-STM32

A small C driver for reading status from a **JK BMS** (battery management system) over UART/RS485 on an STM32 (HAL).
It sends the status request, validates the reply frame, and parses it into a plain C struct.

🇹🇭 [อ่านภาษาไทย](README.th.md)

> **Status:** hobby project, tested only against one JK BMS using the V0 protocol on an STM32F746ZG (Nucleo-144). The V1 parser is untested on hardware. Read [Known limitations](#known-limitations) before relying on it. Read-only: it cannot change BMS settings.

## Files

| File | Purpose |
|------|---------|
| [Controllers/Battery/jkbms.h](Controllers/Battery/jkbms.h), [jkbms.c](Controllers/Battery/jkbms.c) | **The library.** Copy these two files. |
| [Controllers/Battery/jk_bms_485.h](Controllers/Battery/jk_bms_485.h), [.c](Controllers/Battery/jk_bms_485.c) | Old first version, kept for history. Don't use; it duplicates the type names in `jkbms.h`. |
| [Core/Src/main.c](Core/Src/main.c) | Working example (see the `USER CODE BEGIN 3` loop). |
| `JKBMS.ioc` | STM32CubeIDE project (STM32F746ZG, UART4 + USART3). |

Needs only `stm32xxxx_hal.h` (via `main.h`). It has no dynamic allocation and no other dependencies. For another STM32 family, change the HAL include in `main.h`.

## Protocol versions

| Enum | Request frame | Reply | Gives you |
|------|---------------|-------|-----------|
| `BMS_V0` | `4E 57 00 13 …` (21 bytes) | `4E 57 …`, 16-bit additive checksum at the end | cell voltages, temperatures, voltage, current, SOC, cycles, alarms, protection limits |
| `BMS_V1` | `DD A5 03 00 FF FD 77` (7 bytes) | `DD …`, ends with `0x77` | voltage, current, SOC, cycles, cell count, temperatures (no per-cell voltages, alarms or limits) |

V0 is the JK RS485 protocol (the example uses 115200 8N1). If you don't know which one your BMS speaks, try V0 first.

## Wiring

```
STM32 UARTx_TX ──► RS485 transceiver DI ─┐
STM32 UARTx_RX ◄── RS485 transceiver RO ─┤── A/B ── JK BMS RS485 port
                                         │
                                  GND ───┘ (common ground)
```

The library only calls `HAL_UART_Transmit`; it does **not** toggle a DE/RE pin. Use an auto-direction RS485 module, or control DE/RE yourself around the call.

## Usage

```c
#include "Battery/jkbms.h"

uint8_t rx[512];
struct jk_bms_battery_info bms;

/* in your loop */
JK_BMS_RequestStatus(&huart4, BMS_V0);

memset(rx, 0, sizeof rx);
HAL_UART_Receive(&huart4, rx, sizeof rx, 500);   /* timeout is normal: reply is shorter than 512 */

if (JK_BMS_CheckFrame(rx, sizeof rx, BMS_V0) &&
    JK_BMS_ParseStatusFrame(rx, BMS_V0, &bms)) {
    float volts = bms.battery_status.battery_voltage * 0.01f;
    float amps  = bms.battery_status.battery_current * 0.01f;   /* V0: + charge, − discharge */
    uint8_t soc = bms.battery_status.battery_soc;
    for (uint8_t i = 0; i < bms.cells_number; i++)
        printf("cell %d: %u mV\n", i + 1, bms.cells_voltage[i].cell_voltage);
}
```

Add `Controllers/Battery` to the include path (the example includes `"Battery/jkbms.h"`) and `jkbms.c` to the build.

## API

```c
void JK_BMS_RequestStatus(UART_HandleTypeDef *huart, bms_type type);
bool JK_BMS_CheckFrame(uint8_t *data, uint16_t frame_size, bms_type type);
bool JK_BMS_ParseStatusFrame(uint8_t *data, bms_type type, struct jk_bms_battery_info *out);
```

- `RequestStatus` – blocking transmit (1 s timeout).
- `CheckFrame` – V0: verifies the checksum. V1: verifies the length and the `0x77` terminator. Always call it before parsing; `ParseStatusFrame` does **not** validate and reads at fixed offsets.
- `ParseStatusFrame` – returns `false` only for NULL arguments.

### Output units (`struct jk_bms_battery_info`)

| Field | V0 | V1 |
|-------|----|----|
| `battery_status.battery_voltage` | 0.01 V | 0.01 V |
| `battery_status.battery_current` | 0.01 A, signed (+ charge) | whole amps, see limitations |
| `battery_status.battery_soc` | % | % |
| `*_temperature*` | °C | °C |
| `battery_status.battery_cycles` | count | count |
| `cells_number`, `cells_voltage[i].cell_voltage` | count, mV (max 24 cells) | cell count only |
| `battery_alarms` | raw `alarm_data` + one `bool` per bit | not filled |
| `battery_limits` | charge/discharge voltage 0.01 V, current 1 A | not filled |

Fields a frame doesn't carry are left untouched, so zero the struct first if that matters.

## Known limitations

- **Receive is a blocking 512-byte read.** `HAL_UART_Receive(…, 512, 500)` always waits the full timeout because the reply is shorter. It works, but costs ~500 ms per poll. Idle-line DMA reception would be better. Not implemented.
- **`frame_size` is the buffer size in the example**, not the received length. `CheckFrame` only uses it as an upper bound; the real length comes from the frame header.
- **V1 current is parsed unsigned and divided by 10** (integer), so discharge current and sub-amp values will be wrong. The V1 path has not been tested on hardware.
- **V1 temperatures** use integer Kelvin×10 → °C, so they truncate (no decimals).
- **V1 temperature mapping** assigns the first reading to `power_tube_temperature`, which may not match the real sensor on your BMS.
- Alarm bit names (`a_protection_309_1/2`) come from the original protocol notes; verify against your BMS.
- Not interrupt-safe or thread-safe: the parser writes straight into your struct.

## Build the example

Open `JKBMS.ioc` / the project in STM32CubeIDE and build. `printf` goes to USART3 at 921600 baud.

## License

No license file has been added yet. Until one is, others have no explicit permission to reuse the code.

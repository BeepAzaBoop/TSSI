# TSSI Firmware

Firmware for PCB 2 of our Tractive System Status Indicator, the little red/green light the FSAE rules (EV.5.11.5) make us put on the car.


- **Chip:** STM32F407 (HAL, CubeMX, CMake)
- **Inputs:** `BMS_FAULT` and `IMD_FAULT`. Low = something's wrong, high = all good.
- **Outputs:** CAN messages (a heartbeat and fault events)
- **Fault pins fire interrupts.** If either wire changes, the interrupt handler writes down which faults are active plus a timestamp, and gets out fast. No heavy stuff in there.
- **Main loop** (`TSSI_Poll`) just keeps going: sends any saved fault events, sends the heartbeat, answers requests, pets the watchdog.
- **Watchdog.** If the main loop ever freezes, the chip resets itself after ~2 seconds.

## Fault flags

One bit per device. 1 means that thing is faulted.

| Bit | Name | Meaning |
|---|---|---|
| 0 | `TSSI_FAULT_BMS` | BMS faulted |
| 1 | `TSSI_FAULT_IMD` | IMD faulted |

So `0` = all good, `1` = BMS, `2` = IMD, `3` = both.

## Error flags

| Bit | What happened |
|---|---|
| 0 | CAN send failed |
| 1 | Fault buffer filled up, events got dropped |
| 2 | CAN error warning |
| 3 | CAN error passive |
| 4 | CAN bus-off |

## CAN messages

11-bit IDs, 500 kbit/s, multi-byte numbers are little-endian.

| ID | Name | Who sends | When |
|---|---|---|---|
| `0x600` | Heartbeat | us | every 200 ms, or when asked |
| `0x601` | Fault event | us | every time a fault changes |
| `0x602` | Request | the other device | send it with no data and we reply with a heartbeat |

**Heartbeat (`0x600`)**

| Byte | What's in it |
|---|---|
| 0 | fault flags |
| 1 | error flags |
| 2 | counter, goes 0-8 then wraps (if it stops changing, we're dead) |
| 3 | unused |
| 4-7 | uptime in ms |

**Fault event (`0x601`)**

| Byte | What's in it |
|---|---|
| 0 | fault flags when it happened |
| 1 | error flags |
| 2-3 | unused |
| 4-7 | timestamp in ms since boot |


## Building

You need `arm-none-eabi-gcc`, CMake and Ninja.

```
cmake --preset Debug
cmake --build build/Debug
```

Gives you `build/Debug/TSSI.elf`. Flash it with ST-Link / OpenOCD / whatever you use.

BMS, IMD AND CAN PINS ARE CONFIGURABLE
Currently in loopback mode, switch to CAN_MODE_NORMAL before use.

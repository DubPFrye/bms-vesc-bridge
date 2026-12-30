# JBD / LLT UART protocol

Primary source: **JBD General Protocol V4**, shipped in the syssi ESPHome driver repo:
https://github.com/syssi/esphome-jbd-bms/raw/main/docs/Jiabaida.communication.protocol.pdf
Cross-checked against https://github.com/syssi/esphome-jbd-bms/blob/main/components/jbd_bms/jbd_bms.cpp

## Physical layer

- 9600 baud, 8N1 ("or other customized rate"; no model at another UART rate was found).
- No wake-up requirement or minimum polling interval is documented.

## Connector (first-party datasheets)

From the "Signal port definition" sections of the SP22S003, AP21S002 and SP24S004 datasheets
(links in [jbd-llt-bms-models.csv](jbd-llt-bms-models.csv)):

| Pin | Signal | Connect to Blue Pill |
|---|---|---|
| 1 | GND (= pack B−) | G |
| 2 | RXD (into the BMS) | PA9 (USART1 TX) |
| 3 | TXD (out of the BMS) | PA10 (USART1 RX) |
| 4 | VDD, 11–15 V (SP24S004) | **do not connect** |

- Connector: **HY2.0-4P** (2.0 mm pitch; syssi calls it "JST PA 2.0 mm").
- Non-isolated: "The ground wire of J2-UART is B−, which is a non-isolated UART port" (SP22S003 datasheet).
- Logic level: data pins reported at ~3 V (forum, unverified). Treat as 3.3 V logic and measure.
- Find pin 1 on your board's silkscreen; don't trust wire colors.

## Frames

Request: `DD A5 <cmd> 00 <chk_hi> <chk_lo> 77` → `DD A5 03 00 FF FD 77`, `DD A5 04 00 FF FC 77`, `DD A5 05 00 FF FB 77`

Response: `DD <cmd> <status> <len> <data…> <chk_hi> <chk_lo> 77` (status 0x00 OK, 0x80 error)

Checksum = `0x10000 − sum(bytes from index 2 through the end of the data)`: status/register, length and data.
The `DD` start byte and byte 1 (`A5` / command echo) are excluded.

## 0x03 basic info (offsets within the data payload; frame index = offset + 4)

| Offset | Size | Field | Unit |
|---|---|---|---|
| 0 | 2 | Total voltage | 10 mV |
| 2 | 2 | Current (signed, **charge positive**) | 10 mA |
| 4 | 2 | Remaining capacity | 10 mAh |
| 6 | 2 | Nominal capacity | 10 mAh |
| 8 | 2 | Cycles | |
| 10 | 2 | Production date | bits 15–9 year−2000, 8–5 month, 4–0 day |
| 12 | 2 | Balance status, cells 1–16 | bitmask |
| 14 | 2 | Balance status, cells 17–32 | bitmask |
| 16 | 2 | Protection status | bits below |
| 18 | 1 | Software version | 0x10 = 1.0 |
| 19 | 1 | RSOC | % |
| 20 | 1 | FET control | bit0 charge, bit1 discharge |
| 21 | 1 | Cell count | |
| 22 | 1 | NTC count N | |
| 23 | 2N | NTC temperatures | 0.1 K (2731 = 0 °C) |

Protection bits: 0 cell OV, 1 cell UV, 2 pack OV, 3 pack UV, 4 charge OT, 5 charge UT, 6 discharge OT,
7 discharge UT, 8 charge OC, 9 discharge OC, 10 short circuit, 11 front-end IC error, 12 software MOS lock.

Data length varies (23 + 2N); parse with the length byte.

## 0x04 cell voltages

Data length = 2 × cells; each cell is big-endian uint16 in mV.

## Other commands

- 0x05: hardware/model string (ASCII).
- 0xE1 (write, `DD 5A E1 02 00 XX CHK 77`): software MOS control. XX = 0 release, 1 charge off,
  2 discharge off, 3 both off.

## Differences between models

- SP-series and other classic boards: V4 protocol at 9600.
- UP-series: also a Modbus-like protocol (function 0x78 read / 0x79 write); answers the classic protocol
  with some data missing (https://github.com/R-j-walker/jbd-up-bms-nodered).
- Bluetooth module: carries the same `DD … 77` frames (batmon-ha README); newer firmware may need a BLE PIN.

## Bugs this found in `firmware/VESC2LLT/Core/Src/main.c` (`LLT_GetData`)

| Field | Firmware reads | Should read |
|---|---|---|
| FET status | `buf[22]` (software version) | `buf[24]` |
| Cell count | `buf[23]` (RSOC) | `buf[25]` |
| NTC count | `buf[24]` | `buf[26]` |
| NTC temps start | `buf[25]` | `buf[27]` |
| SoC | computed from capacity | `buf[23]` |

Also: handle status 0x80; verify response checksums; current sign is charge-positive.

All fixed in `main.c` (`LLT_Transact` / `LLT_GetData`).

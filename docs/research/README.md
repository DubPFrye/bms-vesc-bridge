# Research notes

Collected 2026-11-09 by web research. Every fact links to its source. "Unverified" means the source
was a search snippet or forum summary, not the page or datasheet itself.

| File | Contents |
|---|---|
| [jbd-llt-bms-models.csv](jbd-llt-bms-models.csv) | Model database: one row per BMS, sortable in a spreadsheet |
| [jbd-llt-bms-models.md](jbd-llt-bms-models.md) | Readable version, naming scheme, gaps |
| [jbd-uart-protocol.md](jbd-uart-protocol.md) | UART protocol, baud rate, connector pinout, differences between models |
| [vesc-bms-can.md](vesc-bms-can.md) | VESC BMS CAN packet IDs and payloads, and what the firmware must change |
| [flipsky-fsesc67-pro.md](flipsky-fsesc67-pro.md) | Flipsky Mini FSESC6.7 PRO: pinout, firmware, 5V budget |

## Answer to "do they all use the same protocol, baud rate and pinout?"

- **Protocol:** yes for the classic SP / AP / DP / CP / ZP smart boards: the JBD "General Protocol V4"
  (`DD A5 … 77` frames). The newer **UP-series** (ESS rack boards) also has its own Modbus-like
  protocol and only partly answers the classic one.
- **Baud rate:** 9600 8N1 is the documented default everywhere. The protocol PDF allows "other customized
  rate", but no model at another UART rate was found. (UP-series RS485 port 2 reportedly runs 19200.)
- **Pinout:** the three first-party datasheets that show the UART port (SP22S003, AP21S002, SP24S004) all
  agree: **HY2.0-4P connector (2.0 mm), pin 1 GND (= B−), pin 2 RXD (into BMS), pin 3 TXD (out of BMS),
  pin 4 VDD 11–15 V.** Smaller boards (SP15S020 mini, SP14S004, SP17S005) weren't confirmed from a datasheet.
  Always find pin 1 on your board and measure before connecting.
- **The UART port is not isolated.** Its ground is the pack's B−. Never connect pin 4 (VDD) to the
  Blue Pill.

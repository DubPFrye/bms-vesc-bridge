# Flipsky Mini FSESC6.7 PRO

flipsky.net and the manuals.plus mirrors blocked automated access, so the connector pinout comes from
Flipsky's own wiring diagram supplied by the builder (not stored here; it's Flipsky's image).

## Connectors (Flipsky wiring diagram)

| # | Connector | Pins in order |
|---|---|---|
| 1 | CAN (4-pin) | − (GND), CAL, CAH, 5V |
| 2 | SENSE (6-pin) | −, H3, H2, H1, TMP, 5V |
| 3 | COMM (8-pin) | ADC3, ADC2, TX/SCL, RX/SDA, ADC1, GND, 3.3V, 5V |
| 4 | SWD (5-pin) | 3.3V, SWCLK, GND, SWDIO, NRST |
| 5 | USB | |

Connector type/pitch: not found (sibling Mini V6 MK5 uses JST GH 1.25 or PH 2.0, per
https://wattworks.bike/components/flipsky-mini-v6-mk5).

## Facts found

- Specs: 14–60 V, 70 A continuous / 200 A burst; USB, CAN, UART, SPI, I²C; **BEC 5V @ 1A** total
  (https://flipskycn.en.made-in-china.com/product/nYFRZmAxucVQ/China-Flipsky-70A-12s-Mini-ESC-6-7-PRO-Controller-Based-on-Vesc6-Drive.html,
  https://forum.esk8.news/t/new-flipsky-fsesc-6-7-70a/59873?page=2). Per-connector limit not found.
  A Blue Pill + SN65HVD230 draws well under 100 mA.
- Hardware "VESC 6.4", firmware name "60", **ships with firmware 5.2**
  (https://flipsky.net/blogs/vesc-tool/difference-among-flipsky-mini-v6-7-pro-and-mini-v6-mk5).
  Flipsky warns that upgrading 5.2-shipped units may damage them
  (https://flipsky.net/blogs/vesc-tool/tips-for-compatible-fsesc-and-vesc_tool-version).
- CAN termination: not documented. VESC reference design reportedly uses 220 Ω per node
  (https://vesc-project.com/comment/10067). **Measure CANH–CANL resistance with the VESC unpowered.**
- CAN transceiver part: not found. No known CAN issues; one user ran a 6.7 + TB6 on CAN for ~250 miles.

## To check on the bench

1. Firmware version and hardware name in VESC Tool.
2. CANH–CANL resistance, unpowered (≈220 Ω or ≈120 Ω tells you what's fitted).
3. That firmware 5.2's `bms.c` matches the 6.x packet layout in [vesc-bms-can.md](vesc-bms-can.md).

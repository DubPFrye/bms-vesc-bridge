# JBD / LLT smart BMS models

LLT Power Electronics (lithiumbatterypcb.com) and JBD / Jiabaida are the same product family; LLT's own store
uses different SKUs from JBD's part numbers, and no mapping between the two was found.
Full data with every field and source: [jbd-llt-bms-models.csv](jbd-llt-bms-models.csv). Prices seen 2026-11-09.

## Most relevant for an e-bike bridge (10S–17S, small board, UART)

| Model | Series | Current | Size (mm) | UART | Price | Evidence |
|---|---|---|---|---|---|---|
| JBD SP15S020 "mini" | 7–14S | 30 A (90 A 1 s) | 63×52×12 | yes | ~$15 (2024, forum) | forum snippet, unverified |
| JBD SP14S004 | 7/10–14S | 20–50 A | not found | yes | not found | forum + reseller |
| JBD SP17S005 | 10–17S | 40–100 A | 102×65×12 (snippet) | unconfirmed | ₹2,000 (80 A) | reseller |
| LLT DH17S001 | 7–17S | 30–100 A | 108×65×12 | isolated UART + RS485 | $32.60–41.50 | LLT store |
| JBD SP22S003 | 6–22S | 40–100 A | 130×65×10 | non-isolated, std | ₹2,990 (100 A) | **datasheet** |
| LLT DB24SA03 | 7–24S | 40–150 A | 128×70×15 / 170×70×20 | not stated | $41.80–52.40 | LLT store |

## All models found

| Brand | Model | Series | Current (A) | Size (mm) | NTC | UART / RS485 / CAN / BT | Price |
|---|---|---|---|---|---|---|---|
| JBD | SP22S003 A/B | 6–22 | 40–100 | 130×65×10 | 3 | UART std / – / – / module | ₹2,990 |
| JBD | AP21S002 | 7–21 | 200 (300) | 200×114.5×51 | 5 | std / opt / opt / opt | – |
| JBD | SP24S004 V1.3 | 8–24 | 40–200 | 170×100×12 | 5 | yes / yes / yes / yes | ₹3,775 |
| JBD | SP24S007 | 8–24 | 40–150 | – | 4? | – / – / yes / yes | – |
| JBD | UP16S010 | 16 (LFP) | 200 | 300×100×38 | 6 | std / yes / yes / no | – |
| JBD | UP16S015 | 8–16 (LFP) | 150–200 | – | – | – / yes / yes / – | ₹7,000 |
| JBD | SP17S005 | 10–17 | 40–100 | 102×65×12* | – | ? / – / – / built-in* | ₹2,000 |
| JBD | SP14S004 | 7/10–14 | 20–50 | – | – | yes / – / – / app | – |
| JBD | SP15S020 mini | 7–14 | 30 | 63×52×12* | – | yes / – / no / yes | ~$15* |
| JBD | SP04S020 | 4 (LFP) | 100–120 | – | – | yes / yes* / ? / yes | $105* |
| JBD | SP10S009 | 8 (LFP) | 100 | – | – | – | – |
| JBD | CP04S024 | 4 (LFP) | 100–150 | ~95×65×15* | – | yes* / – / – / yes* | – |
| JBD | ZP04S014 / S016 | 4 (LFP) | 50–200 | – | – | – | – |
| JBD | ZP10S036 | 8 (LFP) | 60–200 | ~135×65×15* | yes* | – | ₹999* |
| JBD | DP04S014 | 3–4 (LFP) | 100 | – | – | – | – |
| JBD | SP04S034 | 4 (LFP) | 200 | – | – | – / yes / – / opt | – |
| LLT | DH17S001 | 7–17 | 30–100 | 108×65×12 | – | isolated / isolated / no / module | $32.60–41.50 |
| LLT | DB24SA03 | 7–24 | 40–150 | 128×70×15 – 170×70×20 | 3 | – / – / – / yes | $41.80–52.40 |
| LLT | SP24S001 | 8–24 | 60–200 | 170×100×18 | 5 | yes / yes / yes / via UART | $55.20–79.20 |
| LLT | SP5SV0002-LLT-1 | 3–4 | 40–120 | 138×102×10–17 | – | yes / opt / – / yes | $7.20–63.10 |

\* search snippet or forum post, not verified on the page. ₹ = Indian rupees (aajjo.com reseller); USD
prices for JBD part numbers were mostly not found because Amazon, AliExpress and jbdbms.com blocked automated access.

## Naming scheme (inferred, not an official decoder)

- **Prefix:** SP = JBD's main "software" smart family (UART + Bluetooth). AP = large high-current boards
  (relay, optional RS485/CAN/LCD). UP = LFP energy-storage boards with RS485 + CAN and an extra protocol.
  ZP / CP / DP = small 3–8S LFP boards; meaning not found.
- **Number before S:** maximum series count of the board family (SP22S003 → up to 22S). The actual count is
  configured in the app.
- **Three digits after S:** design/revision number, not current. The same part number is sold in several
  current ratings (SP24S004 at 40–200 A).

## Gaps

- USD prices for most JBD part numbers; dimensions and NTC counts for the small boards.
- Source disagreements: SP04S020 100 vs 120 A; SP17S005 40 vs 50–100 A; UP16S015 150 vs 200 A;
  SP22S003 NTC count; LLT SP5SV0002 current and size.
- Only SP22S003, AP21S002, SP24S004 and UP16S010 are backed by first-party datasheets.

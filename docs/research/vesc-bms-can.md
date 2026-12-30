# VESC BMS CAN protocol

Sources (master branch, read 2026-11-09; pin a release tag before relying on exact values):
- https://github.com/vedderb/bldc/blob/master/datatypes.h
- https://github.com/vedderb/bldc/blob/master/bms.c
- https://github.com/vedderb/bldc/blob/master/comm/comm_can.c
- https://github.com/vedderb/bldc/blob/master/util/buffer.c
- https://github.com/vedderb/vesc_bms_fw/blob/master/comm_can.c (the real VESC BMS, i.e. the sender)

## Extended ID

`eid = (packet_id << 8) | sender_controller_id` (29-bit extended frame). The low byte is the BMS's own ID.

## Packets

| Packet | ID | Payload (big-endian) |
|---|---|---|
| BMS_V_TOT | 38 | f32auto v_tot, f32auto v_charge |
| BMS_I | 39 | f32auto i_in, f32auto i_in_ic |
| BMS_AH_WH | 40 | f32auto ah_cnt, f32auto wh_cnt |
| BMS_V_CELL | 41 | u8 start index, u8 total cells, up to 3 × int16 mV |
| BMS_BAL | 42 | u8 cell count, then 7-byte balance bitmask (MSB first) |
| BMS_TEMPS | 43 | u8 start index, u8 total temps, up to 3 × int16 (0.01 °C) |
| BMS_HUM | 44 | int16 temp (0.01), int16 hum (0.01), int16 temp_ic (0.01), [int16 pressure (0.1)] |
| BMS_SOC_SOH_TEMP_STAT | 45 | int16 v_cell_min (mV), int16 v_cell_max (mV), u8 SoC×255, u8 SoH×255, i8 t_cell_max °C, u8 flags (bit0 charging, bit1 balancing, bit2 charge allowed, bit3 charge ok) |
| BMS_AH_WH_CHG_TOTAL | 53 | f32auto ah, f32auto wh |
| BMS_AH_WH_DIS_TOTAL | 54 | f32auto ah, f32auto wh |
| PING / PONG | 17 / 18 | optional; real BMS answers PING with PONG (`controller_id`, `HW_TYPE_VESC_BMS`) |

"float16" here means `int16 = value × scale`, not IEEE half precision. `f32auto` is VESC's
`buffer_append_float32_auto`, which gives the same bits as IEEE-754 float32 for normal numbers
(exponent `e + 126` from `frexpf` equals the IEEE biased exponent). Copy the VESC function anyway.

Cells and temperatures must arrive as a contiguous sequence starting at index 0 every cycle.

## How the VESC uses it

- Only when **App Settings → BMS → type = VESC**.
- First BMS heard claims the slot; others are ignored until it's silent.
- `limit_mode` bits: 0 temperature, 1 SoC, 2 cell Vmin, 3 cell Vmax (regen). Each ramps current
  linearly from `*_limit_start` to zero at `*_limit_end`; the tightest limit wins.
- **Timeout: `MAX_CAN_AGE_SEC = 2.0`.** After 2 s with no BMS frames, the limits are **released**, not held.
  The bridge failing therefore removes cell-level protection — the guide must say this.
- Default CAN rate 500 kbit/s. No handshake needed; send all frames at ~10 Hz.

## What `main.c` must change

Done in `main.c`: items 1–5 (sends every 200 ms, sender ID `BRIDGE_CAN_ID` = 10). Item 6 (PING/PONG) is not
implemented: answering as a VESC BMS would make VESC Tool try commands the bridge can't answer.

1. Packet IDs: 0x370–0x376 → 38–45 (+53/54 optional).
2. Low byte of the ID: the bridge's own controller ID (not the VESC's).
3. BMS_TEMPS: add the start-index and count bytes; 3 values per frame.
4. BMS_BAL: u8 cell count + 7-byte bitmask (can now use the JBD balance bits).
5. Send at ~10 Hz instead of every 500 ms of UART polling, or at least well inside 2 s.
6. Optional: answer PING with PONG so VESC Tool's CAN scan lists the bridge.

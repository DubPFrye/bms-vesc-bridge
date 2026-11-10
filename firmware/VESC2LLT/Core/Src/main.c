/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : LLT BMS to VESC CAN Bridge
  ******************************************************************************
  * @attention
  *
  * Generated init code: Copyright (c) 2026 STMicroelectronics.
  * Bridge application code: GPL-3.0, see LICENSE in the repository root.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

#define MAX_CELLS  32   /* JBD balance bitmask covers 32 cells */
#define MAX_TEMPS  8

/* Values parsed from the JBD/LLT BMS UART responses (commands 0x03 and 0x04). */
typedef struct {
    float    pack_voltage;        /* V */
    float    pack_current;        /* A, JBD sign convention: positive = charging */
    float    remaining_capacity;  /* Ah */
    float    nominal_capacity;    /* Ah */
    uint8_t  soc_percent;         /* 0-100, RSOC reported by the BMS */
    uint8_t  num_cells;
    uint8_t  num_temps;
    uint16_t cell_mv[MAX_CELLS];
    int16_t  temps_dc[MAX_TEMPS]; /* tenths of a degree C */
    uint32_t balance_bits;        /* bit n = cell n+1 balancing */
    uint16_t protection_status;   /* LLT_PROT_* bits */
    uint8_t  fet_status;          /* LLT_FET_* bits */
} LLT_BMS_Data_t;

/* LED status codes: number of short flashes every 2 seconds. */
typedef enum {
    STATUS_OK        = 1,  /* BMS answering, CAN frames acknowledged */
    STATUS_NO_BMS    = 2,  /* no valid reply from the BMS over UART */
    STATUS_CAN_ERROR = 3,  /* CAN frames not acknowledged (VESC off, wiring, termination) */
} Bridge_Status_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* Uncomment to enable CAN test mode — sends synthetic BMS data instead of real LLT data.
   Comment out this line to revert to real BMS operation. */
#define CAN_TEST_MODE

/* CAN ID this bridge uses as the sender (low byte of every extended ID).
   Must not match any VESC's controller ID on the bus. */
#define BRIDGE_CAN_ID           10

/* LLT / JBD UART protocol (JBD General Protocol V4, docs/research/jbd-uart-protocol.md) */
#define LLT_START_BYTE          0xDD
#define LLT_END_BYTE            0x77
#define LLT_READ_CMD            0xA5
#define LLT_CMD_BASIC_INFO      0x03
#define LLT_CMD_CELL_VOLTAGES   0x04
#define LLT_BASIC_INFO_MIN_LEN  23      /* fixed part of the 0x03 payload, before the NTCs */
#define LLT_MAX_RESPONSE_LEN    128
#define LLT_UART_TIMEOUT_MS     200

/* VESC BMS CAN packet IDs (vedderb/bldc datatypes.h, CAN_PACKET_ID_T) */
#define VESC_CAN_BMS_V_TOT              38
#define VESC_CAN_BMS_I                  39
#define VESC_CAN_BMS_AH_WH              40
#define VESC_CAN_BMS_V_CELL             41
#define VESC_CAN_BMS_BAL                42
#define VESC_CAN_BMS_TEMPS              43
#define VESC_CAN_BMS_SOC_SOH_TEMP_STAT  45

/* LLT protection status bits */
#define LLT_PROT_CELL_OV        (1 << 0)
#define LLT_PROT_CELL_UV        (1 << 1)
#define LLT_PROT_PACK_OV        (1 << 2)
#define LLT_PROT_PACK_UV        (1 << 3)
#define LLT_PROT_CHG_OT         (1 << 4)
#define LLT_PROT_CHG_UT         (1 << 5)
#define LLT_PROT_DIS_OT         (1 << 6)
#define LLT_PROT_DIS_UT         (1 << 7)
#define LLT_PROT_CHG_OC         (1 << 8)
#define LLT_PROT_DIS_OC         (1 << 9)
#define LLT_PROT_SHORT          (1 << 10)
#define LLT_PROT_CHARGE_BLOCK   (LLT_PROT_CELL_OV | LLT_PROT_PACK_OV | LLT_PROT_CHG_OT | \
                                 LLT_PROT_CHG_UT | LLT_PROT_CHG_OC | LLT_PROT_SHORT)

/* LLT FET status bits */
#define LLT_FET_CHG             (1 << 0)
#define LLT_FET_DIS             (1 << 1)

/* Timing. The VESC drops BMS limits 2 s after the last frame (MAX_CAN_AGE_SEC),
   so frames go out every 200 ms, and stop if the BMS data is older than 1.5 s. */
#define CAN_SEND_PERIOD_MS      200
#define BMS_DATA_MAX_AGE_MS     1500

/* Status LED on PC13 (Blue Pill: active low) */
#define LED_ON()                HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET)
#define LED_OFF()               HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET)

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
CAN_HandleTypeDef hcan;
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */

static LLT_BMS_Data_t  bms_data;
static uint8_t         uart_rx_buf[LLT_MAX_RESPONSE_LEN];
static Bridge_Status_t bridge_status = STATUS_NO_BMS;

/* Counters to watch in the debugger */
static uint32_t bms_ok_count     = 0;
static uint32_t bms_err_count    = 0;
static uint32_t can_tx_ok_count  = 0;
static uint32_t can_tx_err_count = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_USART1_UART_Init(void);

/* USER CODE BEGIN PFP */

static HAL_StatusTypeDef LLT_GetData(LLT_BMS_Data_t *bms);
static HAL_StatusTypeDef LLT_Transact(uint8_t cmd, uint8_t *data_len);
static HAL_StatusTypeDef VESC_SendCANMessages(const LLT_BMS_Data_t *bms);
static HAL_StatusTypeDef CAN_SendFrame(uint8_t packet_id, const uint8_t *data, uint8_t len);
static int               CAN_BusHealthy(void);
static void              LED_Update(void);
static void              LED_FatalBlink(uint8_t flashes);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ---- Byte packing helpers (big-endian, as VESC's buffer.c) ---- */

static void put_u16(uint8_t *buf, uint16_t v)
{
    buf[0] = (uint8_t)(v >> 8);
    buf[1] = (uint8_t)v;
}

/* int16 = round(value * scale), clamped. VESC calls this "float16". */
static void put_f16(uint8_t *buf, float value, float scale)
{
    float x = value * scale;
    x += (x >= 0.0f) ? 0.5f : -0.5f;
    if (x >  32767.0f) x =  32767.0f;
    if (x < -32768.0f) x = -32768.0f;
    put_u16(buf, (uint16_t)(int16_t)x);
}

/* VESC buffer_append_float32_auto: identical to IEEE-754 float32 for normal numbers.
   Subnormals, NaN and infinity are sent as 0, which VESC would do (or should). */
static void put_f32(uint8_t *buf, float value)
{
    if (!(value == value) || value > 3.0e38f || value < -3.0e38f ||
        (value < 1.5e-38f && value > -1.5e-38f)) {
        value = 0.0f;
    }
    uint32_t u;
    memcpy(&u, &value, 4);
    buf[0] = (uint8_t)(u >> 24);
    buf[1] = (uint8_t)(u >> 16);
    buf[2] = (uint8_t)(u >> 8);
    buf[3] = (uint8_t)u;
}

static uint16_t get_u16(const uint8_t *buf)
{
    return (uint16_t)((buf[0] << 8) | buf[1]);
}

/* ---- Status LED ----
 * Normal running: N short flashes every 2 s, N = bridge_status.
 * Fast continuous blink (LED_FatalBlink): CAN peripheral failed to start; firmware halted. */
static void LED_Update(void)
{
    uint32_t slot = (HAL_GetTick() % 2000) / 150;   /* 150 ms slots */
    if (slot < 2u * (uint32_t)bridge_status && (slot % 2) == 0) {
        LED_ON();
    } else {
        LED_OFF();
    }
}

/* Busy-wait blink pattern that works with interrupts disabled (from Error_Handler too). */
static void LED_FatalBlink(uint8_t flashes)
{
    __disable_irq();
    for (;;) {
        for (uint8_t i = 0; i < flashes; i++) {
            LED_ON();
            for (volatile uint32_t d = 0; d < 400000; d++) { }
            LED_OFF();
            for (volatile uint32_t d = 0; d < 400000; d++) { }
        }
        for (volatile uint32_t d = 0; d < 3000000; d++) { }
    }
}

#ifdef CAN_TEST_MODE
/**
  * @brief  Generate synthetic BMS data for CAN bus testing.
  *         Values slowly change each call to produce visible movement
  *         in the VESC Tool BMS screen.
  */
static void LLT_GetTestData(LLT_BMS_Data_t *bms)
{
    static uint32_t tick = 0;
    tick++;

    /* Triangle wave 0..1..0 over 80 calls (~16 s at 200 ms) */
    float sweep = (float)(tick % 40) / 40.0f;
    if ((tick % 80) >= 40) sweep = 1.0f - sweep;

    bms->pack_voltage       = 42.0f + sweep * 12.6f;           /* 42.0 - 54.6 V (13S) */
    bms->nominal_capacity   = 17.5f;
    bms->remaining_capacity = 2.0f + sweep * 15.5f;
    bms->soc_percent        = (uint8_t)(sweep * 100.0f);

    /* Alternate between discharge and charge (JBD sign: positive = charging) */
    bms->pack_current = ((tick % 50) < 25) ? -3.5f : 2.0f;

    bms->num_cells = 13;
    float cell_base_mv = (bms->pack_voltage / 13.0f) * 1000.0f;
    for (uint8_t i = 0; i < 13; i++) {
        int16_t offset = (int16_t)((i % 3) - 1) * 5;           /* -5, 0, +5 mV pattern */
        bms->cell_mv[i] = (uint16_t)(cell_base_mv + offset);
    }
    bms->balance_bits = (sweep > 0.9f) ? 0x0444 : 0;            /* cells 3, 7, 11 near full */

    bms->num_temps   = 2;
    int16_t temp_base = (int16_t)(250 + sweep * 100);           /* 25.0 - 35.0 deg C */
    bms->temps_dc[0] = temp_base;
    bms->temps_dc[1] = temp_base + 5;

    bms->protection_status = 0x0000;
    bms->fet_status        = LLT_FET_CHG | LLT_FET_DIS;
}
#endif /* CAN_TEST_MODE */

/**
  * @brief  Send one JBD read request and receive the complete, validated reply into uart_rx_buf.
  * @param  cmd       register to read (0x03, 0x04, ...)
  * @param  data_len  out: payload length; payload starts at uart_rx_buf[4]
  */
static HAL_StatusTypeDef LLT_Transact(uint8_t cmd, uint8_t *data_len)
{
    /* Request: DD A5 <cmd> 00 <chk_hi> <chk_lo> 77, checksum = 0x10000 - (cmd + 0) */
    uint16_t chk = (uint16_t)(0x10000u - cmd);
    uint8_t req[7] = { LLT_START_BYTE, LLT_READ_CMD, cmd, 0x00,
                       (uint8_t)(chk >> 8), (uint8_t)chk, LLT_END_BYTE };

    /* Drop anything left over from a previous, partial reply */
    __HAL_UART_CLEAR_OREFLAG(&huart1);
    (void)huart1.Instance->DR;

    if (HAL_UART_Transmit(&huart1, req, sizeof(req), LLT_UART_TIMEOUT_MS) != HAL_OK) {
        return HAL_ERROR;
    }

    /* Receive until the line goes idle (end of the reply) or the timeout runs out. */
    uint16_t rx_len = 0;
    memset(uart_rx_buf, 0, sizeof(uart_rx_buf));
    HAL_StatusTypeDef st = HAL_UARTEx_ReceiveToIdle(&huart1, uart_rx_buf, sizeof(uart_rx_buf),
                                                    &rx_len, LLT_UART_TIMEOUT_MS);
    LED_Update();
    if (st != HAL_OK && st != HAL_TIMEOUT) return HAL_ERROR;

    /* Reply: DD <cmd> <status> <len> <data...> <chk_hi> <chk_lo> 77 */
    if (rx_len < 7 || uart_rx_buf[0] != LLT_START_BYTE || uart_rx_buf[1] != cmd) return HAL_ERROR;
    if (uart_rx_buf[2] != 0x00) return HAL_ERROR;          /* 0x80 = BMS reported an error */

    uint8_t len = uart_rx_buf[3];
    if ((uint16_t)len + 7u > rx_len) return HAL_ERROR;      /* truncated */
    if (uart_rx_buf[len + 6] != LLT_END_BYTE) return HAL_ERROR;

    /* Checksum covers status, length and data */
    uint16_t sum = 0;
    for (uint16_t i = 2; i < (uint16_t)len + 4u; i++) sum += uart_rx_buf[i];
    if ((uint16_t)(0x10000u - sum) != get_u16(&uart_rx_buf[len + 4])) return HAL_ERROR;

    *data_len = len;
    return HAL_OK;
}

/**
  * @brief  Read basic info (0x03) and cell voltages (0x04) from the BMS.
  *         bms is only changed if both replies are valid.
  */
static HAL_StatusTypeDef LLT_GetData(LLT_BMS_Data_t *bms)
{
    LLT_BMS_Data_t tmp = *bms;
    uint8_t len;

    /* ---- 0x03 basic info (offsets in docs/research/jbd-uart-protocol.md) ---- */
    if (LLT_Transact(LLT_CMD_BASIC_INFO, &len) != HAL_OK) return HAL_ERROR;
    if (len < LLT_BASIC_INFO_MIN_LEN) return HAL_ERROR;
    const uint8_t *d = &uart_rx_buf[4];

    tmp.pack_voltage       = (float)get_u16(&d[0]) / 100.0f;
    tmp.pack_current       = (float)(int16_t)get_u16(&d[2]) / 100.0f;
    tmp.remaining_capacity = (float)get_u16(&d[4]) / 100.0f;
    tmp.nominal_capacity   = (float)get_u16(&d[6]) / 100.0f;
    tmp.balance_bits       = (uint32_t)get_u16(&d[12]) | ((uint32_t)get_u16(&d[14]) << 16);
    tmp.protection_status  = get_u16(&d[16]);
    tmp.soc_percent        = (d[19] > 100) ? 100 : d[19];
    tmp.fet_status         = d[20];

    uint8_t ntc = d[22];
    if (ntc > (len - LLT_BASIC_INFO_MIN_LEN) / 2) ntc = (len - LLT_BASIC_INFO_MIN_LEN) / 2;
    if (ntc > MAX_TEMPS) ntc = MAX_TEMPS;
    tmp.num_temps = ntc;
    for (uint8_t i = 0; i < ntc; i++) {
        tmp.temps_dc[i] = (int16_t)(get_u16(&d[23 + 2 * i]) - 2731);  /* 0.1 K -> 0.1 deg C */
    }

    /* ---- 0x04 cell voltages, 2 bytes per cell in mV ---- */
    if (LLT_Transact(LLT_CMD_CELL_VOLTAGES, &len) != HAL_OK) return HAL_ERROR;
    uint8_t cells = len / 2;
    if (cells == 0) return HAL_ERROR;
    if (cells > MAX_CELLS) cells = MAX_CELLS;
    tmp.num_cells = cells;
    for (uint8_t i = 0; i < cells; i++) {
        tmp.cell_mv[i] = get_u16(&uart_rx_buf[4 + 2 * i]);
    }

    *bms = tmp;
    return HAL_OK;
}

/**
  * @brief  Send one extended-ID frame: ID = (packet_id << 8) | BRIDGE_CAN_ID.
  */
static HAL_StatusTypeDef CAN_SendFrame(uint8_t packet_id, const uint8_t *data, uint8_t len)
{
    CAN_TxHeaderTypeDef tx_header;
    uint32_t tx_mailbox;

    tx_header.ExtId              = ((uint32_t)packet_id << 8) | BRIDGE_CAN_ID;
    tx_header.IDE                = CAN_ID_EXT;
    tx_header.RTR                = CAN_RTR_DATA;
    tx_header.DLC                = len;
    tx_header.TransmitGlobalTime = DISABLE;

    /* Wait for a free mailbox. Each frame takes ~0.25 ms at 500 kbit/s when acknowledged;
       if nobody acknowledges, the mailboxes stay full and this times out. */
    uint32_t start = HAL_GetTick();
    while (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0) {
        if ((HAL_GetTick() - start) > 10) {
            return HAL_TIMEOUT;
        }
    }

    return HAL_CAN_AddTxMessage(&hcan, &tx_header, (uint8_t *)data, &tx_mailbox);
}

/**
  * @brief  1 if the CAN controller is error-active (frames are being acknowledged).
  *         Error-passive / bus-off means repeated failures, most often no ACK.
  */
static int CAN_BusHealthy(void)
{
    uint32_t esr = hcan.Instance->ESR;
    return (esr & (CAN_ESR_EPVF | CAN_ESR_BOFF)) == 0;
}

/**
  * @brief  Transmit the VESC BMS frames. Layouts follow vedderb/bldc bms.c
  *         (docs/research/vesc-bms-can.md).
  */
static HAL_StatusTypeDef VESC_SendCANMessages(const LLT_BMS_Data_t *bms)
{
    uint8_t buf[8];

    /* Drop frames still waiting from the last cycle so the VESC never gets stale data */
    if (HAL_CAN_IsTxMessagePending(&hcan, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2)) {
        HAL_CAN_AbortTxRequest(&hcan, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
    }

    /* Cell min/max */
    uint16_t v_min = 0xFFFF, v_max = 0;
    for (uint8_t i = 0; i < bms->num_cells; i++) {
        if (bms->cell_mv[i] < v_min) v_min = bms->cell_mv[i];
        if (bms->cell_mv[i] > v_max) v_max = bms->cell_mv[i];
    }
    if (bms->num_cells == 0) v_min = 0;

    /* Hottest sensor */
    float t_max = 25.0f;
    for (uint8_t i = 0; i < bms->num_temps; i++) {
        float t = (float)bms->temps_dc[i] / 10.0f;
        if (i == 0 || t > t_max) t_max = t;
    }

    uint8_t is_charging  = (bms->pack_current > 0.05f) ? 1 : 0;
    uint8_t is_balancing = (bms->balance_bits != 0) ? 1 : 0;
    uint8_t chg_allowed  = ((bms->fet_status & LLT_FET_CHG) &&
                            (bms->protection_status & LLT_PROT_CHARGE_BLOCK) == 0) ? 1 : 0;
    uint8_t chg_ok       = (bms->protection_status == 0) ? 1 : 0;

    /* BMS_V_TOT (38): f32 v_tot, f32 v_charge. JBD has no charger-input reading, so v_charge = 0. */
    put_f32(&buf[0], bms->pack_voltage);
    put_f32(&buf[4], 0.0f);
    if (CAN_SendFrame(VESC_CAN_BMS_V_TOT, buf, 8) != HAL_OK) return HAL_ERROR;

    /* BMS_I (39): f32 i_in, f32 i_in_ic. Passed through with the JBD sign (positive = charging).
       TODO: confirm VESC Tool shows the expected sign on the bench. */
    put_f32(&buf[0], bms->pack_current);
    put_f32(&buf[4], bms->pack_current);
    if (CAN_SendFrame(VESC_CAN_BMS_I, buf, 8) != HAL_OK) return HAL_ERROR;

    /* BMS_AH_WH (40): f32 ah, f32 wh. A real VESC BMS sends running counters;
       remaining capacity is the closest thing a JBD board reports. */
    put_f32(&buf[0], bms->remaining_capacity);
    put_f32(&buf[4], bms->remaining_capacity * bms->pack_voltage);
    if (CAN_SendFrame(VESC_CAN_BMS_AH_WH, buf, 8) != HAL_OK) return HAL_ERROR;

    /* BMS_V_CELL (41): u8 start index, u8 total cells, up to 3 x int16 mV */
    for (uint8_t i = 0; i < bms->num_cells; i += 3) {
        uint8_t n = (uint8_t)((bms->num_cells - i) < 3 ? (bms->num_cells - i) : 3);
        buf[0] = i;
        buf[1] = bms->num_cells;
        for (uint8_t j = 0; j < n; j++) put_u16(&buf[2 + 2 * j], bms->cell_mv[i + j]);
        if (CAN_SendFrame(VESC_CAN_BMS_V_CELL, buf, (uint8_t)(2 + 2 * n)) != HAL_OK) return HAL_ERROR;
    }

    /* BMS_BAL (42): u8 cell count, 7-byte bitmask, most significant byte first, bit n = cell n */
    buf[0] = bms->num_cells;
    uint64_t bal = bms->balance_bits;
    for (uint8_t j = 0; j < 7; j++) buf[1 + j] = (uint8_t)(bal >> (8 * (6 - j)));
    if (CAN_SendFrame(VESC_CAN_BMS_BAL, buf, 8) != HAL_OK) return HAL_ERROR;

    /* BMS_TEMPS (43): u8 start index, u8 total temps, up to 3 x int16 (0.01 deg C) */
    for (uint8_t i = 0; i < bms->num_temps; i += 3) {
        uint8_t n = (uint8_t)((bms->num_temps - i) < 3 ? (bms->num_temps - i) : 3);
        buf[0] = i;
        buf[1] = bms->num_temps;
        for (uint8_t j = 0; j < n; j++) put_f16(&buf[2 + 2 * j], (float)bms->temps_dc[i + j] / 10.0f, 100.0f);
        if (CAN_SendFrame(VESC_CAN_BMS_TEMPS, buf, (uint8_t)(2 + 2 * n)) != HAL_OK) return HAL_ERROR;
    }

    /* BMS_SOC_SOH_TEMP_STAT (45): i16 v_cell_min mV, i16 v_cell_max mV, u8 SoC*255, u8 SoH*255,
       i8 t_cell_max deg C, u8 flags (bit0 charging, bit1 balancing, bit2 charge allowed, bit3 charge ok) */
    put_u16(&buf[0], v_min);
    put_u16(&buf[2], v_max);
    buf[4] = (uint8_t)(((uint16_t)bms->soc_percent * 255u + 50u) / 100u);
    buf[5] = 255;                                     /* JBD reports no SoH */
    if (t_max >  127.0f) t_max =  127.0f;
    if (t_max < -128.0f) t_max = -128.0f;
    buf[6] = (uint8_t)(int8_t)(t_max + (t_max >= 0.0f ? 0.5f : -0.5f));
    buf[7] = (uint8_t)((is_charging << 0) | (is_balancing << 1) | (chg_allowed << 2) | (chg_ok << 3));
    if (CAN_SendFrame(VESC_CAN_BMS_SOC_SOH_TEMP_STAT, buf, 8) != HAL_OK) return HAL_ERROR;

    return HAL_OK;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */
  /* USER CODE END 1 */

  HAL_Init();

  /* USER CODE BEGIN Init */
  /* USER CODE END Init */

  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  MX_GPIO_Init();
  MX_CAN_Init();
  MX_USART1_UART_Init();

  /* USER CODE BEGIN 2 */

  memset(&bms_data, 0, sizeof(bms_data));

  /* Accept all frames into FIFO0 (nothing reads them yet) */
  CAN_FilterTypeDef can_filter;
  can_filter.FilterBank           = 0;
  can_filter.FilterMode           = CAN_FILTERMODE_IDMASK;
  can_filter.FilterScale          = CAN_FILTERSCALE_32BIT;
  can_filter.FilterIdHigh         = 0x0000;
  can_filter.FilterIdLow          = 0x0000;
  can_filter.FilterMaskIdHigh     = 0x0000;
  can_filter.FilterMaskIdLow      = 0x0000;
  can_filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
  can_filter.FilterActivation     = CAN_FILTER_ENABLE;
  can_filter.SlaveStartFilterBank = 14;
  if (HAL_CAN_ConfigFilter(&hcan, &can_filter) != HAL_OK) {
      LED_FatalBlink(10);
  }

  /* HAL_CAN_Start waits for 11 recessive bits on CAN_RX (PB8). If it fails, the transceiver's
     R pin is not reaching PB8, the SN65HVD230 is unpowered, or its Rs pin is not at GND. */
  if (HAL_CAN_Start(&hcan) != HAL_OK) {
      LED_FatalBlink(10);
  }

  uint32_t last_bms_ok   = 0;
  uint8_t  have_bms_data = 0;

  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t cycle_start = HAL_GetTick();

    /* Step 1: Get data from the BMS (or generate test data) */
#ifdef CAN_TEST_MODE
    LLT_GetTestData(&bms_data);
    HAL_StatusTypeDef bms_status = HAL_OK;
#else
    HAL_StatusTypeDef bms_status = LLT_GetData(&bms_data);
#endif
    if (bms_status == HAL_OK) {
        bms_ok_count++;
        last_bms_ok   = HAL_GetTick();
        have_bms_data = 1;
    } else {
        bms_err_count++;
    }

    /* Step 2: Send to the VESC, but only while the data is fresh. If the BMS goes quiet the
       frames stop and the VESC releases its BMS limits after 2 s (VESC behaviour). */
    if (have_bms_data && (HAL_GetTick() - last_bms_ok) <= BMS_DATA_MAX_AGE_MS) {
        if (VESC_SendCANMessages(&bms_data) == HAL_OK && CAN_BusHealthy()) {
            can_tx_ok_count++;
            bridge_status = STATUS_OK;
        } else {
            can_tx_err_count++;
            bridge_status = STATUS_CAN_ERROR;
        }
    } else {
        bridge_status = STATUS_NO_BMS;
    }

    /* Wait out the rest of the period, keeping the LED pattern running */
    while ((HAL_GetTick() - cycle_start) < CAN_SEND_PERIOD_MS) {
        LED_Update();
    }

    /* USER CODE END 3 */
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState            = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL         = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) { Error_Handler(); }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) { Error_Handler(); }
}

/**
  * @brief CAN Initialization Function
  */
static void MX_CAN_Init(void)
{
  /* USER CODE BEGIN CAN_Init 0 */
  /* USER CODE END CAN_Init 0 */
  /* USER CODE BEGIN CAN_Init 1 */
  __HAL_RCC_AFIO_CLK_ENABLE();      /* Required for any pin remap on STM32F1 */
  __HAL_AFIO_REMAP_CAN1_2();        /* Remap CAN1 from PA11/PA12 to PB8/PB9 */
  /* USER CODE END CAN_Init 1 */
  hcan.Instance                = CAN1;
  hcan.Init.Prescaler          = 4;
  hcan.Init.Mode               = CAN_MODE_NORMAL;
  hcan.Init.SyncJumpWidth      = CAN_SJW_1TQ;
  hcan.Init.TimeSeg1           = CAN_BS1_13TQ;
  hcan.Init.TimeSeg2           = CAN_BS2_4TQ;
  hcan.Init.TimeTriggeredMode  = DISABLE;
  hcan.Init.AutoBusOff         = ENABLE;   /* recover from bus-off on its own */
  hcan.Init.AutoWakeUp         = DISABLE;
  hcan.Init.AutoRetransmission = ENABLE;
  hcan.Init.ReceiveFifoLocked  = DISABLE;
  hcan.Init.TransmitFifoPriority = DISABLE;
  if (HAL_CAN_Init(&hcan) != HAL_OK) { Error_Handler(); }
  /* USER CODE BEGIN CAN_Init 2 */
  /* USER CODE END CAN_Init 2 */
}

/**
  * @brief USART1 Initialization Function
  */
static void MX_USART1_UART_Init(void)
{
  /* USER CODE BEGIN USART1_Init 0 */
  /* USER CODE END USART1_Init 0 */
  /* USER CODE BEGIN USART1_Init 1 */
  /* USER CODE END USART1_Init 1 */
  huart1.Instance          = USART1;
  huart1.Init.BaudRate     = 9600;
  huart1.Init.WordLength   = UART_WORDLENGTH_8B;
  huart1.Init.StopBits     = UART_STOPBITS_1;
  huart1.Init.Parity       = UART_PARITY_NONE;
  huart1.Init.Mode         = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK) { Error_Handler(); }
  /* USER CODE BEGIN USART1_Init 2 */
  /* USER CODE END USART1_Init 2 */
}

/**
  * @brief GPIO Initialization Function
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin   = GPIO_PIN_13;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
}

/* USER CODE BEGIN 4 */
/* USER CODE END 4 */

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1) { }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif

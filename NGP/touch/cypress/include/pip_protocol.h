#ifndef NGP_TOUCH_CYPRESS_PIP_PROTOCOL_H
#define NGP_TOUCH_CYPRESS_PIP_PROTOCOL_H

#include <stdint.h>

/* HID-over-I2C register addresses (host writes 2-byte little-endian register) */
#define HID_REG_DESC             0x0001U
#define HID_REG_REPORT_DESC      0x0002U
#define HID_REG_INPUT            0x0003U
#define HID_REG_OUTPUT           0x0004U
#define HID_REG_COMMAND          0x0005U
#define HID_REG_DATA             0x0006U

/* HID-over-I2C report IDs */
#define HID_REPORT_ID_TOUCH      0x01U
#define HID_REPORT_ID_BUTTON     0x03U
#define HID_REPORT_ID_WAKEUP     0x05U
#define HID_REPORT_ID_SONY_FULL  0x0AU  /* 32-byte Sony custom touch packet */
#define HID_REPORT_ID_SONY_SHORT 0x0BU  /* 24-byte Sony custom short packet */
#define HID_REPORT_ID_SENSOR_E   0x0EU
#define HID_REPORT_ID_SENSOR_F   0x0FU
#define HID_REPORT_ID_PIP_RESP   0x1FU
#define HID_REPORT_ID_PIP_CMD    0x2FU

/* HID command opcodes (reg 0x0005) */
#define HID_CMD_RESET            0x01U
#define HID_CMD_SET_POWER        0x08U

/* Cypress PIP application command opcodes (Report ID 0x2F) */
#define PIP_CMD_NOP                     0x00U
#define PIP_CMD_START_BOOTLOADER        0x01U
#define PIP_CMD_GET_SYSINFO             0x02U
#define PIP_CMD_SUSPEND_SCANNING        0x03U
#define PIP_CMD_RESUME_SCANNING         0x04U
#define PIP_CMD_GET_PARAM               0x05U
#define PIP_CMD_SET_PARAM               0x06U
#define PIP_CMD_GET_NOISE_METRICS       0x07U
#define PIP_CMD_SET_POWER_MODE          0x08U
#define PIP_CMD_RESERVED_09             0x09U
#define PIP_CMD_VERIFY_DATA_BLOCK_CRC   0x20U
#define PIP_CMD_GET_DATA_ROW_SIZE       0x21U
#define PIP_CMD_READ_DATA_BLOCK         0x22U
#define PIP_CMD_WRITE_DATA_BLOCK        0x23U
#define PIP_CMD_RETRIEVE_DATA_STRUCT    0x24U
#define PIP_CMD_SET_DATA_STRUCT         0x25U
#define PIP_CMD_RUN_SELF_TEST           0x26U
#define PIP_CMD_GET_SELF_TEST_RESULTS   0x27U
#define PIP_CMD_CALIBRATE_IDACS         0x28U
#define PIP_CMD_INIT_BASELINES          0x29U
#define PIP_CMD_EXEC_PANEL_SCAN         0x2AU
#define PIP_CMD_RETRIEVE_PANEL_SCAN     0x2BU
#define PIP_CMD_START_SENSOR_DATA_MODE  0x2CU
#define PIP_CMD_STOP_SENSOR_DATA_MODE   0x2DU
#define PIP_CMD_SENSOR_DATA_MODE_2      0x2EU
#define PIP_CMD_SET_DEBUG_MASK          0x40U
#define PIP_CMD_SONY_IDENTIFY           0x70U
#define PIP_CMD_SONY_SET_REPORT_MODE    0x71U
#define PIP_CMD_SONY_WRITE_CUSTOM_ID    0x72U

/* Main-loop action flags returned by pip_cmd_dispatch() */
#define PIP_ACT_SUSPEND_SCAN      (1U << 0)
#define PIP_ACT_RESUME_SCAN       (1U << 1)
#define PIP_ACT_EXEC_PANEL_SCAN   (1U << 2)
#define PIP_ACT_ENTER_SLEEP       (1U << 3)
#define PIP_ACT_EXIT_SLEEP        (1U << 4)
#define PIP_ACT_SET_DEBUG_MASK    (1U << 5)
#define PIP_ACT_SENSOR_MODE_ON    (1U << 6)
#define PIP_ACT_SENSOR_MODE_OFF   (1U << 7)

/* Bootloader handoff magic stored at 0x20000080 before NVIC reset */
#define CYPRESS_BOOTLOADER_MAGIC  0x19B79B02U

/* Panel dimensions for PS Vita Slim (PCH-2000) Cypress 0x4428 rear touch */
#define PANEL_TX_COUNT            18U
#define PANEL_RX_COUNT            10U
#define PANEL_NODE_COUNT          180U
#define PANEL_RES_X               1920U
#define PANEL_RES_Y               782U
#define PANEL_LEN_X_01MM          7924U
#define PANEL_LEN_Y_01MM          4457U
#define PANEL_FW_MAJOR            0x02U
#define PANEL_FW_MINOR            0x08U
#define PANEL_CFG_VERSION         0x800DU
#define PANEL_CTRL_ID_HI          0x44U
#define PANEL_CTRL_ID_LO          0x28U

#endif /* NGP_TOUCH_CYPRESS_PIP_PROTOCOL_H */

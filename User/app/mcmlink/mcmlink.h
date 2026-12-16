/************************************************************************************
* @file     : mcmlink.h
* @brief    : MCM link of the PCM app: heartbeat and the upgrade commands the app answers.
* @details  : Same frame format as VentPCMBoot app/comm (head 0xFFFD / 0xFDFF, CRC16 0x8005). The app
*             answers GET_INFO and ENTER_UPGRADE on MainID 0xA6 (replies on 0xA3), and clears the boot
*             fail count after MCMLINK_STABLE_MS of running. Image transfer is the boot's job.
* @author   : Stellan
* @date     : 2026-12-16
* @version  : V1.0.0
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#ifndef USER_APP_MCMLINK_H
#define USER_APP_MCMLINK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frame layout, identical to VentPCMBoot app/comm. */
#define MCMLINK_HEAD_RX             0xFFFDU     /* MCM -> PCM, big endian on the wire */
#define MCMLINK_HEAD_TX             0xFDFFU     /* PCM -> MCM */
#define MCMLINK_MID_HEARTBEAT       0x7FU
#define MCMLINK_MID_UPGRADE_RX      0xA6U
#define MCMLINK_MID_UPGRADE_TX      0xA3U
#define MCMLINK_ACK_NONE            0x00U
#define MCMLINK_ACK_REQ             0x01U
#define MCMLINK_HEAD_SIZE           2U          /* byte */
#define MCMLINK_MID_POS             2U
#define MCMLINK_ACK_POS             3U
#define MCMLINK_LEN_POS             4U
#define MCMLINK_HEAD_PACK_SIZE      5U          /* byte, head + MainID + ACK + Len */
#define MCMLINK_CRC_SIZE            2U          /* byte */
#define MCMLINK_FRAME_MAX           256U        /* byte, whole frame */
#define MCMLINK_RX_TIMEOUT_MS       100U        /* ms, a partial frame untouched this long is dropped */
#define MCMLINK_TX_WAIT_MS          30U         /* ms, wait for the previous frame to leave the UART */

/* Upgrade commands and replies (Word spec chapter 5). */
#define MCMLINK_CMD_GET_INFO        0x01U
#define MCMLINK_CMD_ENTER_UPGRADE   0x02U
#define MCMLINK_RSP_FLAG            0x80U       /* reply cmd = request cmd | flag */
#define MCMLINK_RSP_OK              0x00U
#define MCMLINK_RSP_PARAM           0x01U       /* wrong request length */
#define MCMLINK_RSP_STATE           0x02U       /* command not valid in the app (image transfer is the boot's) */
#define MCMLINK_RSP_FLASH           0x06U       /* flag record write failed */
#define MCMLINK_RSP_MAX             16U         /* byte, GET_INFO reply is 15 */

/* GET_INFO identity, must match VentPCMBoot app/upgrade/upgrade.h. */
#define MCMLINK_MODE_APP            1U
#define MCMLINK_BOARD_ID            3U          /* PCM */
#define MCMLINK_HW_VER              ((uint16_t)((0U << 8) | 4U))    /* V0.4 */
#define MCMLINK_BOOT_VER_UNKNOWN    0U          /* the app cannot read the boot version */
#define MCMLINK_APP_VER_NONE        0xFFFFFFFFU /* no valid flag record */

/* Stable run: the boot counts each start, the app clears the count once it has run this long. */
#define MCMLINK_STABLE_MS           10000U

/* Receive context. */
typedef struct {
    uint8_t buf[MCMLINK_FRAME_MAX];
    uint16_t len;                   /* byte, valid bytes in buf */
    uint32_t touchMs;               /* tick of the last byte received or consumed */
} stMcmLinkRx;

/** CommTask, once: start USART0 and read the flag record. */
void mcmLinkInit(void);

/** CommTask, every period: handle complete frames, clear the boot fail count once stable. */
void mcmLinkProcess(uint32_t nowMs);

#ifdef __cplusplus
}
#endif
#endif
/**************************End of file********************************/

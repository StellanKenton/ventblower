/************************************************************************************
* @file     : mcmlink.c
* @brief    : MCM link of the PCM app: heartbeat and the upgrade commands the app answers.
* @details  : Frame search ported from VentPCMBoot app/comm. Flag writes stall the CPU for the page
*             erase (45 ms) and the FOC loop runs from flash in the ADC interrupt, so a record is only
*             written while the gate outputs are off.
* @author   : Stellan
* @date     : 2026-12-16
* @version  : V1.0.0
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#include "mcmlink.h"

#include <stddef.h>
#include <string.h>

#include "gd32f4xx.h"

#include "crc.h"
#include "flag.h"
#include "log.h"
#include "pwm.h"
#include "rtos.h"
#include "uart.h"

static const char *const gMcmLinkTag = "mcmlink";

static stMcmLinkRx gMcmLinkRx;
static uint8_t gMcmLinkTx[MCMLINK_FRAME_MAX];
static bool gMcmLinkStableDone = false;

/* Send a frame once the previous one has left; the UART holds one frame at a time. */
static void mcmLinkWrite(const uint8_t *frame, uint16_t size)
{
    const uint32_t lStart = repRtosGetTickMs();

    while (uartIsTxBusy(0U) && ((uint32_t)(repRtosGetTickMs() - lStart) < MCMLINK_TX_WAIT_MS)) {
        (void)repRtosTaskDelayMs(1U);
    }
    if (uartSendData(0U, frame, size) != UART_STATUS_OK) {
        LOG_W(gMcmLinkTag, "send mid 0x%02x failed", (unsigned)frame[MCMLINK_MID_POS]);
    }
}

static void mcmLinkSend(uint8_t mainId, uint8_t ack, const uint8_t *data, uint8_t len)
{
    const uint16_t lEnd = (uint16_t)(MCMLINK_HEAD_PACK_SIZE + len);
    uint16_t lCrc;

    gMcmLinkTx[0] = (uint8_t)(MCMLINK_HEAD_TX >> 8);
    gMcmLinkTx[1] = (uint8_t)MCMLINK_HEAD_TX;
    gMcmLinkTx[MCMLINK_MID_POS] = mainId;
    gMcmLinkTx[MCMLINK_ACK_POS] = ack;
    gMcmLinkTx[MCMLINK_LEN_POS] = len;
    if (len != 0U) {
        (void)memcpy(&gMcmLinkTx[MCMLINK_HEAD_PACK_SIZE], data, len);
    }
    lCrc = crc16Calc(&gMcmLinkTx[MCMLINK_HEAD_SIZE], (uint32_t)lEnd - MCMLINK_HEAD_SIZE);
    gMcmLinkTx[lEnd] = (uint8_t)lCrc;
    gMcmLinkTx[lEnd + 1U] = (uint8_t)(lCrc >> 8);
    mcmLinkWrite(gMcmLinkTx, (uint16_t)(lEnd + MCMLINK_CRC_SIZE));
}

/* Write a flag record with the gates off; false (nothing written) while the bridge is driven. */
static bool mcmLinkFlagWrite(const stFlagRec *rec)
{
    int8_t lRet;

    if (pwmOutputIsOn()) {
        return false;
    }
    lRet = flagWrite(rec);
    if (lRet != FLAG_STATUS_OK) {
        LOG_E(gMcmLinkTag, "flag write failed (%d)", (int)lRet);
        return false;
    }

    return true;
}

static uint8_t mcmLinkGetInfo(uint8_t *rsp)
{
    const stFlagRec *lRec = flagGet();
    const uint16_t lHw = MCMLINK_HW_VER;
    const uint32_t lBoot = MCMLINK_BOOT_VER_UNKNOWN;
    /* Same meaning as in the boot: the version the boot installed and checked. */
    const uint32_t lApp = (lRec->appValid == 1U) ? lRec->imgVersion : MCMLINK_APP_VER_NONE;
    uint8_t lPos = 2U;

    rsp[lPos++] = MCMLINK_MODE_APP;
    rsp[lPos++] = MCMLINK_BOARD_ID;
    (void)memcpy(&rsp[lPos], &lHw, sizeof(lHw));
    lPos = (uint8_t)(lPos + sizeof(lHw));
    (void)memcpy(&rsp[lPos], &lBoot, sizeof(lBoot));
    lPos = (uint8_t)(lPos + sizeof(lBoot));
    (void)memcpy(&rsp[lPos], &lApp, sizeof(lApp));
    lPos = (uint8_t)(lPos + sizeof(lApp));
    rsp[lPos++] = lRec->bootFailCnt;

    return lPos;
}

/* Reply first, then gates off, record upgradeReq = 1 and reset: the boot stays and waits for the image. */
static void mcmLinkEnterUpgrade(void)
{
    stFlagRec lRec;

    pwmOutputSet(false);
    (void)memcpy(&lRec, flagGet(), sizeof(lRec));
    lRec.upgradeReq = 1U;
    if (!mcmLinkFlagWrite(&lRec)) {
        return;     /* the MCM sees no boot within its wait and reports the failure */
    }
    LOG_I(gMcmLinkTag, "enter upgrade: reset into the boot");
    (void)repRtosTaskDelayMs(MCMLINK_TX_WAIT_MS);   /* let the reply and the log leave */
    NVIC_SystemReset();
}

/* MainID 0xA6: req = cmd + data. */
static void mcmLinkUpgrade(const uint8_t *req, uint8_t len)
{
    uint8_t lRsp[MCMLINK_RSP_MAX];
    uint8_t lRspLen = 2U;
    uint8_t lStatus = MCMLINK_RSP_PARAM;

    if (req[0] == MCMLINK_CMD_GET_INFO) {
        if (len == 1U) {
            lStatus = MCMLINK_RSP_OK;
            lRspLen = mcmLinkGetInfo(lRsp);
        }
    } else if (req[0] == MCMLINK_CMD_ENTER_UPGRADE) {
        lStatus = (len == 1U) ? MCMLINK_RSP_OK : MCMLINK_RSP_PARAM;
    } else {
        lStatus = MCMLINK_RSP_STATE;
    }
    LOG_D(gMcmLinkTag, "rx cmd 0x%02x status 0x%02x", (unsigned)req[0], (unsigned)lStatus);
    lRsp[0] = (uint8_t)(req[0] | MCMLINK_RSP_FLAG);
    lRsp[1] = lStatus;
    mcmLinkSend(MCMLINK_MID_UPGRADE_TX, MCMLINK_ACK_NONE, lRsp, lRspLen);
    if ((req[0] == MCMLINK_CMD_ENTER_UPGRADE) && (lStatus == MCMLINK_RSP_OK)) {
        mcmLinkEnterUpgrade();
    }
}

static void mcmLinkHandle(const uint8_t *frame, uint16_t size)
{
    const uint8_t lMainId = frame[MCMLINK_MID_POS];
    const uint8_t lLen = frame[MCMLINK_LEN_POS];

    /* Echo ACK: a frame asking for one goes back unchanged. */
    if (frame[MCMLINK_ACK_POS] != MCMLINK_ACK_NONE) {
        mcmLinkWrite(frame, size);
    }
    if (lMainId == MCMLINK_MID_HEARTBEAT) {
        mcmLinkSend(MCMLINK_MID_HEARTBEAT, MCMLINK_ACK_REQ, NULL, 0U);
    } else if ((lMainId == MCMLINK_MID_UPGRADE_RX) && (lLen != 0U)) {
        mcmLinkUpgrade(&frame[MCMLINK_HEAD_PACK_SIZE], lLen);
    } else {
        /* business main IDs: none yet */
    }
}

static void mcmLinkDrop(uint16_t len, uint32_t nowMs)
{
    gMcmLinkRx.len = (uint16_t)(gMcmLinkRx.len - len);
    (void)memmove(gMcmLinkRx.buf, &gMcmLinkRx.buf[len], gMcmLinkRx.len);
    gMcmLinkRx.touchMs = nowMs;
}

/* One step of the frame search; true while bytes were consumed. */
static bool mcmLinkParse(uint32_t nowMs)
{
    const uint8_t *lBuf = gMcmLinkRx.buf;
    uint16_t lHead;
    uint16_t lSize;
    uint16_t lCrc;

    if (gMcmLinkRx.len < MCMLINK_HEAD_PACK_SIZE) {
        return false;
    }
    lHead = (uint16_t)(((uint16_t)lBuf[0] << 8) | lBuf[1]);
    lSize = (uint16_t)(MCMLINK_HEAD_PACK_SIZE + lBuf[MCMLINK_LEN_POS] + MCMLINK_CRC_SIZE);
    if (((lHead != MCMLINK_HEAD_RX) && (lHead != MCMLINK_HEAD_TX)) || (lSize > MCMLINK_FRAME_MAX)) {
        mcmLinkDrop(1U, nowMs);
        return true;
    }
    if (gMcmLinkRx.len < lSize) {
        return false;
    }
    lCrc = (uint16_t)(lBuf[lSize - 2U] | ((uint16_t)lBuf[lSize - 1U] << 8));
    if (crc16Calc(&lBuf[MCMLINK_HEAD_SIZE], (uint32_t)lSize - MCMLINK_HEAD_SIZE - MCMLINK_CRC_SIZE) != lCrc) {
        LOG_W(gMcmLinkTag, "frame crc error, mid 0x%02x", (unsigned)lBuf[MCMLINK_MID_POS]);
        mcmLinkDrop(1U, nowMs);
        return true;
    }
    /* MCMLINK_HEAD_TX is the MCM echo of one of our frames; no resend is kept, so it is dropped. */
    if (lHead == MCMLINK_HEAD_RX) {
        mcmLinkHandle(lBuf, lSize);
    }
    mcmLinkDrop(lSize, nowMs);

    return true;
}

/* Clear the boot fail count once, after MCMLINK_STABLE_MS; waits while the gates are on. */
static void mcmLinkStableCheck(uint32_t nowMs)
{
    stFlagRec lRec;

    if (gMcmLinkStableDone || (nowMs < MCMLINK_STABLE_MS)) {
        return;
    }
    if ((flagGet()->seq == 0U) || (flagGet()->bootFailCnt == 0U)) {
        gMcmLinkStableDone = true;      /* no record, or nothing to clear */
        return;
    }
    (void)memcpy(&lRec, flagGet(), sizeof(lRec));
    lRec.bootFailCnt = 0U;
    if (mcmLinkFlagWrite(&lRec)) {
        gMcmLinkStableDone = true;
        LOG_I(gMcmLinkTag, "stable: boot fail count cleared");
    }
}

void mcmLinkInit(void)
{
    const stFlagRec *lRec;

    (void)memset(&gMcmLinkRx, 0, sizeof(gMcmLinkRx));
    flagInit();
    uartInit();
    lRec = flagGet();
    LOG_I(gMcmLinkTag, "flag seq %lu req %u valid %u fail %u ver 0x%08lx", (unsigned long)lRec->seq,
          (unsigned)lRec->upgradeReq, (unsigned)lRec->appValid, (unsigned)lRec->bootFailCnt,
          (unsigned long)lRec->imgVersion);
}

void mcmLinkProcess(uint32_t nowMs)
{
    uint16_t lCount = uartGetRxDataCount(0U);
    const uint16_t lRoom = (uint16_t)(sizeof(gMcmLinkRx.buf) - gMcmLinkRx.len);

    if (lCount > lRoom) {
        lCount = lRoom;
    }
    if ((lCount != 0U) && (uartGetRxData(0U, &gMcmLinkRx.buf[gMcmLinkRx.len], lCount) == UART_STATUS_OK)) {
        gMcmLinkRx.len = (uint16_t)(gMcmLinkRx.len + lCount);
        gMcmLinkRx.touchMs = nowMs;
    }
    while (mcmLinkParse(nowMs)) {
    }
    if ((gMcmLinkRx.len != 0U) && ((uint32_t)(nowMs - gMcmLinkRx.touchMs) >= MCMLINK_RX_TIMEOUT_MS)) {
        LOG_W(gMcmLinkTag, "drop %u byte partial frame", (unsigned)gMcmLinkRx.len);
        gMcmLinkRx.len = 0U;
    }
    mcmLinkStableCheck(nowMs);
}

/**************************End of file********************************/

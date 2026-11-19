/************************************************************************************
* @file     : gpio.h
* @brief    : Board power and valve enable outputs.
* @details  : Push-pull GPIO outputs indexed by E_GPIO_OUT_SIGNAL.
* @author   : Stellan
* @date     :
* @version  :
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#ifndef USER_BSP_GPIO_H
#define USER_BSP_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* gpioOutSet() status codes. */
#define GPIO_OUT_STATUS_OK          1
#define GPIO_OUT_STATUS_ERROR_PARAM (-1)

//!< GPIO output signals (per power/valve enables in spreadsheet)
typedef enum
{
    GPIO_OUT_PEEP_VDD8V_EN = 0,      //!< PB3
    GPIO_OUT_VDD12V_EN,              //!< PC6
    GPIO_OUT_26V_EN,                 //!< PC7
    GPIO_OUT_SYSTEM_POWER_ON,        //!< PD7
    GPIO_OUT_PEEP_VALVE_PWR_EN,      //!< PD1
    GPIO_OUT_SAFETY_VALVE_PWR_EN,    //!< PD0
    GPIO_OUT_BAT_EN1,                //!< PE5
    GPIO_OUT_BAT_EN2,                //!< PE4
    GPIO_OUT_PIPELINE_GAS_SNS_EN,    //!< PB15
    GPIO_OUT_BLOWER_26V_EN,          //!< PE15
    GPIO_OUT_BUZZER_CTRL,            //!< PB6

    GPIO_OUT_MAX,
}E_GPIO_OUT_SIGNAL;

/**
 * @brief Configure every output signal and drive it high, one by one in enum order.
 * @note Call once before the worker tasks start. PE15 is shared with pwmPowerSet(),
 * so call this after pwmInit() or the blower supply is switched back off.
 */
void gpioOutInit(void);

/**
 * @brief Drive one output signal.
 * @param signal Output signal to drive.
 * @param enable true for high, false for low.
 * @return GPIO_OUT_STATUS_OK, or GPIO_OUT_STATUS_ERROR_PARAM for an unknown signal.
 */
int8_t gpioOutSet(E_GPIO_OUT_SIGNAL signal, bool enable);

#ifdef __cplusplus
}
#endif

#endif /* USER_BSP_GPIO_H */
/**************************End of file********************************/

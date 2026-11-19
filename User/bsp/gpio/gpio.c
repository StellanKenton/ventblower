/************************************************************************************
* @file     : gpio.c
* @brief    : Board power and valve enable outputs.
* @details  : Pin table indexed by E_GPIO_OUT_SIGNAL; all outputs push-pull, 2 MHz.
* @author   : Stellan
* @date     :
* @version  :
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#include "gpio.h"

#include "gd32f4xx_gpio.h"
#include "gd32f4xx_rcu.h"

/* Port and pin per signal, in E_GPIO_OUT_SIGNAL order. */
static const uint32_t gGpioOutPort[GPIO_OUT_MAX] = {
    GPIOB, GPIOC, GPIOC, GPIOD, GPIOD, GPIOD, GPIOE, GPIOE, GPIOB, GPIOE, GPIOB,
};
static const uint32_t gGpioOutPin[GPIO_OUT_MAX] = {
    GPIO_PIN_3, GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_7, GPIO_PIN_1, GPIO_PIN_0,
    GPIO_PIN_5, GPIO_PIN_4, GPIO_PIN_15, GPIO_PIN_15, GPIO_PIN_6,
};

void gpioOutInit(void) {
    uint32_t lIndex;

    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);
    rcu_periph_clock_enable(RCU_GPIOD);
    rcu_periph_clock_enable(RCU_GPIOE);

    for (lIndex = 0U; lIndex < (uint32_t)GPIO_OUT_MAX; lIndex++) {
        /* Latch high before switching to output so the pin goes straight high. */
        gpio_bit_set(gGpioOutPort[lIndex], gGpioOutPin[lIndex]);
        gpio_output_options_set(gGpioOutPort[lIndex], GPIO_OTYPE_PP, GPIO_OSPEED_2MHZ, gGpioOutPin[lIndex]);
        gpio_mode_set(gGpioOutPort[lIndex], GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, gGpioOutPin[lIndex]);
    }
}

int8_t gpioOutSet(E_GPIO_OUT_SIGNAL signal, bool enable) {
    if ((uint32_t)signal >= (uint32_t)GPIO_OUT_MAX) {
        return GPIO_OUT_STATUS_ERROR_PARAM;
    }
    gpio_bit_write(gGpioOutPort[signal], gGpioOutPin[signal], enable ? SET : RESET);
    return GPIO_OUT_STATUS_OK;
}

/**************************End of file********************************/

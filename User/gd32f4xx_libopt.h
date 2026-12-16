/************************************************************************************
* @file     : gd32f4xx_libopt.h
* @brief    : GD32F4xx standard peripheral library include options.
* @details  : Selects the peripheral headers used by the project and defines the app flash base.
* @author   : Stellan
* @date     :
* @version  :
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#ifndef GD32F4XX_LIBOPT_H
#define GD32F4XX_LIBOPT_H

#define APP_FLASH_BASE ((uint32_t)0x08010000U)

/* Boot flag record pages, shared with VentPCMBoot (two 4 KB pages, each erasable on its own). */
#define BOOT_FLAG_PAGE_A ((uint32_t)0x0800E000U)
#define BOOT_FLAG_PAGE_B ((uint32_t)0x0800F000U)
#define BOOT_FLAG_PAGE_SIZE ((uint32_t)0x00001000U)

#include "gd32f4xx_pmu.h"
#include "gd32f4xx_rcu.h"

#endif /* GD32F4XX_LIBOPT_H */

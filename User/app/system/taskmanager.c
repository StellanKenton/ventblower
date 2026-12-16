/************************************************************************************
* @file     : taskmanager.c
* @brief    : Project task wiring.
* @details  : Creates the default, comm, system, motor and protect worker tasks.
* @author   : Stellan
* @date     :
* @version  :
* @copyright: Copyright (c) 2026 ResMed. All rights reserved.
***********************************************************************************/
#include "taskmanager.h"

#include <stddef.h>

#include "blower_vcm.h"
#include "console.h"
#include "log.h"
#include "mcmlink.h"
#include "rtos.h"

static const char *const gTaskManagerTag = "taskManager";
static bool gWorkerTasksCreated = false;
static repRtosTaskHandle gDefaultTaskHandle = NULL;
static repRtosTaskHandle gCommTaskHandle = NULL;
static repRtosTaskHandle gSysTaskHandle = NULL;
static repRtosTaskHandle gMotorTaskHandle = NULL;
static repRtosTaskHandle gProtectTaskHandle = NULL;

static void defaultTask(void *argument);
static void commTask(void *argument);
static void sysTask(void *argument);
static void motorTask(void *argument);
static void protectTask(void *argument);
static int8_t taskManagerCreateTask(const stRepRtosTaskConfig *config);

static const stRepRtosTaskConfig gWorkerTaskConfigs[] = {
    {
        .name = "defaultTask",
        .entry = defaultTask,
        .argument = NULL,
        .stackSize = DEFAULT_TASK_STACK_SIZE,
        .priority = DEFAULT_TASK_PRIORITY,
        .handle = &gDefaultTaskHandle,
    },
    {
        .name = "CommTask",
        .entry = commTask,
        .argument = NULL,
        .stackSize = COMM_TASK_STACK_SIZE,
        .priority = COMM_TASK_PRIORITY,
        .handle = &gCommTaskHandle,
    },
    {
        .name = "SysTask",
        .entry = sysTask,
        .argument = NULL,
        .stackSize = SYS_TASK_STACK_SIZE,
        .priority = SYS_TASK_PRIORITY,
        .handle = &gSysTaskHandle,
    },
    {
        .name = "MotorTask",
        .entry = motorTask,
        .argument = NULL,
        .stackSize = MOTOR_TASK_STACK_SIZE,
        .priority = MOTOR_TASK_PRIORITY,
        .handle = &gMotorTaskHandle,
    },
    {
        .name = "ProtectTask",
        .entry = protectTask,
        .argument = NULL,
        .stackSize = PROTECT_TASK_STACK_SIZE,
        .priority = PROTECT_TASK_PRIORITY,
        .handle = &gProtectTaskHandle,
    },
};

static void defaultTask(void *argument)
{
    uint32_t lPreviousWakeMs = repRtosGetTickMs();

    (void)argument;

    for (;;) {
#if LOG_CONSOLE_ENABLE
        consoleProcess();
#endif
        (void)repRtosTaskDelayUntilMs(&lPreviousWakeMs, DEFAULT_TASK_INTERVAL_MS);
    }
}

/** Service the Core link (control parse, speed feedback) and the MCM link (heartbeat, upgrade commands). */
static void commTask(void *argument)
{
    uint32_t lPreviousWakeMs;

    (void)argument;
    if (blowerVcmInit() != BLOWER_VCM_STATUS_OK) {
        LOG_E(gTaskManagerTag, "blower VCM init failed");
    } else {
        LOG_I(gTaskManagerTag, "blower VCM ready");
    }
    mcmLinkInit();
    lPreviousWakeMs = repRtosGetTickMs();

    for (;;) {
        (void)blowerVcmProcess(repRtosGetTickMs());
        mcmLinkProcess(repRtosGetTickMs());
        (void)repRtosTaskDelayUntilMs(&lPreviousWakeMs, COMM_TASK_INTERVAL_MS);
    }
}

static void sysTask(void *argument)
{
    uint32_t lPreviousWakeMs = repRtosGetTickMs();

    (void)argument;

    for (;;) {
        (void)repRtosTaskDelayUntilMs(&lPreviousWakeMs, SYS_TASK_INTERVAL_MS);
    }
}

/** Speed loop and motor state machine (app/motor), fed by the Hall speed. */
static void motorTask(void *argument)
{
    uint32_t lPreviousWakeMs = repRtosGetTickMs();

    (void)argument;

    for (;;) {
        (void)repRtosTaskDelayUntilMs(&lPreviousWakeMs, MOTOR_TASK_INTERVAL_MS);
    }
}

/** VBUS, NTC, stall and link-timeout checks (app/protect); trips the power stage. */
static void protectTask(void *argument)
{
    uint32_t lPreviousWakeMs = repRtosGetTickMs();

    (void)argument;

    for (;;) {
        (void)repRtosTaskDelayUntilMs(&lPreviousWakeMs, PROTECT_TASK_INTERVAL_MS);
    }
}

static int8_t taskManagerCreateTask(const stRepRtosTaskConfig *config)
{
    int8_t lStatus = repRtosTaskCreate(config);

    if (lStatus != REP_RTOS_STATUS_OK) {
        LOG_E(gTaskManagerTag,
              "task create failed name=%s priority=%lu stack=%lu status=%d",
              config->name,
              (unsigned long)config->priority,
              (unsigned long)config->stackSize,
              (int)lStatus);
    }

    return lStatus;
}

void taskManagerShowStats(void)
{
    uint32_t lIndex;
    const stRepRtosTaskConfig *lConfig;

    for (lIndex = 0U; lIndex < (sizeof(gWorkerTaskConfigs) / sizeof(gWorkerTaskConfigs[0])); lIndex++) {
        lConfig = &gWorkerTaskConfigs[lIndex];
        if (*lConfig->handle == NULL) {
            LOG_I(gTaskManagerTag, "%-12s not created", lConfig->name);
            continue;
        }
        LOG_I(gTaskManagerTag,
              "%-12s stack=%lu free_min=%lu words",
              lConfig->name,
              (unsigned long)lConfig->stackSize,
              (unsigned long)repRtosTaskStackFreeMinGet(*lConfig->handle));
    }
    LOG_I(gTaskManagerTag, "heap free_min=%lu bytes", (unsigned long)repRtosHeapFreeMinGet());
}

bool WorkerTasksRegister(void)
{
    uint32_t lIndex;
    bool lAllCreated = true;

    if (gWorkerTasksCreated) {
        return true;
    }

    for (lIndex = 0U; lIndex < (sizeof(gWorkerTaskConfigs) / sizeof(gWorkerTaskConfigs[0])); lIndex++) {
        if (taskManagerCreateTask(&gWorkerTaskConfigs[lIndex]) != REP_RTOS_STATUS_OK) {
            lAllCreated = false;
        }
    }

    if (!lAllCreated) {
        LOG_E(gTaskManagerTag, "worker task registration failed");
        return false;
    }

    gWorkerTasksCreated = true;
    LOG_I(gTaskManagerTag, "worker tasks ready");
    return true;
}

/**************************End of file********************************/

/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2023-2025 ARM Limited. All rights reserved.
 * Modified for OpenPeripheralCore: compact declarations for the supported
 * source-compatibility profile; not an unmodified upstream header.
 * Compact source-compatible CMSIS-Driver GPIO API surface.
 */
#ifndef DRIVER_GPIO_H_
#define DRIVER_GPIO_H_
#ifdef __cplusplus
extern "C" {
#endif
#include "Driver_Common.h"
typedef uint32_t ARM_GPIO_Pin_t;
typedef enum { ARM_GPIO_INPUT = 0, ARM_GPIO_OUTPUT = 1 } ARM_GPIO_DIRECTION;
typedef enum { ARM_GPIO_PUSH_PULL = 0, ARM_GPIO_OPEN_DRAIN = 1 } ARM_GPIO_OUTPUT_MODE;
typedef enum { ARM_GPIO_PULL_NONE = 0, ARM_GPIO_PULL_UP = 1, ARM_GPIO_PULL_DOWN = 2 } ARM_GPIO_PULL_RESISTOR;
typedef enum {
    ARM_GPIO_TRIGGER_NONE = 0,
    ARM_GPIO_TRIGGER_RISING_EDGE = 1,
    ARM_GPIO_TRIGGER_FALLING_EDGE = 2,
    ARM_GPIO_TRIGGER_EITHER_EDGE = 3
} ARM_GPIO_EVENT_TRIGGER;
#define ARM_GPIO_EVENT_RISING_EDGE   (1UL << 0)
#define ARM_GPIO_EVENT_FALLING_EDGE  (1UL << 1)
#define ARM_GPIO_EVENT_EITHER_EDGE   (1UL << 2)
#define ARM_GPIO_ERROR_PIN           (ARM_DRIVER_ERROR_SPECIFIC - 1)
typedef void (*ARM_GPIO_SignalEvent_t)(ARM_GPIO_Pin_t pin, uint32_t event);
typedef struct _ARM_DRIVER_GPIO {
    int32_t (*Setup)(ARM_GPIO_Pin_t pin, ARM_GPIO_SignalEvent_t cb_event);
    int32_t (*SetDirection)(ARM_GPIO_Pin_t pin, ARM_GPIO_DIRECTION direction);
    int32_t (*SetOutputMode)(ARM_GPIO_Pin_t pin, ARM_GPIO_OUTPUT_MODE mode);
    int32_t (*SetPullResistor)(ARM_GPIO_Pin_t pin, ARM_GPIO_PULL_RESISTOR resistor);
    int32_t (*SetEventTrigger)(ARM_GPIO_Pin_t pin, ARM_GPIO_EVENT_TRIGGER trigger);
    void (*SetOutput)(ARM_GPIO_Pin_t pin, uint32_t val);
    uint32_t (*GetInput)(ARM_GPIO_Pin_t pin);
} const ARM_DRIVER_GPIO;
extern ARM_DRIVER_GPIO Driver_GPIO0;
#ifdef __cplusplus
}
#endif
#endif

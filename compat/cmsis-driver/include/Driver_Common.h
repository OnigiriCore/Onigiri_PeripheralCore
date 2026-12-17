/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2013-2017 ARM Limited. All rights reserved.
 * Modified for OpenPeripheralCore: compact declarations for the supported
 * source-compatibility profile; not an unmodified upstream header.
 * Compact CMSIS-Driver common API surface derived from Arm CMSIS-Driver.
 */
#ifndef DRIVER_COMMON_H_
#define DRIVER_COMMON_H_
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define ARM_DRIVER_VERSION_MAJOR_MINOR(major, minor) \
    ((uint16_t)((((uint16_t)(major)) << 8) | ((uint16_t)(minor))))
typedef struct _ARM_DRIVER_VERSION {
    uint16_t api;
    uint16_t drv;
} ARM_DRIVER_VERSION;
#define ARM_DRIVER_OK                  0
#define ARM_DRIVER_ERROR              -1
#define ARM_DRIVER_ERROR_BUSY         -2
#define ARM_DRIVER_ERROR_TIMEOUT      -3
#define ARM_DRIVER_ERROR_UNSUPPORTED  -4
#define ARM_DRIVER_ERROR_PARAMETER    -5
#define ARM_DRIVER_ERROR_SPECIFIC     -6
typedef enum _ARM_POWER_STATE {
    ARM_POWER_OFF = 0,
    ARM_POWER_LOW = 1,
    ARM_POWER_FULL = 2
} ARM_POWER_STATE;
#endif

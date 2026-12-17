/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2013-2020 ARM Limited. All rights reserved.
 * Modified for OpenPeripheralCore: compact declarations for the supported
 * source-compatibility profile; not an unmodified upstream header.
 * Compact source-compatible CMSIS-Driver I2C API surface.
 */
#ifndef DRIVER_I2C_H_
#define DRIVER_I2C_H_
#ifdef __cplusplus
extern "C" {
#endif
#include "Driver_Common.h"
#define ARM_I2C_API_VERSION ARM_DRIVER_VERSION_MAJOR_MINOR(2, 4)
#define _ARM_Driver_I2C_(n) Driver_I2C##n
#define ARM_Driver_I2C_(n) _ARM_Driver_I2C_(n)
#define ARM_I2C_OWN_ADDRESS             0x01UL
#define ARM_I2C_BUS_SPEED               0x02UL
#define ARM_I2C_BUS_CLEAR               0x03UL
#define ARM_I2C_ABORT_TRANSFER          0x04UL
#define ARM_I2C_BUS_SPEED_STANDARD      0x01UL
#define ARM_I2C_BUS_SPEED_FAST          0x02UL
#define ARM_I2C_BUS_SPEED_FAST_PLUS     0x03UL
#define ARM_I2C_BUS_SPEED_HIGH          0x04UL
#define ARM_I2C_ADDRESS_10BIT           0x0400UL
#define ARM_I2C_ADDRESS_GC              0x8000UL
#define ARM_I2C_EVENT_TRANSFER_DONE       (1UL << 0)
#define ARM_I2C_EVENT_TRANSFER_INCOMPLETE (1UL << 1)
#define ARM_I2C_EVENT_SLAVE_TRANSMIT      (1UL << 2)
#define ARM_I2C_EVENT_SLAVE_RECEIVE       (1UL << 3)
#define ARM_I2C_EVENT_ADDRESS_NACK        (1UL << 4)
#define ARM_I2C_EVENT_GENERAL_CALL        (1UL << 5)
#define ARM_I2C_EVENT_ARBITRATION_LOST    (1UL << 6)
#define ARM_I2C_EVENT_BUS_ERROR           (1UL << 7)
#define ARM_I2C_EVENT_BUS_CLEAR           (1UL << 8)
/*
 * CMSIS represents status/capability values as 32-bit bit-field aggregates.
 * XC8 only accepts small unsigned-int bit-fields, so the reserved area is
 * divided into byte-sized pieces. Public field names and source use remain the
 * same; this compact profile does not claim a binary CMSIS ABI on non-Arm MCUs.
 */
typedef struct _ARM_I2C_STATUS {
    unsigned int busy : 1;
    unsigned int mode : 1;
    unsigned int direction : 1;
    unsigned int general_call : 1;
    unsigned int arbitration_lost : 1;
    unsigned int bus_error : 1;
    unsigned int reserved : 2;
    unsigned int reserved2 : 8;
    unsigned int reserved3 : 8;
    unsigned int reserved4 : 8;
} ARM_I2C_STATUS;
typedef void (*ARM_I2C_SignalEvent_t)(uint32_t event);
typedef struct _ARM_I2C_CAPABILITIES {
    unsigned int address_10_bit : 1;
    unsigned int reserved : 7;
    unsigned int reserved2 : 8;
    unsigned int reserved3 : 8;
    unsigned int reserved4 : 8;
} ARM_I2C_CAPABILITIES;
typedef struct _ARM_DRIVER_I2C {
    ARM_DRIVER_VERSION (*GetVersion)(void);
    ARM_I2C_CAPABILITIES (*GetCapabilities)(void);
    int32_t (*Initialize)(ARM_I2C_SignalEvent_t cb_event);
    int32_t (*Uninitialize)(void);
    int32_t (*PowerControl)(ARM_POWER_STATE state);
    int32_t (*MasterTransmit)(uint32_t addr, const uint8_t *data, uint32_t num, bool xfer_pending);
    int32_t (*MasterReceive)(uint32_t addr, uint8_t *data, uint32_t num, bool xfer_pending);
    int32_t (*SlaveTransmit)(const uint8_t *data, uint32_t num);
    int32_t (*SlaveReceive)(uint8_t *data, uint32_t num);
    int32_t (*GetDataCount)(void);
    int32_t (*Control)(uint32_t control, uint32_t arg);
    ARM_I2C_STATUS (*GetStatus)(void);
} const ARM_DRIVER_I2C;
extern ARM_DRIVER_I2C Driver_I2C0;
#ifdef __cplusplus
}
#endif
#endif

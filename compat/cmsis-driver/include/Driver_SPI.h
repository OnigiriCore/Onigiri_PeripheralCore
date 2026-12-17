/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2013-2020 ARM Limited. All rights reserved.
 * Modified for OpenPeripheralCore: compact declarations for the supported
 * source-compatibility profile; not an unmodified upstream header.
 * Compact source-compatible CMSIS-Driver SPI API surface.
 */
#ifndef DRIVER_SPI_H_
#define DRIVER_SPI_H_
#ifdef __cplusplus
extern "C" {
#endif
#include "Driver_Common.h"
#define ARM_SPI_API_VERSION ARM_DRIVER_VERSION_MAJOR_MINOR(2, 3)
#define _ARM_Driver_SPI_(n) Driver_SPI##n
#define ARM_Driver_SPI_(n) _ARM_Driver_SPI_(n)
#define ARM_SPI_CONTROL_Pos             0u
#define ARM_SPI_CONTROL_Msk             (0xFFUL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_MODE_INACTIVE           (0x00UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_MODE_MASTER             (0x01UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_MODE_SLAVE              (0x02UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_FRAME_FORMAT_Pos        8u
#define ARM_SPI_FRAME_FORMAT_Msk        (7UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_CPOL0_CPHA0             (0UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_CPOL0_CPHA1             (1UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_CPOL1_CPHA0             (2UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_CPOL1_CPHA1             (3UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_TI_SSI                  (4UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_MICROWIRE               (5UL << ARM_SPI_FRAME_FORMAT_Pos)
#define ARM_SPI_DATA_BITS_Pos           12u
#define ARM_SPI_DATA_BITS_Msk           (0x3FUL << ARM_SPI_DATA_BITS_Pos)
#define ARM_SPI_DATA_BITS(n)            ((((uint32_t)(n)) & 0x3FUL) << ARM_SPI_DATA_BITS_Pos)
#define ARM_SPI_BIT_ORDER_Pos           18u
#define ARM_SPI_BIT_ORDER_Msk           (1UL << ARM_SPI_BIT_ORDER_Pos)
#define ARM_SPI_MSB_LSB                 (0UL << ARM_SPI_BIT_ORDER_Pos)
#define ARM_SPI_LSB_MSB                 (1UL << ARM_SPI_BIT_ORDER_Pos)
#define ARM_SPI_SS_MASTER_MODE_Pos      19u
#define ARM_SPI_SS_MASTER_MODE_Msk      (3UL << ARM_SPI_SS_MASTER_MODE_Pos)
#define ARM_SPI_SS_MASTER_UNUSED        (0UL << ARM_SPI_SS_MASTER_MODE_Pos)
#define ARM_SPI_SS_MASTER_SW            (1UL << ARM_SPI_SS_MASTER_MODE_Pos)
#define ARM_SPI_SS_MASTER_HW_OUTPUT     (2UL << ARM_SPI_SS_MASTER_MODE_Pos)
#define ARM_SPI_SS_MASTER_HW_INPUT      (3UL << ARM_SPI_SS_MASTER_MODE_Pos)
#define ARM_SPI_SET_BUS_SPEED           (0x10UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_GET_BUS_SPEED           (0x11UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_SET_DEFAULT_TX_VALUE    (0x12UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_CONTROL_SS              (0x13UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_ABORT_TRANSFER          (0x14UL << ARM_SPI_CONTROL_Pos)
#define ARM_SPI_SS_INACTIVE             0UL
#define ARM_SPI_SS_ACTIVE               1UL
#define ARM_SPI_ERROR_MODE              (ARM_DRIVER_ERROR_SPECIFIC - 1)
#define ARM_SPI_ERROR_FRAME_FORMAT      (ARM_DRIVER_ERROR_SPECIFIC - 2)
#define ARM_SPI_ERROR_DATA_BITS         (ARM_DRIVER_ERROR_SPECIFIC - 3)
#define ARM_SPI_ERROR_BIT_ORDER         (ARM_DRIVER_ERROR_SPECIFIC - 4)
#define ARM_SPI_ERROR_SS_MODE           (ARM_DRIVER_ERROR_SPECIFIC - 5)
#define ARM_SPI_EVENT_TRANSFER_COMPLETE (1UL << 0)
#define ARM_SPI_EVENT_DATA_LOST         (1UL << 1)
#define ARM_SPI_EVENT_MODE_FAULT        (1UL << 2)
/* See Driver_I2C.h for the non-Arm/XC8 bit-field rationale. */
typedef struct _ARM_SPI_STATUS {
    unsigned int busy : 1;
    unsigned int data_lost : 1;
    unsigned int mode_fault : 1;
    unsigned int reserved : 5;
    unsigned int reserved2 : 8;
    unsigned int reserved3 : 8;
    unsigned int reserved4 : 8;
} ARM_SPI_STATUS;
typedef void (*ARM_SPI_SignalEvent_t)(uint32_t event);
typedef struct _ARM_SPI_CAPABILITIES {
    unsigned int simplex : 1;
    unsigned int ti_ssi : 1;
    unsigned int microwire : 1;
    unsigned int event_mode_fault : 1;
    unsigned int reserved : 4;
    unsigned int reserved2 : 8;
    unsigned int reserved3 : 8;
    unsigned int reserved4 : 8;
} ARM_SPI_CAPABILITIES;
typedef struct _ARM_DRIVER_SPI {
    ARM_DRIVER_VERSION (*GetVersion)(void);
    ARM_SPI_CAPABILITIES (*GetCapabilities)(void);
    int32_t (*Initialize)(ARM_SPI_SignalEvent_t cb_event);
    int32_t (*Uninitialize)(void);
    int32_t (*PowerControl)(ARM_POWER_STATE state);
    int32_t (*Send)(const void *data, uint32_t num);
    int32_t (*Receive)(void *data, uint32_t num);
    int32_t (*Transfer)(const void *data_out, void *data_in, uint32_t num);
    uint32_t (*GetDataCount)(void);
    int32_t (*Control)(uint32_t control, uint32_t arg);
    ARM_SPI_STATUS (*GetStatus)(void);
} const ARM_DRIVER_SPI;
extern ARM_DRIVER_SPI Driver_SPI0;
#ifdef __cplusplus
}
#endif
#endif

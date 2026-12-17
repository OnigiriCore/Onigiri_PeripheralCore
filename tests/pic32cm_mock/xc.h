#ifndef PIC32CM_MOCK_XC_H
#define PIC32CM_MOCK_XC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    volatile uint32_t SERCOM_CTRLA;
    volatile uint32_t SERCOM_CTRLB;
    volatile uint8_t reserved0[4];
    volatile uint8_t SERCOM_BAUD;
    volatile uint8_t reserved1[7];
    volatile uint8_t SERCOM_INTENCLR;
    volatile uint8_t reserved2;
    volatile uint8_t SERCOM_INTENSET;
    volatile uint8_t reserved3;
    volatile uint8_t SERCOM_INTFLAG;
    volatile uint8_t reserved4;
    volatile uint16_t SERCOM_STATUS;
    volatile uint32_t SERCOM_SYNCBUSY;
    volatile uint8_t reserved5[8];
    volatile uint32_t SERCOM_DATA;
} sercom_spi_registers_t;

typedef struct {
    volatile uint32_t SERCOM_CTRLA;
    volatile uint32_t SERCOM_CTRLB;
    volatile uint8_t reserved0[4];
    volatile uint32_t SERCOM_BAUD;
    volatile uint8_t reserved1[4];
    volatile uint8_t SERCOM_INTENCLR;
    volatile uint8_t reserved2;
    volatile uint8_t SERCOM_INTENSET;
    volatile uint8_t reserved3;
    volatile uint8_t SERCOM_INTFLAG;
    volatile uint8_t reserved4;
    volatile uint16_t SERCOM_STATUS;
    volatile uint32_t SERCOM_SYNCBUSY;
    volatile uint8_t reserved5[4];
    volatile uint32_t SERCOM_ADDR;
    volatile uint8_t SERCOM_DATA;
} sercom_i2cm_registers_t;

typedef union {
    sercom_spi_registers_t SPI;
    sercom_i2cm_registers_t I2CM;
} sercom_registers_t;

#define SERCOM_SPI_CTRLA_ENABLE_Msk UINT32_C(0x00000002)
#define SERCOM_SPI_CTRLA_MODE_SPI_MASTER UINT32_C(0x0000000C)
#define SERCOM_SPI_CTRLA_DOPO_PAD0 UINT32_C(0x00000000)
#define SERCOM_SPI_CTRLA_DIPO_PAD2 UINT32_C(0x00200000)
#define SERCOM_SPI_CTRLA_CPOL_IDLE_LOW UINT32_C(0x00000000)
#define SERCOM_SPI_CTRLA_CPOL_IDLE_HIGH UINT32_C(0x20000000)
#define SERCOM_SPI_CTRLA_CPHA_LEADING_EDGE UINT32_C(0x00000000)
#define SERCOM_SPI_CTRLA_CPHA_TRAILING_EDGE UINT32_C(0x10000000)
#define SERCOM_SPI_CTRLA_DORD_MSB UINT32_C(0x00000000)
#define SERCOM_SPI_CTRLA_DORD_LSB UINT32_C(0x40000000)
#define SERCOM_SPI_CTRLB_CHSIZE_8_BIT UINT32_C(0x00000000)
#define SERCOM_SPI_CTRLB_RXEN_Msk UINT32_C(0x00020000)
#define SERCOM_SPI_BAUD_BAUD(value) ((uint8_t)(value))
#define SERCOM_SPI_INTFLAG_DRE_Msk UINT8_C(0x01)
#define SERCOM_SPI_INTFLAG_TXC_Msk UINT8_C(0x02)
#define SERCOM_SPI_INTFLAG_RXC_Msk UINT8_C(0x04)
#define SERCOM_SPI_INTFLAG_ERROR_Msk UINT8_C(0x80)
#define SERCOM_SPI_INTFLAG_Msk UINT8_C(0x87)
#define SERCOM_SPI_STATUS_BUFOVF_Msk UINT16_C(0x0004)

#define SERCOM_I2CM_CTRLA_ENABLE_Msk UINT32_C(0x00000002)
#define SERCOM_I2CM_CTRLA_MODE_I2C_MASTER UINT32_C(0x00000014)
#define SERCOM_I2CM_CTRLA_SDAHOLD_75NS UINT32_C(0x00100000)
#define SERCOM_I2CM_CTRLA_SPEED_SM UINT32_C(0x00000000)
#define SERCOM_I2CM_CTRLB_SMEN_Msk UINT32_C(0x00000100)
#define SERCOM_I2CM_CTRLB_ACKACT_Msk UINT32_C(0x00040000)
#define SERCOM_I2CM_CTRLB_CMD_Pos 16u
#define SERCOM_I2CM_CTRLB_CMD_Msk UINT32_C(0x00030000)
#define SERCOM_I2CM_CTRLB_CMD(value) \
    (((uint32_t)(value) << SERCOM_I2CM_CTRLB_CMD_Pos) & \
     SERCOM_I2CM_CTRLB_CMD_Msk)
#define SERCOM_I2CM_BAUD_BAUD(value) ((uint32_t)(value))
#define SERCOM_I2CM_ADDR_ADDR(value) ((uint32_t)(value))
#define SERCOM_I2CM_INTFLAG_MB_Msk UINT8_C(0x01)
#define SERCOM_I2CM_INTFLAG_SB_Msk UINT8_C(0x02)
#define SERCOM_I2CM_INTFLAG_ERROR_Msk UINT8_C(0x80)
#define SERCOM_I2CM_INTFLAG_Msk UINT8_C(0x83)
#define SERCOM_I2CM_STATUS_BUSERR_Msk UINT16_C(0x0001)
#define SERCOM_I2CM_STATUS_ARBLOST_Msk UINT16_C(0x0002)
#define SERCOM_I2CM_STATUS_RXNACK_Msk UINT16_C(0x0004)
#define SERCOM_I2CM_STATUS_BUSSTATE_Pos 4u
#define SERCOM_I2CM_STATUS_BUSSTATE_Msk UINT16_C(0x0030)
#define SERCOM_I2CM_STATUS_BUSSTATE(value) \
    (((uint16_t)(value) << SERCOM_I2CM_STATUS_BUSSTATE_Pos) & \
     SERCOM_I2CM_STATUS_BUSSTATE_Msk)

void p32_mock_hook(unsigned event);
#define P32_HAL_TEST_HOOK(event) p32_mock_hook((unsigned)(event))

#endif

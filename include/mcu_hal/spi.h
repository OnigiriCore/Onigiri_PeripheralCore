#ifndef MCU_HAL_SPI_H
#define MCU_HAL_SPI_H
#include <stddef.h>
#include <stdint.h>
#include "gpio.h"
#include "status.h"
#include "time.h"

typedef enum { MCU_HAL_SPI_MODE0=0, MCU_HAL_SPI_MODE1=1, MCU_HAL_SPI_MODE2=2, MCU_HAL_SPI_MODE3=3 } mcu_hal_spi_mode_t;
typedef enum { MCU_HAL_SPI_MSB_FIRST=0, MCU_HAL_SPI_LSB_FIRST=1 } mcu_hal_spi_bit_order_t;
typedef enum { MCU_HAL_SPI_CS_SOFTWARE=0, MCU_HAL_SPI_CS_HARDWARE=1, MCU_HAL_SPI_CS_EXTERNAL=2 } mcu_hal_spi_cs_owner_t;

typedef struct {
    uint32_t frequency_hz;
    mcu_hal_spi_mode_t mode;
    mcu_hal_spi_bit_order_t bit_order;
    mcu_hal_spi_cs_owner_t cs_owner;
    mcu_hal_gpio_t chip_select; /* Required for software-CS ownership. */
    mcu_hal_tick_t timeout_ticks; /* Whole-transaction deadline. */
} mcu_hal_spi_config_t;

typedef struct {
    const uint8_t *tx;
    uint8_t *rx;
    size_t length;
    uint8_t fill_byte;
} mcu_hal_spi_transfer_t;

mcu_hal_status_t mcu_hal_spi_open(uint8_t bus, const mcu_hal_spi_config_t *cfg);
mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus, const mcu_hal_spi_transfer_t *xfer);
void mcu_hal_spi_close(uint8_t bus);
#endif

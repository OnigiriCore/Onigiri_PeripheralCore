#include <stdbool.h>
#include <stdint.h>

#include "mcu_hal_cmsis_driver.h"

/* Implement these three functions in the selected board startup layer. */
extern mcu_hal_tick_t board_monotonic_ticks(void);
extern mcu_hal_status_t board_spi_select(bool asserted, void *context);
extern void application_handle_error(int32_t status);

static void spi_event(uint32_t event)
{
    (void)event;
}

static void i2c_event(uint32_t event)
{
    (void)event;
}

void arm_migration_cmsis_example(void)
{
    const mcu_hal_time_source_t time_source = {
        board_monotonic_ticks,
        100u,
    };
    const mcu_hal_cmsis_spi_binding_t spi_binding = {
        0u,
        100u,
        board_spi_select,
        NULL,
    };
    const mcu_hal_cmsis_i2c_binding_t i2c_binding = {
        0u,
        100u,
    };
    uint8_t tx[2] = { UINT8_C(0x9F), 0u };
    uint8_t rx[2] = { 0u, 0u };
    uint8_t reg = UINT8_C(0x10);
    uint8_t value = 0u;
    int32_t status;

    (void)mcu_hal_time_bind(&time_source);
    mcu_hal_cmsis_reset();
    (void)mcu_hal_cmsis_spi0_bind(&spi_binding);
    (void)mcu_hal_cmsis_i2c0_bind(&i2c_binding);

    status = Driver_SPI0.Initialize(spi_event);
    status |= Driver_SPI0.PowerControl(ARM_POWER_FULL);
    status |= Driver_SPI0.Control(
        ARM_SPI_MODE_MASTER |
        ARM_SPI_CPOL0_CPHA0 |
        ARM_SPI_DATA_BITS(8) |
        ARM_SPI_MSB_LSB |
        ARM_SPI_SS_MASTER_SW,
        UINT32_C(1000000));
    status |= Driver_SPI0.Control(
        ARM_SPI_CONTROL_SS,
        ARM_SPI_SS_ACTIVE);
    status |= Driver_SPI0.Transfer(tx, rx, 2u);
    status |= Driver_SPI0.Control(
        ARM_SPI_CONTROL_SS,
        ARM_SPI_SS_INACTIVE);

    status |= Driver_I2C0.Initialize(i2c_event);
    status |= Driver_I2C0.PowerControl(ARM_POWER_FULL);
    status |= Driver_I2C0.Control(
        ARM_I2C_BUS_SPEED,
        ARM_I2C_BUS_SPEED_FAST);
    /* The staged transmit plus receive becomes one repeated-START transfer. */
    status |= Driver_I2C0.MasterTransmit(
        UINT32_C(0x50),
        &reg,
        1u,
        true);
    status |= Driver_I2C0.MasterReceive(
        UINT32_C(0x50),
        &value,
        1u,
        false);

    if (status != ARM_DRIVER_OK) {
        application_handle_error(status);
    }
}

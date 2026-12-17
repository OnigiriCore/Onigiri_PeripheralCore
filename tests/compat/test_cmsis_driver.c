#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "mcu_hal_cmsis_driver.h"
#include "mcu_hal/time.h"
#include "mock_native.h"

static mcu_hal_tick_t s_tick;
static unsigned s_spi_events;
static unsigned s_i2c_events;
static unsigned s_ss_calls;
static bool s_ss_asserted;

static mcu_hal_tick_t fake_now(void)
{
    return s_tick++;
}

static void spi_event(uint32_t event)
{
    s_spi_events |= event;
}

static void i2c_event(uint32_t event)
{
    s_i2c_events |= event;
}

static mcu_hal_status_t set_ss(bool asserted, void *context)
{
    bool *last = (bool *)context;
    ++s_ss_calls;
    *last = asserted;
    s_ss_asserted = asserted;
    return MCU_HAL_OK;
}

static void fixture(void)
{
    const mcu_hal_time_source_t time_source = { fake_now, 100u };

    mcu_hal_time_unbind();
    mock_native_reset();
    mcu_hal_cmsis_reset();
    s_tick = 0u;
    s_spi_events = 0u;
    s_i2c_events = 0u;
    s_ss_calls = 0u;
    s_ss_asserted = false;
    assert(mcu_hal_time_bind(&time_source) == MCU_HAL_OK);
}

static void test_spi(void)
{
    mcu_hal_cmsis_spi_binding_t binding = {
        0u,
        20u,
        set_ss,
        &s_ss_asserted,
    };
    uint8_t tx[2] = { UINT8_C(0x11), UINT8_C(0x22) };
    uint8_t rx[2] = { 0u, 0u };
    const uint32_t control =
        ARM_SPI_MODE_MASTER |
        ARM_SPI_CPOL0_CPHA0 |
        ARM_SPI_DATA_BITS(8) |
        ARM_SPI_MSB_LSB |
        ARM_SPI_SS_MASTER_SW;

    fixture();
    assert(mcu_hal_cmsis_spi0_bind(&binding) == MCU_HAL_OK);
    assert(Driver_SPI0.Initialize(spi_event) == ARM_DRIVER_OK);
    assert(Driver_SPI0.PowerControl(ARM_POWER_FULL) == ARM_DRIVER_OK);
    assert(Driver_SPI0.Control(control, UINT32_C(1000000)) ==
           ARM_DRIVER_OK);
    assert(mock_native.spi_config.cs_owner == MCU_HAL_SPI_CS_EXTERNAL);
    assert(mock_native.spi_config.frequency_hz == UINT32_C(1000000));
    assert(mock_native.spi_config.mode == MCU_HAL_SPI_MODE0);

    assert(Driver_SPI0.Control(
               ARM_SPI_CONTROL_SS,
               ARM_SPI_SS_ACTIVE) == ARM_DRIVER_OK);
    assert(s_ss_calls == 1u && s_ss_asserted);
    assert(Driver_SPI0.Transfer(tx, rx, 2u) == ARM_DRIVER_OK);
    assert(mock_native.spi_transfer_calls == 1u);
    assert(mock_native.spi_tx[0] == tx[0]);
    assert(rx[0] == UINT8_C(0xA5));
    assert(Driver_SPI0.GetDataCount() == 2u);
    assert((s_spi_events & ARM_SPI_EVENT_TRANSFER_COMPLETE) != 0u);
    assert(Driver_SPI0.Control(
               ARM_SPI_CONTROL_SS,
               ARM_SPI_SS_INACTIVE) == ARM_DRIVER_OK);
    assert(!s_ss_asserted);

    mock_native.spi_open_status = MCU_HAL_ENOTSUP;
    assert(Driver_SPI0.Control(
               (control & ~ARM_SPI_BIT_ORDER_Msk) | ARM_SPI_LSB_MSB,
               UINT32_C(1000000)) == ARM_SPI_ERROR_BIT_ORDER);
    assert(mcu_hal_cmsis_last_status() == MCU_HAL_ENOTSUP);
}

static void test_i2c(void)
{
    const mcu_hal_cmsis_i2c_binding_t binding = { 0u, 30u };
    const uint8_t reg = UINT8_C(0x10);
    uint8_t data[2] = { 0u, 0u };

    fixture();
    assert(mcu_hal_cmsis_i2c0_bind(&binding) == MCU_HAL_OK);
    assert(Driver_I2C0.Initialize(i2c_event) == ARM_DRIVER_OK);
    assert(Driver_I2C0.PowerControl(ARM_POWER_FULL) == ARM_DRIVER_OK);
    assert(Driver_I2C0.Control(
               ARM_I2C_BUS_SPEED,
               ARM_I2C_BUS_SPEED_FAST) == ARM_DRIVER_OK);
    assert(mock_native.i2c_config.frequency_hz == UINT32_C(400000));

    assert(Driver_I2C0.MasterTransmit(
               UINT32_C(0x50),
               &reg,
               1u,
               true) == ARM_DRIVER_OK);
    assert(mock_native.i2c_transfer_calls == 0u);
    assert(Driver_I2C0.MasterReceive(
               UINT32_C(0x50),
               data,
               2u,
               false) == ARM_DRIVER_OK);
    assert(mock_native.i2c_transfer_calls == 1u);
    assert(mock_native.i2c_address == UINT16_C(0x50));
    assert(mock_native.i2c_write_length == 1u);
    assert(mock_native.i2c_write[0] == reg);
    assert(mock_native.i2c_read_length == 2u);
    assert(data[0] == UINT8_C(0x5A));
    assert((s_i2c_events & ARM_I2C_EVENT_TRANSFER_DONE) != 0u);

    assert(Driver_I2C0.MasterReceive(
               ARM_I2C_ADDRESS_10BIT | UINT32_C(0x50),
               data,
               1u,
               false) == ARM_DRIVER_ERROR_UNSUPPORTED);
    assert(mcu_hal_cmsis_last_status() == MCU_HAL_ENOTSUP);
    assert(Driver_I2C0.MasterTransmit(ARM_I2C_ADDRESS_GC, &reg, 1u, true) ==
           ARM_DRIVER_ERROR_UNSUPPORTED);
    assert(Driver_I2C0.MasterTransmit(0u, &reg, 1u, true) ==
           ARM_DRIVER_ERROR_PARAMETER);
    assert(mock_native.i2c_transfer_calls == 1u);
    assert(Driver_I2C0.MasterTransmit(UINT32_C(0x50), &reg, 1u, true) ==
           ARM_DRIVER_OK);
    assert(Driver_I2C0.PowerControl(ARM_POWER_OFF) == ARM_DRIVER_OK);
    assert(Driver_I2C0.MasterTransmit(UINT32_C(0x50), &reg, 1u, true) ==
           ARM_DRIVER_ERROR);
    assert(Driver_I2C0.PowerControl(ARM_POWER_FULL) == ARM_DRIVER_OK);
    assert(Driver_I2C0.MasterReceive(UINT32_C(0x50), data, 1u, false) ==
           ARM_DRIVER_OK);
    assert(mock_native.i2c_write_length == 0u);
    assert(Driver_I2C0.Control(ARM_I2C_BUS_CLEAR, 0u) ==
           ARM_DRIVER_ERROR_UNSUPPORTED);
}

static void test_gpio(void)
{
    const ARM_GPIO_Pin_t pin = UINT32_C(0x1234);

    fixture();
    assert(Driver_GPIO0.Setup(pin, NULL) == ARM_DRIVER_OK);
    assert(Driver_GPIO0.SetDirection(pin, ARM_GPIO_OUTPUT) ==
           ARM_DRIVER_OK);
    assert(Driver_GPIO0.SetOutputMode(pin, ARM_GPIO_OPEN_DRAIN) ==
           ARM_DRIVER_OK);
    assert(Driver_GPIO0.SetPullResistor(pin, ARM_GPIO_PULL_UP) ==
           ARM_DRIVER_OK);
    assert(mock_native.gpio_token == (mcu_hal_gpio_t)pin);
    assert(mock_native.gpio_config.direction == MCU_HAL_GPIO_OUTPUT);
    assert(mock_native.gpio_config.drive == MCU_HAL_GPIO_OPEN_DRAIN);
    assert(mock_native.gpio_config.pull_up);

    Driver_GPIO0.SetOutput(pin, 1u);
    assert(mcu_hal_cmsis_last_status() == MCU_HAL_OK);
    assert(Driver_GPIO0.GetInput(pin) == 1u);
    assert(Driver_GPIO0.SetPullResistor(pin, ARM_GPIO_PULL_DOWN) ==
           ARM_DRIVER_ERROR_UNSUPPORTED);
    assert(Driver_GPIO0.SetEventTrigger(
               pin,
               ARM_GPIO_TRIGGER_RISING_EDGE) ==
           ARM_DRIVER_ERROR_UNSUPPORTED);
}

int main(void)
{
    test_spi();
    test_i2c();
    test_gpio();
    puts("CMSIS-Driver compatibility tests: PASS");
    return 0;
}

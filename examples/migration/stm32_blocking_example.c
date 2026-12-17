#include <stdint.h>
#include <string.h>

#include "stm32f4xx_hal.h"

extern mcu_hal_tick_t board_monotonic_ticks(void);
extern void application_handle_error(HAL_StatusTypeDef status);

void arm_migration_stm32_example(void)
{
    const mcu_hal_time_source_t time_source = {
        board_monotonic_ticks,
        100u,
    };
    SPI_HandleTypeDef spi;
    const mcu_hal_stm32_i2c_binding_t i2c_binding = {
        0u,
        UINT32_C(400000),
        100u,
    };
    I2C_HandleTypeDef i2c;
    GPIO_InitTypeDef gpio;
    uint8_t tx[2] = { UINT8_C(0x9F), 0u };
    uint8_t rx[2] = { 0u, 0u };
    uint8_t value = 0u;
    HAL_StatusTypeDef status;

    (void)mcu_hal_time_bind(&time_source);
    (void)HAL_Init();

    /* One-time board mapping; application calls below keep STM32 names. */
    (void)mcu_hal_stm32_gpio_bind(
        GPIOA,
        GPIO_PIN_4,
        (mcu_hal_gpio_t)UINT16_C(0x0104),
        MCU_HAL_STM32_GPIO_GENERIC);
    (void)mcu_hal_stm32_clock_bind(SPI1, UINT32_C(8000000));
    (void)mcu_hal_stm32_i2c_bind(I2C1, &i2c_binding);

    memset(&gpio, 0, sizeof(gpio));
    gpio.Pin = GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

    memset(&spi, 0, sizeof(spi));
    spi.Instance = SPI1;
    spi.Init.Mode = SPI_MODE_MASTER;
    spi.Init.Direction = SPI_DIRECTION_2LINES;
    spi.Init.DataSize = SPI_DATASIZE_8BIT;
    spi.Init.CLKPolarity = SPI_POLARITY_LOW;
    spi.Init.CLKPhase = SPI_PHASE_1EDGE;
    spi.Init.NSS = SPI_NSS_SOFT;
    spi.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    spi.Init.FirstBit = SPI_FIRSTBIT_MSB;
    spi.Init.TIMode = SPI_TIMODE_DISABLE;
    spi.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;

    status = HAL_SPI_Init(&spi);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    status = status == HAL_OK ?
        HAL_SPI_TransmitReceive(&spi, tx, rx, 2u, 10u) : status;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

    memset(&i2c, 0, sizeof(i2c));
    i2c.Instance = I2C1;
    i2c.Init.ClockSpeed = UINT32_C(400000);
    i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    status = status == HAL_OK ? HAL_I2C_Init(&i2c) : status;
    status = status == HAL_OK ?
        HAL_I2C_Mem_Read(
            &i2c,
            (uint16_t)(UINT16_C(0x50) << 1),
            UINT16_C(0x10),
            I2C_MEMADD_SIZE_8BIT,
            &value,
            1u,
            10u) : status;

    if (status != HAL_OK) {
        application_handle_error(status);
    }
}

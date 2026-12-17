/* Regression of the actual compatibility implementation, not extracted copies. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "stm32_hal_compat.h"

#ifndef MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS
#define MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS 0
#endif

static unsigned writes, configs, reads;
static unsigned fail_token;
static bool levels[8];

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin, const mcu_hal_gpio_config_t *cfg)
{
    assert(pin < 8u);
    ++configs;
    levels[pin] = cfg->initial_level;
    return MCU_HAL_OK;
}
mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
    assert(pin < 8u);
    ++writes;
    if (pin == fail_token) return MCU_HAL_EIO;
    levels[pin] = level;
    return MCU_HAL_OK;
}
mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
    assert(pin < 8u);
    ++reads;
    if (pin == fail_token) return MCU_HAL_EIO;
    *level = levels[pin];
    return MCU_HAL_OK;
}
static void setup(void)
{
    mcu_hal_stm32_reset();
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK);
    memset(levels, 0, sizeof(levels));
    writes = configs = reads = 0u;
    fail_token = 99u;
    assert(mcu_hal_stm32_gpio_bind(GPIOA, GPIO_PIN_0, 1u, MCU_HAL_STM32_GPIO_GENERIC) == MCU_HAL_OK);
    assert(mcu_hal_stm32_gpio_bind(GPIOA, GPIO_PIN_1, 2u, MCU_HAL_STM32_GPIO_GENERIC) == MCU_HAL_OK);
    assert(mcu_hal_stm32_gpio_bind(GPIOA, GPIO_PIN_3, 3u, MCU_HAL_STM32_GPIO_PERIPHERAL) == MCU_HAL_OK);
}
static void outputs(void)
{
    GPIO_InitTypeDef init;
    memset(&init, 0, sizeof(init));
    init.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &init);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK);
    assert(configs == 2u);
}
int main(void)
{
    GPIO_InitTypeDef init;
    setup();
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK && writes == 0u);
    outputs();
    assert(levels[1] && !levels[2]);
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK && writes == 1u && !levels[1]);

    /* All deterministic binding/ownership errors must be detected before writes. */
    writes = 0u;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_2, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && writes == 0u);
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_2);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && writes == 0u);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_3, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EBUSY && writes == 0u);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, (GPIO_PinState)7);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && writes == 0u);
    HAL_GPIO_WritePin(NULL, GPIO_PIN_0, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && writes == 0u);
    HAL_GPIO_TogglePin(GPIOA, 0u);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && writes == 0u);

    setup();
    memset(&init, 0, sizeof(init));
    init.Pin = GPIO_PIN_0 | GPIO_PIN_2;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &init);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && configs == 0u);
    init.Pin = GPIO_PIN_0 | 0x10000u;
    HAL_GPIO_Init(GPIOA, &init);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL && configs == 0u);

    setup();
    outputs();
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1, GPIO_PIN_SET);
#if MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK && writes == 2u);
    assert(levels[1] && levels[2]);
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK && writes == 4u);
    assert(!levels[1] && !levels[2]);
    levels[2] = true;
    assert(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1) == GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK && reads == 2u);
    fail_token = 2u;
    assert(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1) == GPIO_PIN_RESET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EIO);
    levels[1] = levels[2] = false;
    writes = 0u;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_EIO && writes == 2u);
    assert(levels[1] && !levels[2]); /* No fabricated rollback or success. */
#else
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP && writes == 0u);
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP && writes == 0u);
    assert(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1) == GPIO_PIN_RESET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP && reads == 0u);
#endif
    puts("GPIO release regression PASS; physical HIL NOT_RUN");
    return 0;
}

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "stm32_hal_compat.h"

#ifndef MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS
#define MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS 0
#endif
#if MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS != 0 && MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS != 1
#error "MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS must be 0 or 1"
#endif

#if defined(__GNUC__)
#define MCU_HAL_STM32_WEAK __attribute__((weak))
#else
#define MCU_HAL_STM32_WEAK
#endif

#ifndef MCU_HAL_STM32_GPIO_BINDING_SLOTS
#define MCU_HAL_STM32_GPIO_BINDING_SLOTS 16u
#endif

#ifndef MCU_HAL_STM32_CLOCK_BINDING_SLOTS
#define MCU_HAL_STM32_CLOCK_BINDING_SLOTS 8u
#endif

#ifndef MCU_HAL_STM32_I2C_SLOTS
#define MCU_HAL_STM32_I2C_SLOTS 4u
#endif

#ifndef MCU_HAL_STM32_ADC_SLOTS
#define MCU_HAL_STM32_ADC_SLOTS 4u
#endif

#ifndef MCU_HAL_STM32_TIM_SLOTS
#define MCU_HAL_STM32_TIM_SLOTS 4u
#endif

#ifndef MCU_HAL_STM32_I2C_MEM_MAX
#define MCU_HAL_STM32_I2C_MEM_MAX 32u
#endif

typedef struct {
    bool used;
    GPIO_TypeDef *port;
    uint16_t pin;
    mcu_hal_gpio_t token;
    mcu_hal_stm32_gpio_role_t role;
    bool output_level;
    bool configured_output;
} gpio_binding_t;

typedef struct {
    bool used;
    const void *instance;
    uint32_t clock_hz;
} clock_binding_t;

typedef struct {
    bool used;
    I2C_TypeDef *instance;
    mcu_hal_stm32_i2c_binding_t binding;
} i2c_binding_t;

typedef struct {
    bool used;
    ADC_TypeDef *instance;
    mcu_hal_stm32_adc_binding_t binding;
} adc_binding_t;

typedef struct {
    bool used;
    TIM_TypeDef *instance;
    mcu_hal_stm32_tim_binding_t binding;
} tim_binding_t;

GPIO_TypeDef MCU_HAL_STM32_GPIOA = { 0u };
GPIO_TypeDef MCU_HAL_STM32_GPIOB = { 1u };
GPIO_TypeDef MCU_HAL_STM32_GPIOC = { 2u };
GPIO_TypeDef MCU_HAL_STM32_GPIOD = { 3u };
GPIO_TypeDef MCU_HAL_STM32_GPIOE = { 4u };
GPIO_TypeDef MCU_HAL_STM32_GPIOF = { 5u };
GPIO_TypeDef MCU_HAL_STM32_GPIOG = { 6u };
GPIO_TypeDef MCU_HAL_STM32_GPIOH = { 7u };
SPI_TypeDef MCU_HAL_STM32_SPI1 = { 0u };
SPI_TypeDef MCU_HAL_STM32_SPI2 = { 0u };
I2C_TypeDef MCU_HAL_STM32_I2C1 = { 0u };
ADC_TypeDef MCU_HAL_STM32_ADC1 = { 0u };
TIM_TypeDef MCU_HAL_STM32_TIM1 = { 0u };
TIM_TypeDef MCU_HAL_STM32_TIM3 = { 0u };
IWDG_TypeDef MCU_HAL_STM32_IWDG = { 0u };

static gpio_binding_t s_gpio[MCU_HAL_STM32_GPIO_BINDING_SLOTS];
static clock_binding_t s_clock[MCU_HAL_STM32_CLOCK_BINDING_SLOTS];
static i2c_binding_t s_i2c[MCU_HAL_STM32_I2C_SLOTS];
static adc_binding_t s_adc[MCU_HAL_STM32_ADC_SLOTS];
static tim_binding_t s_tim[MCU_HAL_STM32_TIM_SLOTS];
static mcu_hal_status_t s_last_status = MCU_HAL_OK;
static bool s_service_active;
static bool s_tick_valid;
static mcu_hal_tick_t s_tick_last_native;
static uint32_t s_tick_milliseconds;
static uint32_t s_tick_remainder_us;
static uint32_t s_tick_resolution;

typedef enum {
    STM32_PENDING_NONE = 0,
    STM32_PENDING_SPI_TX,
    STM32_PENDING_SPI_RX,
    STM32_PENDING_SPI_TXRX,
} stm32_pending_spi_kind_t;

typedef struct {
    stm32_pending_spi_kind_t kind;
    SPI_HandleTypeDef *handle;
    const uint8_t *tx;
    uint8_t *rx;
    uint16_t size;
} stm32_pending_spi_t;

typedef enum {
    STM32_PENDING_I2C_NONE = 0,
    STM32_PENDING_I2C_TX,
    STM32_PENDING_I2C_RX,
    STM32_PENDING_I2C_MEM_TX,
    STM32_PENDING_I2C_MEM_RX,
} stm32_pending_i2c_kind_t;

typedef struct {
    stm32_pending_i2c_kind_t kind;
    I2C_HandleTypeDef *handle;
    uint16_t address;
    uint16_t memory_address;
    uint16_t memory_address_size;
    const uint8_t *tx;
    uint8_t *rx;
    uint16_t size;
} stm32_pending_i2c_t;

typedef struct {
    bool pending;
    ADC_HandleTypeDef *handle;
} stm32_pending_adc_t;

static stm32_pending_spi_t s_pending_spi;
static stm32_pending_i2c_t s_pending_i2c;
static stm32_pending_adc_t s_pending_adc;

static HAL_StatusTypeDef map_status(mcu_hal_status_t status)
{
    s_last_status = status;

    switch (status) {
        case MCU_HAL_OK:
            return HAL_OK;
        case MCU_HAL_EBUSY:
            return HAL_BUSY;
        case MCU_HAL_ETIMEOUT:
            return HAL_TIMEOUT;
        default:
            return HAL_ERROR;
    }
}

void mcu_hal_stm32_reset(void)
{
    if (s_service_active || mcu_hal_stm32_service_pending()) {
        s_last_status = MCU_HAL_EBUSY;
        return;
    }
    s_tick_valid = false;
    memset(s_gpio, 0, sizeof(s_gpio));
    memset(s_clock, 0, sizeof(s_clock));
    memset(s_i2c, 0, sizeof(s_i2c));
    memset(s_adc, 0, sizeof(s_adc));
    memset(s_tim, 0, sizeof(s_tim));
    memset(&s_pending_spi, 0, sizeof(s_pending_spi));
    memset(&s_pending_i2c, 0, sizeof(s_pending_i2c));
    memset(&s_pending_adc, 0, sizeof(s_pending_adc));
    s_last_status = MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_stm32_last_status(void)
{
    return s_last_status;
}

mcu_hal_status_t mcu_hal_stm32_gpio_bind(
    GPIO_TypeDef *port,
    uint16_t pin,
    mcu_hal_gpio_t token,
    mcu_hal_stm32_gpio_role_t role)
{
    size_t index;

    if (port == NULL || pin == 0u ||
        (pin & (uint16_t)(pin - 1u)) != 0u ||
        role > MCU_HAL_STM32_GPIO_PERIPHERAL) {
        return MCU_HAL_EINVAL;
    }

    for (index = 0u; index < MCU_HAL_STM32_GPIO_BINDING_SLOTS; ++index) {
        if (!s_gpio[index].used ||
            (s_gpio[index].port == port && s_gpio[index].pin == pin)) {
            if (!s_gpio[index].used || s_gpio[index].token != token) {
                s_gpio[index].output_level = false;
                s_gpio[index].configured_output = false;
            }
            s_gpio[index].used = true;
            s_gpio[index].port = port;
            s_gpio[index].pin = pin;
            s_gpio[index].token = token;
            s_gpio[index].role = role;
            return MCU_HAL_OK;
        }
    }
    return MCU_HAL_EBUSY;
}

mcu_hal_status_t mcu_hal_stm32_clock_bind(
    const void *instance,
    uint32_t source_clock_hz)
{
    size_t index;

    if (instance == NULL || source_clock_hz == 0u) {
        return MCU_HAL_EINVAL;
    }

    for (index = 0u; index < MCU_HAL_STM32_CLOCK_BINDING_SLOTS; ++index) {
        if (!s_clock[index].used ||
            s_clock[index].instance == instance) {
            s_clock[index].used = true;
            s_clock[index].instance = instance;
            s_clock[index].clock_hz = source_clock_hz;
            return MCU_HAL_OK;
        }
    }
    return MCU_HAL_EBUSY;
}

mcu_hal_status_t mcu_hal_stm32_i2c_bind(
    I2C_TypeDef *instance,
    const mcu_hal_stm32_i2c_binding_t *binding)
{
    size_t index;

    if (instance == NULL || binding == NULL ||
        binding->frequency_hz == 0u ||
        !mcu_hal_timeout_is_valid(binding->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }

    for (index = 0u; index < MCU_HAL_STM32_I2C_SLOTS; ++index) {
        if (!s_i2c[index].used || s_i2c[index].instance == instance) {
            s_i2c[index].used = true;
            s_i2c[index].instance = instance;
            s_i2c[index].binding = *binding;
            return MCU_HAL_OK;
        }
    }
    return MCU_HAL_EBUSY;
}

mcu_hal_status_t mcu_hal_stm32_adc_bind(
    ADC_TypeDef *instance,
    const mcu_hal_stm32_adc_binding_t *binding)
{
    size_t index;

    if (instance == NULL || binding == NULL ||
        binding->reference_uv == 0u || binding->full_scale == 0u ||
        !mcu_hal_timeout_is_valid(binding->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }

    for (index = 0u; index < MCU_HAL_STM32_ADC_SLOTS; ++index) {
        if (!s_adc[index].used || s_adc[index].instance == instance) {
            s_adc[index].used = true;
            s_adc[index].instance = instance;
            s_adc[index].binding = *binding;
            return MCU_HAL_OK;
        }
    }
    return MCU_HAL_EBUSY;
}

mcu_hal_status_t mcu_hal_stm32_tim_bind(
    TIM_TypeDef *instance,
    const mcu_hal_stm32_tim_binding_t *binding)
{
    size_t index;

    if (instance == NULL || binding == NULL ||
        binding->source_clock_hz == 0u ||
        !mcu_hal_timeout_is_valid(binding->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }

    for (index = 0u; index < MCU_HAL_STM32_TIM_SLOTS; ++index) {
        if (!s_tim[index].used || s_tim[index].instance == instance) {
            s_tim[index].used = true;
            s_tim[index].instance = instance;
            s_tim[index].binding = *binding;
            return MCU_HAL_OK;
        }
    }
    return MCU_HAL_EBUSY;
}

static gpio_binding_t *find_gpio(
    GPIO_TypeDef *port,
    uint16_t pin)
{
    size_t index;

    for (index = 0u; index < MCU_HAL_STM32_GPIO_BINDING_SLOTS; ++index) {
        if (s_gpio[index].used && s_gpio[index].port == port &&
            s_gpio[index].pin == pin) {
            return &s_gpio[index];
        }
    }
    return NULL;
}

static uint32_t find_clock(const void *instance)
{
    size_t index;

    for (index = 0u; index < MCU_HAL_STM32_CLOCK_BINDING_SLOTS; ++index) {
        if (s_clock[index].used && s_clock[index].instance == instance) {
            return s_clock[index].clock_hz;
        }
    }
    return 0u;
}

static const mcu_hal_stm32_i2c_binding_t *find_i2c(
    I2C_TypeDef *instance)
{
    size_t index;

    for (index = 0u; index < MCU_HAL_STM32_I2C_SLOTS; ++index) {
        if (s_i2c[index].used && s_i2c[index].instance == instance) {
            return &s_i2c[index].binding;
        }
    }
    return NULL;
}

static const mcu_hal_stm32_adc_binding_t *find_adc(
    ADC_TypeDef *instance)
{
    size_t index;

    for (index = 0u; index < MCU_HAL_STM32_ADC_SLOTS; ++index) {
        if (s_adc[index].used && s_adc[index].instance == instance) {
            return &s_adc[index].binding;
        }
    }
    return NULL;
}

static const mcu_hal_stm32_tim_binding_t *find_tim(
    TIM_TypeDef *instance)
{
    size_t index;

    for (index = 0u; index < MCU_HAL_STM32_TIM_SLOTS; ++index) {
        if (s_tim[index].used && s_tim[index].instance == instance) {
            return &s_tim[index].binding;
        }
    }
    return NULL;
}

static mcu_hal_status_t milliseconds_to_ticks(
    uint32_t milliseconds,
    mcu_hal_tick_t *ticks)
{
    uint32_t resolution_us;
    uint64_t duration_us;
    uint64_t count;

    if (ticks == NULL || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }

    resolution_us = mcu_hal_time_resolution_us();
    if (resolution_us == 0u) {
        return MCU_HAL_ESTATE;
    }

    if (milliseconds == HAL_MAX_DELAY) {
        return MCU_HAL_ENOTSUP; /* Unbounded waits are outside the native contract. */
    }
    if (milliseconds == 0u) {
        return MCU_HAL_EINVAL;
    }

    duration_us = (uint64_t)milliseconds * UINT64_C(1000);
    count = (duration_us + resolution_us - 1u) / resolution_us;
    if (count == 0u) {
        count = 1u;
    }
    if (count > MCU_HAL_TIME_MAX_TIMEOUT_TICKS) {
        return MCU_HAL_ERANGE;
    }

    *ticks = (mcu_hal_tick_t)count;
    return MCU_HAL_OK;
}

HAL_StatusTypeDef HAL_Init(void)
{
    mcu_hal_stm32_reset();
    return map_status(s_last_status);
}

uint32_t HAL_GetTick(void)
{
    mcu_hal_tick_t now;
    uint32_t resolution;
    uint64_t elapsed_us;

    s_last_status = mcu_hal_time_now(&now);
    if (s_last_status != MCU_HAL_OK) {
        return 0u;
    }
    resolution = mcu_hal_time_resolution_us();
    if (!s_tick_valid) {
        elapsed_us = (uint64_t)now * resolution;
        s_tick_milliseconds = (uint32_t)(elapsed_us / UINT64_C(1000));
        s_tick_remainder_us = (uint32_t)(elapsed_us % UINT64_C(1000));
        s_tick_resolution = resolution;
        s_tick_valid = true;
    } else {
        if (resolution != s_tick_resolution) {
            s_last_status = MCU_HAL_ESTATE;
            return 0u;
        }
        /* Caller serialization and at least one sample per native wrap are
         * required. Preserve fractional milliseconds across native wrap. */
        elapsed_us = (uint64_t)mcu_hal_elapsed(now, s_tick_last_native) *
                     resolution + s_tick_remainder_us;
        s_tick_milliseconds += (uint32_t)(elapsed_us / UINT64_C(1000));
        s_tick_remainder_us = (uint32_t)(elapsed_us % UINT64_C(1000));
    }
    s_tick_last_native = now;
    return s_tick_milliseconds;
}

void HAL_Delay(uint32_t delay_ms)
{
    mcu_hal_tick_t ticks;
    mcu_hal_deadline_t deadline;
    bool expired = false;

    if (delay_ms == 0u) {
        s_last_status = MCU_HAL_OK;
        return;
    }
    s_last_status = milliseconds_to_ticks(delay_ms, &ticks);
    if (s_last_status != MCU_HAL_OK) {
        return;
    }
    s_last_status = mcu_hal_deadline_start(&deadline, ticks);
    if (s_last_status != MCU_HAL_OK) {
        return;
    }

    while (!expired) {
        s_last_status = mcu_hal_deadline_expired(&deadline, &expired);
        if (s_last_status != MCU_HAL_OK) {
            return;
        }
    }
}

static bool gpio_mode_to_config(
    const GPIO_InitTypeDef *init,
    mcu_hal_gpio_config_t *config)
{
    if (init == NULL || config == NULL) {
        return false;
    }

    memset(config, 0, sizeof(*config));
    config->direction = MCU_HAL_GPIO_INPUT;
    config->drive = MCU_HAL_GPIO_PUSH_PULL;

    switch (init->Mode) {
        case GPIO_MODE_INPUT:
            break;
        case GPIO_MODE_OUTPUT_PP:
            config->direction = MCU_HAL_GPIO_OUTPUT;
            break;
        case GPIO_MODE_OUTPUT_OD:
            config->direction = MCU_HAL_GPIO_OUTPUT;
            config->drive = MCU_HAL_GPIO_OPEN_DRAIN;
            break;
        case GPIO_MODE_ANALOG:
            config->analog = true;
            break;
        default:
            return false;
    }

    if (init->Pull == GPIO_PULLUP) {
        config->pull_up = true;
    } else if (init->Pull != GPIO_NOPULL) {
        return false;
    }
    return true;
}

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init)
{
    uint32_t bit;

    if (port == NULL || init == NULL || init->Pin == 0u ||
        (init->Pin & ~UINT32_C(0xffff)) != 0u) {
        s_last_status = MCU_HAL_EINVAL;
        return;
    }

    /* Init is per-pin; preflight all bindings before configuration effects. */
    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        const gpio_binding_t *binding;
        mcu_hal_gpio_config_t config;
        if ((init->Pin & mask) == 0u) {
            continue;
        }
        binding = find_gpio(port, mask);
        if (binding == NULL) {
            s_last_status = MCU_HAL_EINVAL;
            return;
        }
        if (binding->role == MCU_HAL_STM32_GPIO_PERIPHERAL) {
            if (init->Mode != GPIO_MODE_AF_PP && init->Mode != GPIO_MODE_AF_OD) {
                s_last_status = MCU_HAL_EBUSY;
                return;
            }
            if (init->Pull != GPIO_NOPULL) {
                /* An accepted AF request does not change board pin electrical state. */
                s_last_status = init->Pull == GPIO_PULLUP || init->Pull == GPIO_PULLDOWN ?
                    MCU_HAL_ENOTSUP : MCU_HAL_EINVAL;
                return;
            }
        } else if (!gpio_mode_to_config(init, &config)) {
            s_last_status = init->Pull == GPIO_PULLDOWN ? MCU_HAL_ENOTSUP : MCU_HAL_EINVAL;
            return;
        }
    }

    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        gpio_binding_t *binding;
        mcu_hal_gpio_config_t config;

        if ((init->Pin & mask) == 0u) {
            continue;
        }

        binding = find_gpio(port, mask);
        if (binding == NULL) {
            s_last_status = MCU_HAL_EINVAL;
            return;
        }

        if (binding->role == MCU_HAL_STM32_GPIO_PERIPHERAL) {
            if (init->Mode == GPIO_MODE_AF_PP ||
                init->Mode == GPIO_MODE_AF_OD) {
                s_last_status = MCU_HAL_OK;
                continue;
            }
            s_last_status = MCU_HAL_EBUSY;
            return;
        }

        if (!gpio_mode_to_config(init, &config)) {
            s_last_status = init->Pull == GPIO_PULLDOWN ?
                MCU_HAL_ENOTSUP : MCU_HAL_EINVAL;
            return;
        }

        config.initial_level = binding->output_level;
        s_last_status = mcu_hal_gpio_configure(binding->token, &config);
        if (s_last_status != MCU_HAL_OK) {
            return;
        }
        binding->configured_output = config.direction == MCU_HAL_GPIO_OUTPUT;
    }
}

void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pins)
{
    GPIO_InitTypeDef init;

    memset(&init, 0, sizeof(init));
    init.Pin = pins;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(port, &init);
}

static mcu_hal_status_t validate_gpio_mask(
    GPIO_TypeDef *port,
    uint16_t pins,
    bool writing)
{
    uint32_t bit;
    if (port == NULL || pins == 0u) {
        return MCU_HAL_EINVAL;
    }
    /* Preflight the entire mask before any native pin or staged-latch effects. */
    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        const gpio_binding_t *binding;
        if ((pins & mask) == 0u) {
            continue;
        }
        binding = find_gpio(port, mask);
        if (binding == NULL) {
            return MCU_HAL_EINVAL;
        }
        if (writing && binding->role != MCU_HAL_STM32_GPIO_GENERIC) {
            return MCU_HAL_EBUSY;
        }
    }
    if (!MCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS &&
        (pins & (uint16_t)(pins - 1u)) != 0u) {
        return MCU_HAL_ENOTSUP;
    }
    return MCU_HAL_OK;
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pins)
{
    uint32_t bit;
    bool any_high = false;
    s_last_status = validate_gpio_mask(port, pins, false);
    if (s_last_status != MCU_HAL_OK) {
        return GPIO_PIN_RESET;
    }
    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        const gpio_binding_t *binding;
        bool level = false;
        if ((pins & mask) == 0u) {
            continue;
        }
        binding = find_gpio(port, mask);
        s_last_status = mcu_hal_gpio_read(binding->token, &level);
        if (s_last_status != MCU_HAL_OK) {
            return GPIO_PIN_RESET;
        }
        any_high = any_high || level;
    }
    /* Opt-in reads are sequential, not an atomic input-port snapshot. */
    return any_high ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pins, GPIO_PinState state)
{
    uint32_t bit;
    if (state != GPIO_PIN_SET && state != GPIO_PIN_RESET) {
        s_last_status = MCU_HAL_EINVAL;
        return;
    }
    s_last_status = validate_gpio_mask(port, pins, true);
    if (s_last_status != MCU_HAL_OK) {
        return;
    }
    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        gpio_binding_t *binding;
        if ((pins & mask) == 0u) {
            continue;
        }
        binding = find_gpio(port, mask);
        /* Stage before init. Native failure stops the group; earlier successful
         * writes are not rolled back. Cache changes only after success. */
        s_last_status = binding->configured_output ?
            mcu_hal_gpio_write(binding->token, state == GPIO_PIN_SET) : MCU_HAL_OK;
        if (s_last_status != MCU_HAL_OK) {
            return;
        }
        binding->output_level = state == GPIO_PIN_SET;
    }
}

void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pins)
{
    uint32_t bit;
    s_last_status = validate_gpio_mask(port, pins, true);
    if (s_last_status != MCU_HAL_OK) {
        return;
    }
    for (bit = 0u; bit < 16u; ++bit) {
        const uint16_t mask = (uint16_t)(UINT16_C(1) << bit);
        const gpio_binding_t *binding;
        if ((pins & mask) == 0u) {
            continue;
        }
        binding = find_gpio(port, mask);
        HAL_GPIO_WritePin(port, mask,
            binding->output_level ? GPIO_PIN_RESET : GPIO_PIN_SET);
        if (s_last_status != MCU_HAL_OK) {
            return;
        }
    }
}

static HAL_StatusTypeDef spi_open(
    SPI_HandleTypeDef *handle,
    mcu_hal_tick_t timeout_ticks)
{
    const uint32_t source_clock_hz = find_clock(handle->Instance);
    uint32_t divisor;

    if (source_clock_hz == 0u) {
        return map_status(MCU_HAL_ESTATE);
    }

    divisor = handle->Init.BaudRatePrescaler;
    if (divisor == 0u || source_clock_hz < divisor) {
        return map_status(MCU_HAL_EINVAL);
    }

    if (handle->CompatOpen) {
        mcu_hal_spi_close(handle->Instance->index);
        handle->CompatOpen = false;
    }

    handle->CompatConfig.frequency_hz = source_clock_hz / divisor;
    handle->CompatConfig.mode =
        handle->Init.CLKPolarity == SPI_POLARITY_HIGH ?
        (handle->Init.CLKPhase == SPI_PHASE_2EDGE ?
         MCU_HAL_SPI_MODE3 : MCU_HAL_SPI_MODE2) :
        (handle->Init.CLKPhase == SPI_PHASE_2EDGE ?
         MCU_HAL_SPI_MODE1 : MCU_HAL_SPI_MODE0);
    handle->CompatConfig.bit_order =
        handle->Init.FirstBit == SPI_FIRSTBIT_LSB ?
        MCU_HAL_SPI_LSB_FIRST : MCU_HAL_SPI_MSB_FIRST;
    handle->CompatConfig.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    handle->CompatConfig.chip_select = 0u;
    handle->CompatConfig.timeout_ticks = timeout_ticks;

    s_last_status = mcu_hal_spi_open(
        handle->Instance->index,
        &handle->CompatConfig);
    handle->CompatOpen = s_last_status == MCU_HAL_OK;
    handle->State = handle->CompatOpen ?
        HAL_SPI_STATE_READY : HAL_SPI_STATE_ERROR;
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *handle)
{
    if (handle != NULL && handle->State == HAL_SPI_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    mcu_hal_tick_t timeout_ticks;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (handle->Init.Mode != SPI_MODE_MASTER ||
        handle->Init.Direction != SPI_DIRECTION_2LINES ||
        handle->Init.DataSize != SPI_DATASIZE_8BIT ||
        handle->Init.NSS != SPI_NSS_SOFT ||
        handle->Init.TIMode != SPI_TIMODE_DISABLE ||
        handle->Init.CRCCalculation != SPI_CRCCALCULATION_DISABLE ||
        handle->Init.CLKPolarity > SPI_POLARITY_HIGH ||
        handle->Init.CLKPhase > SPI_PHASE_2EDGE ||
        handle->Init.FirstBit > SPI_FIRSTBIT_LSB ||
        handle->Init.BaudRatePrescaler < SPI_BAUDRATEPRESCALER_2 ||
        handle->Init.BaudRatePrescaler > SPI_BAUDRATEPRESCALER_256 ||
        (handle->Init.BaudRatePrescaler &
         (handle->Init.BaudRatePrescaler - 1u)) != 0u) {
        return map_status(MCU_HAL_ENOTSUP);
    }

    s_last_status = milliseconds_to_ticks(100u, &timeout_ticks);
    if (s_last_status != MCU_HAL_OK) {
        return map_status(s_last_status);
    }

    handle->ErrorCode = HAL_SPI_ERROR_NONE;
    return spi_open(handle, timeout_ticks);
}

HAL_StatusTypeDef HAL_SPI_DeInit(SPI_HandleTypeDef *handle)
{
    if (handle != NULL && handle->State == HAL_SPI_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (handle->CompatOpen) {
        mcu_hal_spi_close(handle->Instance->index);
    }
    handle->CompatOpen = false;
    handle->State = HAL_SPI_STATE_RESET;
    handle->ErrorCode = HAL_SPI_ERROR_NONE;
    return map_status(MCU_HAL_OK);
}

static HAL_StatusTypeDef spi_transfer(
    SPI_HandleTypeDef *handle,
    const uint8_t *tx,
    uint8_t *rx,
    uint16_t size,
    uint32_t timeout_ms)
{
    mcu_hal_tick_t timeout_ticks;
    mcu_hal_spi_transfer_t transfer;
    HAL_StatusTypeDef result;

    if (handle != NULL && handle->State == HAL_SPI_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }

    if (handle == NULL || handle->Instance == NULL || size == 0u ||
        (tx == NULL && rx == NULL) || !handle->CompatOpen) {
        return map_status(MCU_HAL_EINVAL);
    }

    s_last_status = milliseconds_to_ticks(timeout_ms, &timeout_ticks);
    if (s_last_status != MCU_HAL_OK) {
        return map_status(s_last_status);
    }

    if (timeout_ticks != handle->CompatConfig.timeout_ticks) {
        result = spi_open(handle, timeout_ticks);
        if (result != HAL_OK) {
            return result;
        }
    }

    handle->State = HAL_SPI_STATE_BUSY;
    transfer.tx = tx;
    transfer.rx = rx;
    transfer.length = size;
    transfer.fill_byte = UINT8_C(0xFF);

    s_last_status = mcu_hal_spi_transfer(
        handle->Instance->index,
        &transfer);
    if (s_last_status == MCU_HAL_ETIMEOUT || s_last_status == MCU_HAL_EIO) {
        /* Native SPI fault-close contract: require explicit reinitialization. */
        handle->CompatOpen = false;
    }
    handle->State = s_last_status == MCU_HAL_OK ?
        HAL_SPI_STATE_READY : HAL_SPI_STATE_ERROR;
    handle->ErrorCode = s_last_status == MCU_HAL_OK ?
        HAL_SPI_ERROR_NONE :
        (s_last_status == MCU_HAL_EIO ?
         HAL_SPI_ERROR_OVR : HAL_SPI_ERROR_FLAG);
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_SPI_Transmit(
    SPI_HandleTypeDef *handle,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    return spi_transfer(handle, data, NULL, size, timeout);
}

HAL_StatusTypeDef HAL_SPI_Receive(
    SPI_HandleTypeDef *handle,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    return spi_transfer(handle, NULL, data, size, timeout);
}

HAL_StatusTypeDef HAL_SPI_TransmitReceive(
    SPI_HandleTypeDef *handle,
    const uint8_t *tx,
    uint8_t *rx,
    uint16_t size,
    uint32_t timeout)
{
    if (handle != NULL && handle->State == HAL_SPI_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (tx == NULL || rx == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    return spi_transfer(handle, tx, rx, size, timeout);
}

HAL_SPI_StateTypeDef HAL_SPI_GetState(const SPI_HandleTypeDef *handle)
{
    return handle == NULL ? HAL_SPI_STATE_ERROR : handle->State;
}

uint32_t HAL_SPI_GetError(const SPI_HandleTypeDef *handle)
{
    return handle == NULL ? HAL_SPI_ERROR_FLAG : handle->ErrorCode;
}

static HAL_StatusTypeDef spi_submit_it(
    stm32_pending_spi_kind_t kind, SPI_HandleTypeDef *handle,
    const uint8_t *tx, uint8_t *rx, uint16_t size)
{
    if (handle == NULL || !handle->CompatOpen || size == 0u ||
        (tx == NULL && rx == NULL) ||
        (kind == STM32_PENDING_SPI_TXRX && (tx == NULL || rx == NULL))) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (s_pending_spi.kind != STM32_PENDING_NONE ||
        handle->State == HAL_SPI_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    s_pending_spi.kind = kind;
    s_pending_spi.handle = handle;
    s_pending_spi.tx = tx;
    s_pending_spi.rx = rx;
    s_pending_spi.size = size;
    handle->State = HAL_SPI_STATE_BUSY;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_SPI_Transmit_IT(
    SPI_HandleTypeDef *handle, const uint8_t *data, uint16_t size)
{ return spi_submit_it(STM32_PENDING_SPI_TX, handle, data, NULL, size); }
HAL_StatusTypeDef HAL_SPI_Receive_IT(
    SPI_HandleTypeDef *handle, uint8_t *data, uint16_t size)
{ return spi_submit_it(STM32_PENDING_SPI_RX, handle, NULL, data, size); }
HAL_StatusTypeDef HAL_SPI_TransmitReceive_IT(
    SPI_HandleTypeDef *handle, const uint8_t *tx, uint8_t *rx, uint16_t size)
{ return spi_submit_it(STM32_PENDING_SPI_TXRX, handle, tx, rx, size); }

HAL_StatusTypeDef HAL_SPI_Transmit_DMA(
    SPI_HandleTypeDef *handle, const uint8_t *data, uint16_t size)
{ (void)handle; (void)data; (void)size; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_SPI_Receive_DMA(
    SPI_HandleTypeDef *handle, uint8_t *data, uint16_t size)
{ (void)handle; (void)data; (void)size; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_SPI_TransmitReceive_DMA(
    SPI_HandleTypeDef *handle, const uint8_t *tx, uint8_t *rx, uint16_t size)
{ (void)handle; (void)tx; (void)rx; (void)size; return map_status(MCU_HAL_ENOTSUP); }

void HAL_SPI_IRQHandler(SPI_HandleTypeDef *handle)
{ (void)handle; s_last_status = MCU_HAL_ENOTSUP; }

static HAL_StatusTypeDef i2c_open(
    I2C_HandleTypeDef *handle,
    mcu_hal_tick_t timeout_ticks)
{
    const mcu_hal_stm32_i2c_binding_t *binding = find_i2c(handle->Instance);
    uint32_t frequency_hz;

    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }

    frequency_hz = handle->Init.ClockSpeed != 0u ?
        handle->Init.ClockSpeed : binding->frequency_hz;
    if (frequency_hz == 0u) {
        return map_status(MCU_HAL_EINVAL);
    }

    if (handle->CompatOpen) {
        mcu_hal_i2c_close(binding->native_bus);
        handle->CompatOpen = false;
    }

    handle->CompatConfig.frequency_hz = frequency_hz;
    handle->CompatConfig.timeout_ticks = timeout_ticks;
    s_last_status = mcu_hal_i2c_open(
        binding->native_bus,
        &handle->CompatConfig);
    handle->CompatOpen = s_last_status == MCU_HAL_OK;
    handle->State = handle->CompatOpen ?
        HAL_I2C_STATE_READY : HAL_I2C_STATE_ERROR;
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *handle)
{
    if (handle != NULL && handle->State == HAL_I2C_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    mcu_hal_tick_t timeout_ticks;

    const mcu_hal_stm32_i2c_binding_t *binding;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (handle->Init.AddressingMode != I2C_ADDRESSINGMODE_7BIT ||
        handle->Init.DualAddressMode != I2C_DUALADDRESS_DISABLE ||
        handle->Init.GeneralCallMode != I2C_GENERALCALL_DISABLE ||
        handle->Init.NoStretchMode != I2C_NOSTRETCH_DISABLE) {
        return map_status(MCU_HAL_ENOTSUP);
    }
    binding = find_i2c(handle->Instance);
    if (binding == NULL ||
        (handle->Init.ClockSpeed == 0u && handle->Init.Timing == 0u)) {
        return map_status(MCU_HAL_ESTATE);
    }

    timeout_ticks = binding->timeout_ticks;

    handle->ErrorCode = HAL_I2C_ERROR_NONE;
    return i2c_open(handle, timeout_ticks);
}

HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *handle)
{
    if (handle != NULL && handle->State == HAL_I2C_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    {
        const mcu_hal_stm32_i2c_binding_t *binding = find_i2c(handle->Instance);
        if (binding == NULL) {
            return map_status(MCU_HAL_ESTATE);
        }
        if (handle->CompatOpen) {
            mcu_hal_i2c_close(binding->native_bus);
        }
    }
    handle->CompatOpen = false;
    handle->State = HAL_I2C_STATE_RESET;
    handle->ErrorCode = HAL_I2C_ERROR_NONE;
    return map_status(MCU_HAL_OK);
}

static HAL_StatusTypeDef i2c_transfer(
    I2C_HandleTypeDef *handle,
    uint16_t shifted_address,
    const uint8_t *write_data,
    size_t write_length,
    uint8_t *read_data,
    size_t read_length,
    uint32_t timeout_ms)
{
    const mcu_hal_stm32_i2c_binding_t *binding;
    mcu_hal_tick_t timeout_ticks;
    mcu_hal_i2c_transfer_t transfer;
    HAL_StatusTypeDef result;

    if (handle != NULL && handle->State == HAL_I2C_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }

    if (handle == NULL || handle->Instance == NULL ||
        !handle->CompatOpen || shifted_address < UINT16_C(0x10) ||
        shifted_address > UINT16_C(0xEE) ||
        (shifted_address & UINT16_C(1)) != 0u ||
        (write_length == 0u && read_length == 0u)) {
        return map_status(MCU_HAL_EINVAL);
    }

    binding = find_i2c(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }

    s_last_status = milliseconds_to_ticks(timeout_ms, &timeout_ticks);
    if (s_last_status != MCU_HAL_OK) {
        return map_status(s_last_status);
    }
    if (timeout_ticks != handle->CompatConfig.timeout_ticks) {
        result = i2c_open(handle, timeout_ticks);
        if (result != HAL_OK) {
            return result;
        }
    }

    handle->State = HAL_I2C_STATE_BUSY;
    transfer.address = (uint16_t)(shifted_address >> 1);
    transfer.write_data = write_data;
    transfer.write_length = write_length;
    transfer.read_data = read_data;
    transfer.read_length = read_length;

    s_last_status = mcu_hal_i2c_transfer(
        binding->native_bus,
        &transfer);
    handle->State = s_last_status == MCU_HAL_OK ?
        HAL_I2C_STATE_READY : HAL_I2C_STATE_ERROR;

    switch (s_last_status) {
        case MCU_HAL_OK:
            handle->ErrorCode = HAL_I2C_ERROR_NONE;
            break;
        case MCU_HAL_ENACK:
            handle->ErrorCode = HAL_I2C_ERROR_AF;
            break;
        case MCU_HAL_ECOLLISION:
            handle->ErrorCode = HAL_I2C_ERROR_ARLO;
            break;
        case MCU_HAL_ETIMEOUT:
            handle->ErrorCode = HAL_I2C_ERROR_TIMEOUT;
            break;
        default:
            handle->ErrorCode = HAL_I2C_ERROR_BERR;
            break;
    }
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    if (data == NULL || size == 0u) {
        return map_status(MCU_HAL_EINVAL);
    }
    return i2c_transfer(handle, address, data, size, NULL, 0u, timeout);
}

HAL_StatusTypeDef HAL_I2C_Master_Receive(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    if (data == NULL || size == 0u) {
        return map_status(MCU_HAL_EINVAL);
    }
    return i2c_transfer(handle, address, NULL, 0u, data, size, timeout);
}

static size_t encode_memory_address(
    uint16_t address,
    uint16_t address_size,
    uint8_t *output)
{
    if (output == NULL) {
        return 0u;
    }
    if (address_size == I2C_MEMADD_SIZE_8BIT) {
        output[0] = (uint8_t)address;
        return 1u;
    }
    if (address_size == I2C_MEMADD_SIZE_16BIT) {
        output[0] = (uint8_t)(address >> 8);
        output[1] = (uint8_t)address;
        return 2u;
    }
    return 0u;
}

HAL_StatusTypeDef HAL_I2C_Mem_Write(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint16_t memory_address,
    uint16_t memory_address_size,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    uint8_t buffer[MCU_HAL_STM32_I2C_MEM_MAX + 2u];
    const size_t prefix = encode_memory_address(
        memory_address,
        memory_address_size,
        buffer);

    if (prefix == 0u || data == NULL || size == 0u ||
        size > MCU_HAL_STM32_I2C_MEM_MAX) {
        return map_status(MCU_HAL_EINVAL);
    }

    memcpy(&buffer[prefix], data, size);
    return i2c_transfer(
        handle,
        address,
        buffer,
        prefix + size,
        NULL,
        0u,
        timeout);
}

HAL_StatusTypeDef HAL_I2C_Mem_Read(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint16_t memory_address,
    uint16_t memory_address_size,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout)
{
    uint8_t prefix_buffer[2];
    const size_t prefix = encode_memory_address(
        memory_address,
        memory_address_size,
        prefix_buffer);

    if (prefix == 0u || data == NULL || size == 0u) {
        return map_status(MCU_HAL_EINVAL);
    }

    return i2c_transfer(
        handle,
        address,
        prefix_buffer,
        prefix,
        data,
        size,
        timeout);
}

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint32_t trials,
    uint32_t timeout)
{
    (void)handle;
    (void)address;
    (void)trials;
    (void)timeout;
    return map_status(MCU_HAL_ENOTSUP);
}

HAL_I2C_StateTypeDef HAL_I2C_GetState(const I2C_HandleTypeDef *handle)
{
    return handle == NULL ? HAL_I2C_STATE_ERROR : handle->State;
}

uint32_t HAL_I2C_GetError(const I2C_HandleTypeDef *handle)
{
    return handle == NULL ? HAL_I2C_ERROR_BERR : handle->ErrorCode;
}

static HAL_StatusTypeDef i2c_submit_it(
    stm32_pending_i2c_kind_t kind, I2C_HandleTypeDef *handle,
    uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, const uint8_t *tx, uint8_t *rx,
    uint16_t size)
{
    if (handle == NULL || !handle->CompatOpen || size == 0u ||
        (tx == NULL && rx == NULL)) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (s_pending_i2c.kind != STM32_PENDING_I2C_NONE ||
        handle->State == HAL_I2C_STATE_BUSY) {
        return map_status(MCU_HAL_EBUSY);
    }
    s_pending_i2c.kind = kind;
    s_pending_i2c.handle = handle;
    s_pending_i2c.address = address;
    s_pending_i2c.memory_address = memory_address;
    s_pending_i2c.memory_address_size = memory_address_size;
    s_pending_i2c.tx = tx;
    s_pending_i2c.rx = rx;
    s_pending_i2c.size = size;
    handle->State = HAL_I2C_STATE_BUSY;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit_IT(
    I2C_HandleTypeDef *handle, uint16_t address, const uint8_t *data, uint16_t size)
{ return i2c_submit_it(STM32_PENDING_I2C_TX, handle, address, 0u, 0u, data, NULL, size); }
HAL_StatusTypeDef HAL_I2C_Master_Receive_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint8_t *data, uint16_t size)
{ return i2c_submit_it(STM32_PENDING_I2C_RX, handle, address, 0u, 0u, NULL, data, size); }
HAL_StatusTypeDef HAL_I2C_Mem_Read_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, uint8_t *data, uint16_t size)
{ return i2c_submit_it(STM32_PENDING_I2C_MEM_RX, handle, address, memory_address, memory_address_size, NULL, data, size); }
HAL_StatusTypeDef HAL_I2C_Mem_Write_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, const uint8_t *data, uint16_t size)
{ return i2c_submit_it(STM32_PENDING_I2C_MEM_TX, handle, address, memory_address, memory_address_size, data, NULL, size); }

HAL_StatusTypeDef HAL_I2C_Master_Transmit_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, const uint8_t *data, uint16_t size)
{ (void)handle; (void)address; (void)data; (void)size; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_I2C_Master_Receive_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, uint8_t *data, uint16_t size)
{ (void)handle; (void)address; (void)data; (void)size; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_I2C_Mem_Read_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, uint8_t *data, uint16_t size)
{ (void)handle; (void)address; (void)memory_address; (void)memory_address_size; (void)data; (void)size; return map_status(MCU_HAL_ENOTSUP); }

void HAL_I2C_EV_IRQHandler(I2C_HandleTypeDef *handle)
{ (void)handle; s_last_status = MCU_HAL_ENOTSUP; }
void HAL_I2C_ER_IRQHandler(I2C_HandleTypeDef *handle)
{ (void)handle; s_last_status = MCU_HAL_ENOTSUP; }
HAL_StatusTypeDef HAL_I2CEx_ConfigAnalogFilter(
    I2C_HandleTypeDef *handle, uint32_t enable)
{ (void)handle; (void)enable; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_I2CEx_ConfigDigitalFilter(
    I2C_HandleTypeDef *handle, uint32_t filter)
{ (void)handle; (void)filter; return map_status(MCU_HAL_ENOTSUP); }

HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *handle)
{
    if (handle != NULL && handle->CompatOpen) {
        return map_status(MCU_HAL_EBUSY);
    }
    const mcu_hal_stm32_adc_binding_t *binding;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_adc(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }
    if ((handle->Init.Resolution != 0u &&
         !((handle->Init.Resolution == ADC_RESOLUTION_10B && binding->full_scale == 1023u) ||
           (handle->Init.Resolution == ADC_RESOLUTION_12B && binding->full_scale == 4095u))) ||
        handle->Init.ScanConvMode != 0u ||
        handle->Init.ContinuousConvMode != 0u ||
        handle->Init.ExternalTrigConv != ADC_SOFTWARE_START) {
        return map_status(MCU_HAL_ENOTSUP);
    }

    handle->State = 1u;
    handle->ErrorCode = 0u;
    handle->CompatChannel = 0u;
    handle->CompatValue = 0u;
    handle->CompatOpen = false;
    handle->CompatValueReady = false;
    handle->CompatConfig.reference = binding->reference;
    handle->CompatConfig.reference_uv = binding->reference_uv;
    handle->CompatConfig.timeout_ticks = binding->timeout_ticks;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_ADC_DeInit(ADC_HandleTypeDef *handle)
{
    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        memset(&s_pending_adc, 0, sizeof(s_pending_adc));
    }
    const mcu_hal_stm32_adc_binding_t *binding;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_adc(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (handle->CompatOpen) {
        mcu_hal_adc_close(binding->native_instance);
    }
    memset(handle, 0, sizeof(*handle));
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_ADC_ConfigChannel(
    ADC_HandleTypeDef *handle,
    const ADC_ChannelConfTypeDef *config)
{
    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (handle == NULL || config == NULL ||
        config->Rank != ADC_REGULAR_RANK_1 ||
        config->Channel > UINT8_MAX) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (config->SamplingTime != 0u) {
        return map_status(MCU_HAL_ENOTSUP);
    }
    handle->CompatChannel = config->Channel;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *handle)
{
    const mcu_hal_stm32_adc_binding_t *binding;

    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_adc(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (handle->CompatOpen) {
        mcu_hal_adc_close(binding->native_instance);
    }

    s_last_status = mcu_hal_adc_open(
        binding->native_instance,
        &handle->CompatConfig);
    handle->CompatOpen = s_last_status == MCU_HAL_OK;
    handle->CompatValueReady = false;
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_ADC_PollForConversion(
    ADC_HandleTypeDef *handle,
    uint32_t timeout)
{
    const mcu_hal_stm32_adc_binding_t *binding;
    mcu_hal_tick_t timeout_ticks;
    uint16_t raw;

    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (handle == NULL || handle->Instance == NULL ||
        !handle->CompatOpen) {
        return map_status(MCU_HAL_ESTATE);
    }
    binding = find_adc(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }

    s_last_status = milliseconds_to_ticks(timeout, &timeout_ticks);
    if (s_last_status != MCU_HAL_OK) {
        return map_status(s_last_status);
    }

    if (timeout_ticks != handle->CompatConfig.timeout_ticks) {
        mcu_hal_adc_close(binding->native_instance);
        handle->CompatOpen = false;
        handle->CompatConfig.timeout_ticks = timeout_ticks;
        s_last_status = mcu_hal_adc_open(
            binding->native_instance,
            &handle->CompatConfig);
        if (s_last_status != MCU_HAL_OK) {
            return map_status(s_last_status);
        }
        handle->CompatOpen = true;
    }

    s_last_status = mcu_hal_adc_read_raw(
        binding->native_instance,
        (uint8_t)handle->CompatChannel,
        &raw);
    if (s_last_status == MCU_HAL_OK) {
        handle->CompatValue = raw;
        handle->CompatValueReady = true;
    } else {
        handle->CompatValueReady = false;
    }
    return map_status(s_last_status);
}

uint32_t HAL_ADC_GetValue(const ADC_HandleTypeDef *handle)
{
    return handle != NULL && handle->CompatValueReady ?
        handle->CompatValue : 0u;
}

HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *handle)
{
    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        memset(&s_pending_adc, 0, sizeof(s_pending_adc));
    }
    const mcu_hal_stm32_adc_binding_t *binding;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_adc(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (handle->CompatOpen) {
        mcu_hal_adc_close(binding->native_instance);
    }
    handle->CompatOpen = false;
    handle->CompatValueReady = false;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_ADC_Start_IT(ADC_HandleTypeDef *handle)
{
    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (s_pending_adc.pending) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (HAL_ADC_Start(handle) != HAL_OK) {
        return map_status(s_last_status);
    }
    s_pending_adc.pending = true;
    s_pending_adc.handle = handle;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_ADC_Stop_IT(ADC_HandleTypeDef *handle)
{
    if (s_pending_adc.pending && s_pending_adc.handle == handle) {
        memset(&s_pending_adc, 0, sizeof(s_pending_adc));
    }
    return HAL_ADC_Stop(handle);
}

HAL_StatusTypeDef HAL_ADC_Start_DMA(
    ADC_HandleTypeDef *handle, uint32_t *data, uint32_t length)
{ (void)handle; (void)data; (void)length; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef *handle)
{ (void)handle; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(
    ADC_HandleTypeDef *handle, uint32_t mode)
{ (void)handle; (void)mode; return map_status(MCU_HAL_ENOTSUP); }
void HAL_ADC_IRQHandler(ADC_HandleTypeDef *handle)
{ (void)handle; s_last_status = MCU_HAL_ENOTSUP; }

static bool timer_channel(uint32_t channel, uint8_t *native_channel)
{
    if (native_channel == NULL || channel > TIM_CHANNEL_4) {
        return false;
    }
    *native_channel = (uint8_t)channel;
    return true;
}

static bool timer_mode_supported(uint32_t mode)
{
    return mode == TIM_COUNTERMODE_UP ||
           mode == TIM_COUNTERMODE_CENTERALIGNED1 ||
           mode == TIM_COUNTERMODE_CENTERALIGNED2 ||
           mode == TIM_COUNTERMODE_CENTERALIGNED3;
}

HAL_StatusTypeDef HAL_TIM_PWM_Init(TIM_HandleTypeDef *handle)
{
    if (handle == NULL || handle->Instance == NULL ||
        find_tim(handle->Instance) == NULL ||
        handle->Init.Period == UINT32_MAX ||
        handle->Init.Prescaler == UINT32_MAX) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (!timer_mode_supported(handle->Init.CounterMode)) {
        return map_status(MCU_HAL_ENOTSUP);
    }
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_TIM_PWM_DeInit(TIM_HandleTypeDef *handle)
{
    const mcu_hal_stm32_tim_binding_t *binding;
    uint8_t channel;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_tim(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }

    for (channel = 0u; channel < 4u; ++channel) {
        if (handle->CompatOpen[channel]) {
            mcu_hal_pwm_close(binding->native_instance, channel);
        }
    }
    memset(handle->CompatOpen, 0, sizeof(handle->CompatOpen));
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(
    TIM_HandleTypeDef *handle,
    const TIM_OC_InitTypeDef *config,
    uint32_t channel)
{
    const mcu_hal_stm32_tim_binding_t *binding;
    uint8_t native_channel;
    uint64_t period_count;
    uint64_t denominator;
    mcu_hal_pwm_config_t pwm_config;

    if (handle == NULL || handle->Instance == NULL || config == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (!timer_channel(channel, &native_channel)) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_tim(handle->Instance);
    if (binding == NULL) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (!timer_mode_supported(handle->Init.CounterMode) ||
        config->OCMode != TIM_OCMODE_PWM1 ||
        (config->OCPolarity != TIM_OCPOLARITY_HIGH &&
         config->OCPolarity != TIM_OCPOLARITY_LOW)) {
        return map_status(MCU_HAL_ENOTSUP);
    }

    /* ConfigChannel can be called after the caller edits the handle.
     * Bound the mode-adjusted divisor before multiplying by the period.
     * A divisor above the clock cannot produce even one Hz. */
    period_count = (uint64_t)handle->Init.Period + UINT64_C(1);
    denominator = (uint64_t)handle->Init.Prescaler + UINT64_C(1);
    if (handle->Init.CounterMode != TIM_COUNTERMODE_UP) {
        denominator *= UINT64_C(2);  /* at most 2^33 */
    }
    if (denominator > (uint64_t)binding->source_clock_hz / period_count) {
        return map_status(MCU_HAL_ERANGE);
    }
    if ((uint64_t)config->Pulse > period_count) {
        return map_status(MCU_HAL_ENOTSUP);
    }
    denominator *= period_count;

    memset(&pwm_config, 0, sizeof(pwm_config));
    pwm_config.frequency_hz =
        (uint32_t)((uint64_t)binding->source_clock_hz / denominator);
    pwm_config.duty_ppm = (uint32_t)(
        ((uint64_t)config->Pulse * MCU_HAL_PWM_DUTY_SCALE_PPM +
         period_count / UINT64_C(2)) /
        period_count);
    pwm_config.alignment =
        handle->Init.CounterMode == TIM_COUNTERMODE_UP ?
        MCU_HAL_PWM_ALIGNMENT_EDGE : MCU_HAL_PWM_ALIGNMENT_CENTER;
    pwm_config.polarity =
        config->OCPolarity == TIM_OCPOLARITY_LOW ?
        MCU_HAL_PWM_POLARITY_ACTIVE_LOW :
        MCU_HAL_PWM_POLARITY_ACTIVE_HIGH;
    pwm_config.stop_state = MCU_HAL_PWM_STOP_INACTIVE;
    pwm_config.timeout_ticks = binding->timeout_ticks;

    if (handle->CompatOpen[native_channel]) {
        mcu_hal_pwm_close(binding->native_instance, native_channel);
    }

    s_last_status = mcu_hal_pwm_open(
        binding->native_instance,
        native_channel,
        &pwm_config,
        &handle->CompatActual[native_channel]);
    handle->CompatOpen[native_channel] = s_last_status == MCU_HAL_OK;
    return map_status(s_last_status);
}

HAL_StatusTypeDef HAL_TIM_PWM_Start(
    TIM_HandleTypeDef *handle,
    uint32_t channel)
{
    const mcu_hal_stm32_tim_binding_t *binding;
    uint8_t native_channel;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (!timer_channel(channel, &native_channel)) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_tim(handle->Instance);
    if (binding == NULL || !handle->CompatOpen[native_channel]) {
        return map_status(MCU_HAL_ESTATE);
    }
    return map_status(mcu_hal_pwm_start(
        binding->native_instance,
        native_channel));
}

HAL_StatusTypeDef HAL_TIM_PWM_Stop(
    TIM_HandleTypeDef *handle,
    uint32_t channel)
{
    const mcu_hal_stm32_tim_binding_t *binding;
    uint8_t native_channel;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (!timer_channel(channel, &native_channel)) {
        return map_status(MCU_HAL_EINVAL);
    }
    binding = find_tim(handle->Instance);
    if (binding == NULL || !handle->CompatOpen[native_channel]) {
        return map_status(MCU_HAL_ESTATE);
    }
    return map_status(mcu_hal_pwm_stop(
        binding->native_instance,
        native_channel));
}

HAL_StatusTypeDef HAL_TIMEx_PWMN_Start(
    TIM_HandleTypeDef *handle, uint32_t channel)
{ (void)handle; (void)channel; return map_status(MCU_HAL_ENOTSUP); }
HAL_StatusTypeDef HAL_TIMEx_PWMN_Stop(
    TIM_HandleTypeDef *handle, uint32_t channel)
{ (void)handle; (void)channel; return map_status(MCU_HAL_ENOTSUP); }

void mcu_hal_stm32_tim_set_compare(
    TIM_HandleTypeDef *handle,
    uint32_t channel,
    uint32_t compare)
{
    const mcu_hal_stm32_tim_binding_t *binding;
    uint8_t native_channel;
    uint64_t period_count;
    uint32_t duty_ppm;

    if (handle == NULL || handle->Instance == NULL) {
        s_last_status = MCU_HAL_EINVAL;
        return;
    }
    if (!timer_channel(channel, &native_channel)) {
        s_last_status = MCU_HAL_EINVAL;
        return;
    }
    binding = find_tim(handle->Instance);
    if (binding == NULL || !handle->CompatOpen[native_channel]) {
        s_last_status = MCU_HAL_ESTATE;
        return;
    }

    period_count = (uint64_t)handle->Init.Period + UINT64_C(1);
    if ((uint64_t)compare > period_count) {
        s_last_status = MCU_HAL_ERANGE;
        return;
    }

    duty_ppm = (uint32_t)(
        ((uint64_t)compare * MCU_HAL_PWM_DUTY_SCALE_PPM +
         period_count / UINT64_C(2)) /
        period_count);
    s_last_status = mcu_hal_pwm_set_duty(
        binding->native_instance,
        native_channel,
        duty_ppm,
        &handle->CompatActual[native_channel]);
}

bool mcu_hal_stm32_service_pending(void)
{
    return s_pending_spi.kind != STM32_PENDING_NONE ||
           s_pending_i2c.kind != STM32_PENDING_I2C_NONE ||
           s_pending_adc.pending;
}

void mcu_hal_stm32_service(void)
{
    if (s_service_active) {
        s_last_status = MCU_HAL_EBUSY;
        return;
    }
    s_service_active = true;
    if (s_pending_spi.kind != STM32_PENDING_NONE) {
        stm32_pending_spi_t pending = s_pending_spi;
        HAL_StatusTypeDef result;
        memset(&s_pending_spi, 0, sizeof(s_pending_spi));
        pending.handle->State = HAL_SPI_STATE_READY;
        result = spi_transfer(pending.handle, pending.tx, pending.rx, pending.size, 100u);
        if (result == HAL_OK) {
            if (pending.kind == STM32_PENDING_SPI_TX) HAL_SPI_TxCpltCallback(pending.handle);
            else if (pending.kind == STM32_PENDING_SPI_RX) HAL_SPI_RxCpltCallback(pending.handle);
            else HAL_SPI_TxRxCpltCallback(pending.handle);
        } else { HAL_SPI_ErrorCallback(pending.handle); }
    }
    if (s_pending_i2c.kind != STM32_PENDING_I2C_NONE) {
        stm32_pending_i2c_t pending = s_pending_i2c;
        HAL_StatusTypeDef result = HAL_ERROR;
        memset(&s_pending_i2c, 0, sizeof(s_pending_i2c));
        pending.handle->State = HAL_I2C_STATE_READY;
        switch (pending.kind) {
            case STM32_PENDING_I2C_TX:
                result = HAL_I2C_Master_Transmit(pending.handle, pending.address, pending.tx, pending.size, 100u); break;
            case STM32_PENDING_I2C_RX:
                result = HAL_I2C_Master_Receive(pending.handle, pending.address, pending.rx, pending.size, 100u); break;
            case STM32_PENDING_I2C_MEM_TX:
                result = HAL_I2C_Mem_Write(pending.handle, pending.address, pending.memory_address, pending.memory_address_size, pending.tx, pending.size, 100u); break;
            case STM32_PENDING_I2C_MEM_RX:
                result = HAL_I2C_Mem_Read(pending.handle, pending.address, pending.memory_address, pending.memory_address_size, pending.rx, pending.size, 100u); break;
            default: break;
        }
        if (result == HAL_OK) {
            if (pending.kind == STM32_PENDING_I2C_TX) HAL_I2C_MasterTxCpltCallback(pending.handle);
            else if (pending.kind == STM32_PENDING_I2C_RX) HAL_I2C_MasterRxCpltCallback(pending.handle);
            else if (pending.kind == STM32_PENDING_I2C_MEM_TX) HAL_I2C_MemTxCpltCallback(pending.handle);
            else HAL_I2C_MemRxCpltCallback(pending.handle);
        } else { HAL_I2C_ErrorCallback(pending.handle); }
    }
    if (s_pending_adc.pending) {
        ADC_HandleTypeDef *handle = s_pending_adc.handle;
        HAL_StatusTypeDef result;
        memset(&s_pending_adc, 0, sizeof(s_pending_adc));
        result = HAL_ADC_PollForConversion(handle, 100u);
        if (result == HAL_OK) HAL_ADC_ConvCpltCallback(handle);
        else HAL_ADC_ErrorCallback(handle);
    }
    s_service_active = false;
}

MCU_HAL_STM32_WEAK void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_SPI_RxCpltCallback(SPI_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle) { (void)handle; }
MCU_HAL_STM32_WEAK void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *handle) { (void)handle; }

HAL_StatusTypeDef HAL_IWDG_Init(IWDG_HandleTypeDef *handle)
{
    mcu_hal_wdt_capability_t capability;

    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }

    s_last_status = mcu_hal_wdt_get_capability(&capability);
    if (s_last_status != MCU_HAL_OK) {
        return map_status(s_last_status);
    }

    /* The native v1 contract cannot program STM32-style prescaler/reload. */
    if (!capability.enabled_at_boot) {
        return map_status(MCU_HAL_ESTATE);
    }

    if (handle->Init.Prescaler != 0u || handle->Init.Reload != 0u ||
        handle->Init.Window != 0u) {
        return map_status(MCU_HAL_ENOTSUP);
    }
    handle->State = 1u;
    handle->ErrorCode = 0u;
    return map_status(MCU_HAL_OK);
}

HAL_StatusTypeDef HAL_IWDG_Refresh(IWDG_HandleTypeDef *handle)
{
    if (handle == NULL || handle->Instance == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    return map_status(mcu_hal_wdt_kick());
}

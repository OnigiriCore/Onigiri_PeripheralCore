#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "mcu_hal/time.h"
#include "mcu_hal/adc.h"

typedef struct {
    mcu_hal_tick_t tick;
    mcu_hal_tick_t step;
} fake_clock_t;

static fake_clock_t *s_clock;

static mcu_hal_tick_t fake_now(void)
{
    mcu_hal_tick_t now = s_clock->tick;
    s_clock->tick += s_clock->step;
    return now;
}

static mcu_hal_tick_t other_now(void)
{
    return 0u;
}

static void test_time_wrap(void)
{
    mcu_hal_tick_t start = UINT32_MAX - 4u;
    assert(mcu_hal_elapsed(3u, start) == 8u);
    assert(!mcu_hal_timeout_expired(UINT32_MAX - 1u, start, 8u));
    assert(mcu_hal_timeout_expired(3u, start, 8u));
    assert(mcu_hal_timeout_is_valid(1u));
    assert(mcu_hal_timeout_is_valid(MCU_HAL_TIME_MAX_TIMEOUT_TICKS));
    assert(!mcu_hal_timeout_is_valid(0u));
    assert(!mcu_hal_timeout_is_valid(UINT32_C(0x80000000)));
}

static void test_bound_deadline(void)
{
    fake_clock_t clock = { UINT32_MAX - 2u, 1u };
    mcu_hal_time_source_t source = { fake_now, 100u };
    mcu_hal_time_source_t conflicting = { other_now, 100u };
    mcu_hal_deadline_t deadline;
    bool expired = true;
    mcu_hal_tick_t now = 0u;

    s_clock = &clock;
    mcu_hal_time_unbind();
    assert(mcu_hal_time_now(&now) == MCU_HAL_ESTATE);
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
    assert(mcu_hal_time_bind(&conflicting) == MCU_HAL_EBUSY);
    assert(mcu_hal_time_is_bound());
    assert(mcu_hal_time_resolution_us() == 100u);
    assert(mcu_hal_deadline_start(&deadline, 4u) == MCU_HAL_OK);
    assert(mcu_hal_deadline_expired(&deadline, &expired) == MCU_HAL_OK && !expired);
    assert(mcu_hal_deadline_expired(&deadline, &expired) == MCU_HAL_OK && !expired);
    assert(mcu_hal_deadline_expired(&deadline, &expired) == MCU_HAL_OK && !expired);
    assert(mcu_hal_deadline_expired(&deadline, &expired) == MCU_HAL_OK && expired);
    mcu_hal_time_unbind();
}

static void test_adc_math(void)
{
    uint32_t uv = 0u;
    assert(mcu_hal_adc_raw_to_uv(2048u, 4095u, 3300000u, &uv) == MCU_HAL_OK);
    assert(uv >= 1650000u && uv <= 1650500u);
    assert(mcu_hal_adc_raw_to_uv(4095u, 4095u, 3300000u, &uv) == MCU_HAL_OK);
    assert(uv == 3300000u);
    assert(mcu_hal_adc_raw_to_uv(1u, 0u, 3300000u, &uv) == MCU_HAL_EINVAL);
}

int main(void)
{
    test_time_wrap();
    test_bound_deadline();
    test_adc_math();
    puts("host core tests: PASS");
    return 0;
}

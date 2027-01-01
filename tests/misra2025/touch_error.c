/* A previously valid sample must be invalidated on each service error path. */
#include "mcu_hal/touch.h"
#include <assert.h>
#include <string.h>

static unsigned mode, calls;
static mcu_hal_tick_t tick;
static mcu_hal_tick_t now(void) { return tick; }
static void cancel(void *context) { (void)context; }
static mcu_hal_status_t poll(void *context, mcu_hal_touch_frame_t *frame)
{
    (void)context;
    ++calls;
    frame->buttons = 1u;
    frame->valid_sensors = (mode == 3u) ? 0u : 1u;
    if (mode == 4u) { mcu_hal_time_unbind(); }
    if (mode == 5u) { return MCU_HAL_EBUSY; }
    return mode == 2u ? MCU_HAL_EINVAL : MCU_HAL_OK;
}

int main(void)
{
    const mcu_hal_time_source_t clock = {now, 1u};
    const mcu_hal_touch_caps_t caps = {
        .features = MCU_HAL_TOUCH_CAP_BUTTONS, .sensor_mask = 1u, .button_mask = 1u
    };
    const mcu_hal_touch_ops_t ops = {poll, cancel};
    const mcu_hal_status_t expected[] = {
        MCU_HAL_OK, MCU_HAL_ESTATE, MCU_HAL_EINVAL, MCU_HAL_EIO, MCU_HAL_ESTATE
    };
    for (unsigned n = 1u; n <= 5u; ++n) {
        mcu_hal_touch_t t = {0};
        mode = 0u;
        tick = UINT32_MAX - 1u;
        assert(mcu_hal_time_bind(&clock) == MCU_HAL_OK);
        t.caps = caps;
        t.ops = ops;
        assert(mcu_hal_touch_bind(&t, &t.caps, &ops, NULL, 3u) == MCU_HAL_EINVAL);
        assert(mcu_hal_touch_bind(&t, &caps, &t.ops, NULL, 3u) == MCU_HAL_EINVAL);
        assert(!t.bound && t.ops.poll == poll && t.caps.sensor_mask == 1u);
        t = (mcu_hal_touch_t){0};
        assert(mcu_hal_touch_bind(&t, &caps, &ops, NULL, 3u) == MCU_HAL_OK);
        assert(mcu_hal_touch_service(&t) == MCU_HAL_OK && t.has_sample);
        assert(t.snapshot.frame.buttons == 1u);
        assert(mcu_hal_touch_capabilities(&t, &t.caps) == MCU_HAL_EINVAL);
        assert(t.caps.sensor_mask == 1u);
        assert(mcu_hal_touch_read(&t, &t.snapshot) == MCU_HAL_EINVAL);
        assert(t.snapshot.generation == 1u && t.snapshot.frame.buttons == 1u);
        mode = n;
        calls = 0u;
        if (n == 1u) { mcu_hal_time_unbind(); }
        if (n == 5u) {
            tick = 0u;
            assert(mcu_hal_touch_service(&t) == MCU_HAL_EBUSY && t.has_sample);
            tick = 1u;
            assert(mcu_hal_touch_service(&t) == MCU_HAL_EBUSY);
            assert(t.health == MCU_HAL_ETIMEOUT);
        } else {
            assert(mcu_hal_touch_service(&t) == expected[n]);
            assert(t.health == expected[n] && calls == (n == 1u ? 0u : 1u));
        }
        assert(!t.has_sample && t.snapshot.generation == 1u);
        assert(t.snapshot.frame.buttons == 0u && t.snapshot.frame.valid_sensors == 0u);
        mcu_hal_touch_unbind(&t);
        mcu_hal_time_unbind();
    }
    return 0;
}

#include "mcu_hal/touch.h"
#include <string.h>

static bool valid_caps(const mcu_hal_touch_caps_t *c)
{
    uint8_t i;
    uint32_t used = 0u;
    uint32_t features = (c->button_mask != 0u) ? MCU_HAL_TOUCH_CAP_BUTTONS : 0u;
    if ((c->sensor_mask == 0u) || ((c->button_mask & ~c->sensor_mask) != 0u) ||
        c->scroller_count > MCU_HAL_TOUCH_MAX_SCROLLERS ||
        ((c->features & ~(MCU_HAL_TOUCH_CAP_BUTTONS | MCU_HAL_TOUCH_CAP_SLIDER |
                         MCU_HAL_TOUCH_CAP_WHEEL | MCU_HAL_TOUCH_CAP_RAW)) != 0u)) {
        return false;
    }
    for (i = 0u; i < c->scroller_count; ++i) {
        const mcu_hal_touch_scroller_cap_t *s = &c->scrollers[i];
        if ((s->sensor_mask == 0u) || ((s->sensor_mask & ~c->sensor_mask) != 0u) ||
            ((s->sensor_mask & used) != 0u) || ((s->sensor_mask & c->button_mask) != 0u) ||
            (s->position_bits == 0u) || s->position_bits > 16u) {
            return false;
        }
        if (s->kind == MCU_HAL_TOUCH_SLIDER) {
            features |= MCU_HAL_TOUCH_CAP_SLIDER;
        } else if (s->kind == MCU_HAL_TOUCH_WHEEL) {
            features |= MCU_HAL_TOUCH_CAP_WHEEL;
        } else {
            return false;
        }
        used |= s->sensor_mask;
    }
    return (c->features & ~MCU_HAL_TOUCH_CAP_RAW) == features;
}

static bool valid_frame(const mcu_hal_touch_caps_t *c, const mcu_hal_touch_frame_t *f)
{
    uint8_t i;
    if (((f->valid_sensors | f->calibrating_sensors | f->fault_sensors) & ~c->sensor_mask) != 0u) {
        return false;
    }
    if ((f->valid_sensors & (f->calibrating_sensors | f->fault_sensors)) != 0u) {
        return false;
    }
    if (((f->buttons & ~c->button_mask) != 0u) || ((f->buttons & ~f->valid_sensors) != 0u)) {
        return false;
    }
    for (i = 0u; i < c->scroller_count; ++i) {
        const mcu_hal_touch_scroller_t *s = &f->scrollers[i];
        const mcu_hal_touch_scroller_cap_t *cap = &c->scrollers[i];
        uint32_t maximum = (UINT32_C(1) << cap->position_bits) - 1u;
        if ((!s->valid && s->detected) || ((!s->valid || !s->detected) && (s->position != 0u)) ||
            s->position > maximum ||
            (s->valid && ((f->valid_sensors & cap->sensor_mask) != cap->sensor_mask))) {
            return false;
        }
    }
    return true;
}

mcu_hal_status_t mcu_hal_touch_bind(mcu_hal_touch_t *touch,
    const mcu_hal_touch_caps_t *caps, const mcu_hal_touch_ops_t *ops,
    void *context, mcu_hal_tick_t max_age_ticks)
{
    if ((touch == NULL) || (caps == NULL) || (ops == NULL) || (ops->poll == NULL) || (ops->cancel == NULL) ||
        !mcu_hal_timeout_is_valid(max_age_ticks) || !valid_caps(caps)) {
        return MCU_HAL_EINVAL;
    }
    if (!mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    /* Initial storage must be zero-initialized by the owner. */
    if (touch->bound) {
        return MCU_HAL_EBUSY;
    }
    if ((caps == &touch->caps) || (ops == &touch->ops)) {
        return MCU_HAL_EINVAL;
    }
    (void)memset(touch, 0, sizeof(*touch));
    touch->caps = *caps;
    touch->ops = *ops;
    touch->context = context;
    touch->max_age_ticks = max_age_ticks;
    touch->health = MCU_HAL_EBUSY;
    touch->bound = true;
    return MCU_HAL_OK;
}

void mcu_hal_touch_unbind(mcu_hal_touch_t *touch)
{
    if (touch == NULL) {
        return;
    }
    if (touch->bound) {
        touch->ops.cancel(touch->context);
    }
    (void)memset(touch, 0, sizeof(*touch));
}

mcu_hal_status_t mcu_hal_touch_service(mcu_hal_touch_t *touch)
{
    mcu_hal_touch_frame_t frame = {0};
    mcu_hal_tick_t now;
    mcu_hal_status_t status;
    if ((touch == NULL) || !touch->bound) {
        return MCU_HAL_ESTATE;
    }
    status = mcu_hal_time_now(&now);
    if (status == MCU_HAL_OK) {
        status = touch->ops.poll(touch->context, &frame);
        if (status == MCU_HAL_EBUSY) {
            if (touch->has_sample && mcu_hal_timeout_expired(now, touch->snapshot.published_at,
                                                        touch->max_age_ticks)) {
                touch->has_sample = false;
                touch->health = MCU_HAL_ETIMEOUT;
                (void)memset(&touch->snapshot.frame, 0, sizeof(touch->snapshot.frame));
            }
            return status;
        }
    }
    if (status == MCU_HAL_OK) {
        status = valid_frame(&touch->caps, &frame) ? mcu_hal_time_now(&now) : MCU_HAL_EIO;
    }
    if (status != MCU_HAL_OK) {
        touch->has_sample = false;
        touch->health = status;
        (void)memset(&touch->snapshot.frame, 0, sizeof(touch->snapshot.frame));
        return status;
    }
    touch->snapshot.frame = frame;
    ++touch->snapshot.generation;
    touch->snapshot.published_at = now;
    touch->has_sample = true;
    touch->health = MCU_HAL_OK;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_touch_capabilities(const mcu_hal_touch_t *touch,
    mcu_hal_touch_caps_t *caps)
{
    if ((caps == NULL) || ((touch != NULL) && (caps == &touch->caps))) {
        return MCU_HAL_EINVAL;
    }
    (void)memset(caps, 0, sizeof(*caps));
    if ((touch == NULL) || !touch->bound) {
        return MCU_HAL_ESTATE;
    }
    *caps = touch->caps;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_touch_read(const mcu_hal_touch_t *touch,
    mcu_hal_touch_snapshot_t *snapshot)
{
    mcu_hal_tick_t now;
    mcu_hal_status_t status;
    if ((snapshot == NULL) || ((touch != NULL) && (snapshot == &touch->snapshot))) {
        return MCU_HAL_EINVAL;
    }
    (void)memset(snapshot, 0, sizeof(*snapshot));
    if ((touch == NULL) || !touch->bound) {
        return MCU_HAL_ESTATE;
    }
    if (!touch->has_sample) {
        return touch->health;
    }
    status = mcu_hal_time_now(&now);
    if (status != MCU_HAL_OK) {
        return status;
    }
    if (mcu_hal_timeout_expired(now, touch->snapshot.published_at, touch->max_age_ticks)) {
        return MCU_HAL_ETIMEOUT;
    }
    *snapshot = touch->snapshot;
    return MCU_HAL_OK;
}

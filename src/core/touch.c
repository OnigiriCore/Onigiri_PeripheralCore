#include "mcu_hal/touch.h"
#include <string.h>

static bool valid_caps(const mcu_hal_touch_caps_t *c)
{
    unsigned i;
    uint32_t used = 0, features = c->button_mask ? MCU_HAL_TOUCH_CAP_BUTTONS : 0;
    if (!c->sensor_mask || (c->button_mask & ~c->sensor_mask) ||
        c->scroller_count > MCU_HAL_TOUCH_MAX_SCROLLERS ||
        (c->features & ~(MCU_HAL_TOUCH_CAP_BUTTONS | MCU_HAL_TOUCH_CAP_SLIDER |
                         MCU_HAL_TOUCH_CAP_WHEEL | MCU_HAL_TOUCH_CAP_RAW))) return false;
    for (i = 0; i < c->scroller_count; ++i) {
        const mcu_hal_touch_scroller_cap_t *s = &c->scrollers[i];
        if (!s->sensor_mask || (s->sensor_mask & ~c->sensor_mask) ||
            (s->sensor_mask & used) || (s->sensor_mask & c->button_mask) ||
            !s->position_bits || s->position_bits > 16u) return false;
        if (s->kind == MCU_HAL_TOUCH_SLIDER) features |= MCU_HAL_TOUCH_CAP_SLIDER;
        else if (s->kind == MCU_HAL_TOUCH_WHEEL) features |= MCU_HAL_TOUCH_CAP_WHEEL;
        else return false;
        used |= s->sensor_mask;
    }
    return (c->features & ~MCU_HAL_TOUCH_CAP_RAW) == features;
}

static bool valid_frame(const mcu_hal_touch_caps_t *c, const mcu_hal_touch_frame_t *f)
{
    unsigned i;
    if ((f->valid_sensors | f->calibrating_sensors | f->fault_sensors) & ~c->sensor_mask)
        return false;
    if (f->valid_sensors & (f->calibrating_sensors | f->fault_sensors)) return false;
    if ((f->buttons & ~c->button_mask) || (f->buttons & ~f->valid_sensors)) return false;
    for (i = 0; i < c->scroller_count; ++i) {
        const mcu_hal_touch_scroller_t *s = &f->scrollers[i];
        const mcu_hal_touch_scroller_cap_t *cap = &c->scrollers[i];
        uint32_t maximum = (UINT32_C(1) << cap->position_bits) - 1u;
        if ((!s->valid && s->detected) || ((!s->valid || !s->detected) && s->position) ||
            s->position > maximum ||
            (s->valid && ((f->valid_sensors & cap->sensor_mask) != cap->sensor_mask)))
            return false;
    }
    return true;
}

mcu_hal_status_t mcu_hal_touch_bind(mcu_hal_touch_t *t,
    const mcu_hal_touch_caps_t *caps, const mcu_hal_touch_ops_t *ops,
    void *context, mcu_hal_tick_t max_age)
{
    if (!t || !caps || !ops || !ops->poll || !ops->cancel ||
        !mcu_hal_timeout_is_valid(max_age) || !valid_caps(caps)) return MCU_HAL_EINVAL;
    if (!mcu_hal_time_is_bound()) return MCU_HAL_ESTATE;
    /* Initial storage must be zero-initialized by the owner. */
    if (t->bound) return MCU_HAL_EBUSY;
    memset(t, 0, sizeof(*t));
    t->caps = *caps; t->ops = *ops; t->context = context;
    t->max_age_ticks = max_age; t->health = MCU_HAL_EBUSY; t->bound = true;
    return MCU_HAL_OK;
}

void mcu_hal_touch_unbind(mcu_hal_touch_t *t)
{
    if (!t) return;
    if (t->bound) t->ops.cancel(t->context);
    memset(t, 0, sizeof(*t));
}

mcu_hal_status_t mcu_hal_touch_service(mcu_hal_touch_t *t)
{
    mcu_hal_touch_frame_t frame = {0};
    mcu_hal_tick_t now;
    mcu_hal_status_t status;
    if (!t || !t->bound) return MCU_HAL_ESTATE;
    status = mcu_hal_time_now(&now);
    if (status != MCU_HAL_OK) goto error;
    status = t->ops.poll(t->context, &frame);
    if (status == MCU_HAL_EBUSY) {
        if (t->has_sample && mcu_hal_timeout_expired(now, t->snapshot.published_at,
                                                    t->max_age_ticks)) {
            t->has_sample = false; t->health = MCU_HAL_ETIMEOUT;
            memset(&t->snapshot.frame, 0, sizeof(t->snapshot.frame));
        }
        return status;
    }
    if (status != MCU_HAL_OK) goto error;
    if (!valid_frame(&t->caps, &frame)) { status = MCU_HAL_EIO; goto error; }
    status = mcu_hal_time_now(&now);
    if (status != MCU_HAL_OK) goto error;
    t->snapshot.frame = frame;
    ++t->snapshot.generation;
    t->snapshot.published_at = now;
    t->has_sample = true; t->health = MCU_HAL_OK;
    return MCU_HAL_OK;
error:
    t->has_sample = false; t->health = status;
    memset(&t->snapshot.frame, 0, sizeof(t->snapshot.frame));
    return status;
}

mcu_hal_status_t mcu_hal_touch_capabilities(const mcu_hal_touch_t *t,
    mcu_hal_touch_caps_t *caps)
{
    if (!caps) return MCU_HAL_EINVAL;
    memset(caps, 0, sizeof(*caps));
    if (!t || !t->bound) return MCU_HAL_ESTATE;
    *caps = t->caps;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_touch_read(const mcu_hal_touch_t *t,
    mcu_hal_touch_snapshot_t *out)
{
    mcu_hal_tick_t now;
    mcu_hal_status_t status;
    if (!out) return MCU_HAL_EINVAL;
    memset(out, 0, sizeof(*out));
    if (!t || !t->bound) return MCU_HAL_ESTATE;
    if (!t->has_sample) return t->health;
    status = mcu_hal_time_now(&now);
    if (status != MCU_HAL_OK) return status;
    if (mcu_hal_timeout_expired(now, t->snapshot.published_at, t->max_age_ticks))
        return MCU_HAL_ETIMEOUT;
    *out = t->snapshot;
    return MCU_HAL_OK;
}

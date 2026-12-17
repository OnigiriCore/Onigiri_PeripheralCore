#include <stddef.h>
#include "mcu_hal/time.h"

static mcu_hal_time_source_t s_time_source;

mcu_hal_status_t mcu_hal_time_bind(const mcu_hal_time_source_t *source) {
    if (source == NULL || source->now == NULL || source->resolution_us == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (s_time_source.now != NULL) {
        if (s_time_source.now == source->now &&
            s_time_source.resolution_us == source->resolution_us) {
            return MCU_HAL_OK;
        }
        return MCU_HAL_EBUSY;
    }
    s_time_source = *source;
    return MCU_HAL_OK;
}

void mcu_hal_time_unbind(void) {
    s_time_source.now = NULL;
    s_time_source.resolution_us = 0u;
}

bool mcu_hal_time_is_bound(void) {
    return s_time_source.now != NULL;
}

uint32_t mcu_hal_time_resolution_us(void) {
    return s_time_source.resolution_us;
}

mcu_hal_status_t mcu_hal_time_now(mcu_hal_tick_t *now) {
    if (now == NULL) {
        return MCU_HAL_EINVAL;
    }
    if (s_time_source.now == NULL) {
        return MCU_HAL_ESTATE;
    }
    *now = s_time_source.now();
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_deadline_start(mcu_hal_deadline_t *deadline,
                                        mcu_hal_tick_t timeout) {
    mcu_hal_status_t status;

    if (deadline == NULL || !mcu_hal_timeout_is_valid(timeout)) {
        return MCU_HAL_EINVAL;
    }
    status = mcu_hal_time_now(&deadline->start);
    if (status != MCU_HAL_OK) {
        return status;
    }
    deadline->timeout = timeout;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_deadline_expired(const mcu_hal_deadline_t *deadline,
                                          bool *expired) {
    mcu_hal_tick_t now;
    mcu_hal_status_t status;

    if (deadline == NULL || expired == NULL ||
        !mcu_hal_timeout_is_valid(deadline->timeout)) {
        return MCU_HAL_EINVAL;
    }
    status = mcu_hal_time_now(&now);
    if (status != MCU_HAL_OK) {
        return status;
    }
    *expired = mcu_hal_timeout_expired(now, deadline->start, deadline->timeout);
    return MCU_HAL_OK;
}

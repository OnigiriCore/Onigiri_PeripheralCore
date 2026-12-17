#ifndef MCU_HAL_TIME_H
#define MCU_HAL_TIME_H

#include <stdbool.h>
#include <stdint.h>
#include "status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t mcu_hal_tick_t;
typedef mcu_hal_tick_t (*mcu_hal_time_now_fn_t)(void);

#define MCU_HAL_TIME_MAX_TIMEOUT_TICKS UINT32_C(0x7fffffff)

typedef struct {
    mcu_hal_time_now_fn_t now;
    uint32_t resolution_us;
} mcu_hal_time_source_t;

typedef struct {
    mcu_hal_tick_t start;
    mcu_hal_tick_t timeout;
} mcu_hal_deadline_t;

/* Unsigned modular arithmetic is valid for durations up to half the tick domain. */
static inline mcu_hal_tick_t mcu_hal_elapsed(mcu_hal_tick_t now,
                                             mcu_hal_tick_t then) {
    return (mcu_hal_tick_t)(now - then);
}

static inline bool mcu_hal_timeout_expired(mcu_hal_tick_t now,
                                           mcu_hal_tick_t start,
                                           mcu_hal_tick_t timeout) {
    return mcu_hal_elapsed(now, start) >= timeout;
}

static inline bool mcu_hal_timeout_is_valid(mcu_hal_tick_t timeout) {
    return timeout > 0u && timeout <= MCU_HAL_TIME_MAX_TIMEOUT_TICKS;
}

/* Bind/unbind is an initialization-time operation, not a runtime synchronization API. */
mcu_hal_status_t mcu_hal_time_bind(const mcu_hal_time_source_t *source);
void mcu_hal_time_unbind(void);
bool mcu_hal_time_is_bound(void);
uint32_t mcu_hal_time_resolution_us(void);
mcu_hal_status_t mcu_hal_time_now(mcu_hal_tick_t *now);
mcu_hal_status_t mcu_hal_deadline_start(mcu_hal_deadline_t *deadline,
                                        mcu_hal_tick_t timeout);
mcu_hal_status_t mcu_hal_deadline_expired(const mcu_hal_deadline_t *deadline,
                                          bool *expired);

#ifdef __cplusplus
}
#endif

#endif

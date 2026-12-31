#ifndef MCU_HAL_AK_PMU_H
#define MCU_HAL_AK_PMU_H

#include <stdint.h>
#include <stdbool.h>
#include "status.h"

/* Exclusive ownership. Serialize calls, zero initialize each session and
 * keep the register map alive and immutable until end returns. */
typedef struct {
    volatile uint32_t *control, *select[2];
    const volatile uint32_t *low[8], *high[8];
} mcu_hal_ak_pmu_regs_t;

typedef struct {
    const mcu_hal_ak_pmu_regs_t *regs;
    uint64_t start[8];
    uint32_t selectors[2];
} mcu_hal_ak_pmu_t;

typedef struct {
    uint64_t counts[8];
    uint32_t selectors[2];
} mcu_hal_ak_pmu_sample_t;

/* Elapsed cycles, retired instructions, fetch stalls, branch misses,
 * address hazards, read stalls, write stalls, interrupt latency cycles. */
#define MCU_HAL_AK_PMU_DEFAULT {1, 2, 13, 6, 7, 10, 4, 12}
#define MCU_HAL_AK_PMU_ON UINT32_C(0x8000)

static inline uint64_t mcu_hal_ak_pmu_stopped(const mcu_hal_ak_pmu_regs_t *r,
                                               unsigned i)
{
    uint32_t low = *r->low[i];
    return ((uint64_t)*r->high[i] << 32) | low;
}

static inline mcu_hal_status_t mcu_hal_ak_pmu_begin(
    mcu_hal_ak_pmu_t *s, const mcu_hal_ak_pmu_regs_t *r, const uint8_t events[8])
{
    uint32_t words[2] = {0, 0};
    if (!s || !r || !events || !r->control || !r->select[0] || !r->select[1])
        return MCU_HAL_EINVAL;
    if (s->regs) return MCU_HAL_EBUSY;
    /* Validate all addresses before the first write, outside the window. */
    const volatile uint32_t *addresses[19] = {r->control, r->select[0], r->select[1]};
    for (unsigned i = 0; i < 8; ++i) {
        if (!r->low[i] || !r->high[i]) return MCU_HAL_EINVAL;
        addresses[3+i] = r->low[i];
        addresses[11+i] = r->high[i];
        if (events[i] > 18) return MCU_HAL_ERANGE;
        words[i/4] |= (uint32_t)events[i] << (8*(i%4));
    }
    for (unsigned i = 1; i < 19; ++i)
        for (unsigned j = 0; j < i; ++j)
            if (addresses[i] == addresses[j]) return MCU_HAL_EINVAL;
    if (*r->control != 0) return MCU_HAL_EBUSY;
    for (unsigned i = 0; i < 2; ++i) {
        *r->select[i] = words[i];
        if (*r->select[i] != words[i]) return MCU_HAL_EIO;
        s->selectors[i] = words[i];
    }
    /* Use unsigned deltas so no clear pulse or initial zero is required. */
    for (unsigned i = 0; i < 8; ++i)
        s->start[i] = mcu_hal_ak_pmu_stopped(r, i);
    s->regs = r;
    *r->control = MCU_HAL_AK_PMU_ON;
    if (!(*r->control & MCU_HAL_AK_PMU_ON)) {
        s->regs = 0;
        return MCU_HAL_EIO;
    }
    __asm__ volatile ("" ::: "memory");
    return MCU_HAL_OK;
}

static inline mcu_hal_status_t mcu_hal_ak_pmu_end(
    mcu_hal_ak_pmu_t *s, mcu_hal_ak_pmu_sample_t *out)
{
    __asm__ volatile ("" ::: "memory");
    if (!s) return MCU_HAL_EINVAL;
    const mcu_hal_ak_pmu_regs_t *r = s->regs;
    if (!r) return MCU_HAL_ESTATE;
    uint32_t was = *r->control;
    *r->control = 0;
    s->regs = 0;
    if (!out) return MCU_HAL_EINVAL;
    if (was != MCU_HAL_AK_PMU_ON || *r->control != 0 ||
        *r->select[0] != s->selectors[0] || *r->select[1] != s->selectors[1])
        return MCU_HAL_EIO;
    for (unsigned i = 0; i < 8; ++i)
        out->counts[i] = mcu_hal_ak_pmu_stopped(r, i) - s->start[i];
    out->selectors[0] = s->selectors[0];
    out->selectors[1] = s->selectors[1];
    return MCU_HAL_OK;
}
#endif

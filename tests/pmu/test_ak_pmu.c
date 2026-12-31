#include "mcu_hal/ak_pmu.h"
#include <assert.h>

int main(void)
{
    uint32_t con = 0, sel[2], lo[8] = {0}, hi[8] = {0};
    mcu_hal_ak_pmu_regs_t r = {&con, {sel, sel+1}, {0}, {0}};
    mcu_hal_ak_pmu_t s = {0};
    mcu_hal_ak_pmu_sample_t out;
    uint8_t events[8] = MCU_HAL_AK_PMU_DEFAULT;
    assert(mcu_hal_ak_pmu_end(&s, &out) == MCU_HAL_ESTATE);
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_EINVAL);
    for (unsigned i = 0; i < 8; ++i) {
        r.low[i] = lo+i;
        r.high[i] = hi+i;
    }
    r.low[6] = r.low[7];
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_EINVAL);
    r.low[6] = lo+6;
    r.select[0] = r.control;
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_EINVAL);
    assert(con == 0);
    r.select[0] = sel;
    assert(!mcu_hal_ak_pmu_begin(&s, &r, events));
    assert(mcu_hal_ak_pmu_end(&s, 0) == MCU_HAL_EINVAL);
    assert(!con && !s.regs);
    con = 0x8000;
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_EBUSY);
    con = 0;
    events[7] = 19;
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_ERANGE);
    events[7] = 12;
    lo[0] = hi[0] = UINT32_MAX;
    assert(!mcu_hal_ak_pmu_begin(&s, &r, events));
    assert(con == 0x8000 && sel[0] == 0x060d0201 && sel[1] == 0x0c040a07);
    assert(mcu_hal_ak_pmu_begin(&s, &r, events) == MCU_HAL_EBUSY);
    for (unsigned i = 0; i < 8; ++i) lo[i] = hi[i] = i;
    assert(!mcu_hal_ak_pmu_end(&s, &out));
    assert(!con && out.counts[0] == 1 && out.selectors[1] == sel[1]);
    for (unsigned i = 1; i < 8; ++i)
        assert(out.counts[i] == ((uint64_t)i << 32) + i);
    assert(!mcu_hal_ak_pmu_begin(&s, &r, events));
    ++sel[0];
    assert(mcu_hal_ak_pmu_end(&s, &out) == MCU_HAL_EIO);
    assert(!con && out.counts[0] == 1);
    assert(!mcu_hal_ak_pmu_begin(&s, &r, events));
    con = 0;
    assert(mcu_hal_ak_pmu_end(&s, &out) == MCU_HAL_EIO);
}

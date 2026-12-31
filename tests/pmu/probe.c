#include "ak_pmu_device.h"

mcu_hal_status_t pmu_probe(mcu_hal_ak_pmu_sample_t *sample)
{
    static const uint8_t events[8] = MCU_HAL_AK_PMU_DEFAULT;
    mcu_hal_ak_pmu_t session = {0};
    if (!sample) return MCU_HAL_EINVAL;
    mcu_hal_status_t status = mcu_hal_ak_pmu_begin(&session, &mcu_hal_ak_pmu_device, events);
    if (status != MCU_HAL_OK) return status;
    __asm__ volatile ("nop");
    return mcu_hal_ak_pmu_end(&session, sample);
}

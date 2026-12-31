#ifndef MCU_HAL_PMU_MPS512_H
#define MCU_HAL_PMU_MPS512_H
#include <xc.h>
#if !defined(__XC_DSC__) || !defined(__dsPIC33AK512MPS512__)
#error "Compile for dsPIC33AK512MPS512 with XC-DSC"
#endif
#include "mcu_hal/ak_pmu.h"

static const mcu_hal_ak_pmu_regs_t mcu_hal_ak_pmu_device = {
    &HPCCON, { &HPCSEL0, &HPCSEL1 },
    { &HPCCNTL0, &HPCCNTL1, &HPCCNTL2, &HPCCNTL3,
      &HPCCNTL4, &HPCCNTL5, &HPCCNTL6, &HPCCNTL7 },
    { &HPCCNTH0, &HPCCNTH1, &HPCCNTH2, &HPCCNTH3,
      &HPCCNTH4, &HPCCNTH5, &HPCCNTH6, &HPCCNTH7 }
};
#endif

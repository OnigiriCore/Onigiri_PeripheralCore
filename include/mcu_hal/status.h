#ifndef MCU_HAL_STATUS_H
#define MCU_HAL_STATUS_H

typedef enum {
    MCU_HAL_OK = 0,
    MCU_HAL_EINVAL = -1,
    MCU_HAL_EBUSY = -2,
    MCU_HAL_ETIMEOUT = -3,
    MCU_HAL_EIO = -4,
    MCU_HAL_ENACK = -5,
    MCU_HAL_ECOLLISION = -6,
    MCU_HAL_ENOTSUP = -7,
    MCU_HAL_ESTATE = -8,
    MCU_HAL_ERANGE = -9
} mcu_hal_status_t;

#endif

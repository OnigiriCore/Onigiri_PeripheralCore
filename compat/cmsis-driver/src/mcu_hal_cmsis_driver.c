#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mcu_hal_cmsis_driver.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"

#define CMSIS_DRIVER_IMPL_VERSION ARM_DRIVER_VERSION_MAJOR_MINOR(1, 0)

typedef struct {
    bool bound;
    bool initialized;
    bool powered;
    bool configured;
    bool opened;
    bool busy;
    bool software_ss;
    bool ss_asserted;
    mcu_hal_cmsis_spi_binding_t binding;
    mcu_hal_spi_config_t config;
    uint8_t default_tx;
    uint32_t data_count;
    ARM_SPI_STATUS status;
    ARM_SPI_SignalEvent_t callback;
} cmsis_spi_state_t;

typedef struct {
    bool bound;
    bool initialized;
    bool powered;
    bool opened;
    bool busy;
    bool pending_valid;
    mcu_hal_cmsis_i2c_binding_t binding;
    mcu_hal_i2c_config_t config;
    uint16_t pending_address;
    uint32_t pending_length;
    uint8_t pending_data[MCU_HAL_CMSIS_I2C_PENDING_MAX];
    uint32_t data_count;
    ARM_I2C_STATUS status;
    ARM_I2C_SignalEvent_t callback;
} cmsis_i2c_state_t;

typedef struct {
    bool used;
    ARM_GPIO_Pin_t pin;
    mcu_hal_gpio_config_t config;
    ARM_GPIO_SignalEvent_t callback;
} cmsis_gpio_slot_t;

static cmsis_spi_state_t s_spi;
static cmsis_i2c_state_t s_i2c;
static cmsis_gpio_slot_t s_gpio[MCU_HAL_CMSIS_GPIO_SLOTS];
static mcu_hal_status_t s_last_status = MCU_HAL_OK;

static int32_t map_status(mcu_hal_status_t status)
{
    s_last_status = status;

    switch (status) {
        case MCU_HAL_OK:
            return ARM_DRIVER_OK;
        case MCU_HAL_EBUSY:
            return ARM_DRIVER_ERROR_BUSY;
        case MCU_HAL_ETIMEOUT:
            return ARM_DRIVER_ERROR_TIMEOUT;
        case MCU_HAL_EINVAL:
        case MCU_HAL_ERANGE:
            return ARM_DRIVER_ERROR_PARAMETER;
        case MCU_HAL_ENOTSUP:
            return ARM_DRIVER_ERROR_UNSUPPORTED;
        default:
            return ARM_DRIVER_ERROR;
    }
}

static int32_t record_driver_error(int32_t error, mcu_hal_status_t status)
{
    s_last_status = status;
    return error;
}

void mcu_hal_cmsis_reset(void)
{
    if (s_spi.opened) {
        mcu_hal_spi_close(s_spi.binding.bus);
    }
    if (s_i2c.opened) {
        mcu_hal_i2c_close(s_i2c.binding.bus);
    }

    memset(&s_spi, 0, sizeof(s_spi));
    memset(&s_i2c, 0, sizeof(s_i2c));
    memset(s_gpio, 0, sizeof(s_gpio));

    s_spi.default_tx = UINT8_C(0xFF);
    s_i2c.config.frequency_hz = UINT32_C(100000);
    s_last_status = MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_cmsis_spi0_bind(
    const mcu_hal_cmsis_spi_binding_t *binding)
{
    if (binding == NULL ||
        !mcu_hal_timeout_is_valid(binding->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_spi.opened || s_spi.busy) {
        return MCU_HAL_EBUSY;
    }

    s_spi.binding = *binding;
    s_spi.bound = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_cmsis_i2c0_bind(
    const mcu_hal_cmsis_i2c_binding_t *binding)
{
    if (binding == NULL ||
        !mcu_hal_timeout_is_valid(binding->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_i2c.opened || s_i2c.busy) {
        return MCU_HAL_EBUSY;
    }

    s_i2c.binding = *binding;
    s_i2c.bound = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_cmsis_last_status(void)
{
    return s_last_status;
}

/* ------------------------------------------------------------------------- */
/* SPI                                                                        */
/* ------------------------------------------------------------------------- */

static ARM_DRIVER_VERSION spi_get_version(void)
{
    const ARM_DRIVER_VERSION version = {
        ARM_SPI_API_VERSION,
        CMSIS_DRIVER_IMPL_VERSION,
    };
    return version;
}

static ARM_SPI_CAPABILITIES spi_get_capabilities(void)
{
    ARM_SPI_CAPABILITIES capabilities;
    memset(&capabilities, 0, sizeof(capabilities));
    return capabilities;
}

static int32_t spi_initialize(ARM_SPI_SignalEvent_t callback)
{
    s_spi.callback = callback;
    s_spi.initialized = true;
    return map_status(MCU_HAL_OK);
}

static int32_t spi_uninitialize(void)
{
    if (s_spi.opened) {
        mcu_hal_spi_close(s_spi.binding.bus);
    }
    if (s_spi.ss_asserted && s_spi.binding.set_ss != NULL) {
        (void)s_spi.binding.set_ss(false, s_spi.binding.ss_context);
    }

    s_spi.initialized = false;
    s_spi.powered = false;
    s_spi.configured = false;
    s_spi.opened = false;
    s_spi.busy = false;
    s_spi.software_ss = false;
    s_spi.ss_asserted = false;
    s_spi.callback = NULL;
    return map_status(MCU_HAL_OK);
}

static int32_t spi_power_control(ARM_POWER_STATE state)
{
    if (!s_spi.initialized) {
        return map_status(MCU_HAL_ESTATE);
    }

    switch (state) {
        case ARM_POWER_OFF:
            if (s_spi.opened) {
                mcu_hal_spi_close(s_spi.binding.bus);
            }
            if (s_spi.ss_asserted && s_spi.binding.set_ss != NULL) {
                (void)s_spi.binding.set_ss(false, s_spi.binding.ss_context);
            }
            s_spi.opened = false;
            s_spi.configured = false;
            s_spi.powered = false;
            s_spi.ss_asserted = false;
            return map_status(MCU_HAL_OK);

        case ARM_POWER_FULL:
            if (!s_spi.bound) {
                return map_status(MCU_HAL_ESTATE);
            }
            s_spi.powered = true;
            return map_status(MCU_HAL_OK);

        case ARM_POWER_LOW:
        default:
            return record_driver_error(
                ARM_DRIVER_ERROR_UNSUPPORTED,
                MCU_HAL_ENOTSUP);
    }
}

static mcu_hal_status_t spi_open_native(
    const mcu_hal_spi_config_t *config, bool software_ss)
{
    mcu_hal_status_t status;

    if (!s_spi.bound || !s_spi.initialized || !s_spi.powered) {
        return MCU_HAL_ESTATE;
    }

    if (s_spi.busy || s_spi.ss_asserted) {
        return MCU_HAL_EBUSY;
    }
    if (s_spi.opened) {
        mcu_hal_spi_close(s_spi.binding.bus);
        s_spi.opened = false;
    }
    s_spi.configured = false;
    s_spi.software_ss = false;

    status = mcu_hal_spi_open(s_spi.binding.bus, config);
    if (status == MCU_HAL_OK) {
        s_spi.config = *config;
        s_spi.software_ss = software_ss;
        s_spi.opened = true;
        s_spi.configured = true;
    }
    return status;
}

static int32_t spi_configure(uint32_t control, uint32_t speed_hz)
{
    const uint32_t mode = control & ARM_SPI_CONTROL_Msk;
    const uint32_t format = control & ARM_SPI_FRAME_FORMAT_Msk;
    const uint32_t bits =
        (control & ARM_SPI_DATA_BITS_Msk) >> ARM_SPI_DATA_BITS_Pos;
    const uint32_t order = control & ARM_SPI_BIT_ORDER_Msk;
    const uint32_t ss_mode = control & ARM_SPI_SS_MASTER_MODE_Msk;
    mcu_hal_status_t status;
    mcu_hal_spi_config_t config = {0};
    bool software_ss;

    if (mode != ARM_SPI_MODE_MASTER) {
        return record_driver_error(ARM_SPI_ERROR_MODE, MCU_HAL_ENOTSUP);
    }
    if (speed_hz == 0u) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (bits != 0u && bits != 8u) {
        return record_driver_error(ARM_SPI_ERROR_DATA_BITS, MCU_HAL_ENOTSUP);
    }

    switch (format) {
        case ARM_SPI_CPOL0_CPHA0:
            config.mode = MCU_HAL_SPI_MODE0;
            break;
        case ARM_SPI_CPOL0_CPHA1:
            config.mode = MCU_HAL_SPI_MODE1;
            break;
        case ARM_SPI_CPOL1_CPHA0:
            config.mode = MCU_HAL_SPI_MODE2;
            break;
        case ARM_SPI_CPOL1_CPHA1:
            config.mode = MCU_HAL_SPI_MODE3;
            break;
        default:
            return record_driver_error(
                ARM_SPI_ERROR_FRAME_FORMAT,
                MCU_HAL_ENOTSUP);
    }

    config.bit_order = order == ARM_SPI_LSB_MSB ?
        MCU_HAL_SPI_LSB_FIRST : MCU_HAL_SPI_MSB_FIRST;

    switch (ss_mode) {
        case ARM_SPI_SS_MASTER_UNUSED:
            software_ss = false;
            break;
        case ARM_SPI_SS_MASTER_SW:
            if (s_spi.binding.set_ss == NULL) {
                return record_driver_error(
                    ARM_SPI_ERROR_SS_MODE,
                    MCU_HAL_ENOTSUP);
            }
            software_ss = true;
            break;
        default:
            return record_driver_error(
                ARM_SPI_ERROR_SS_MODE,
                MCU_HAL_ENOTSUP);
    }

    config.frequency_hz = speed_hz;
    config.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    config.chip_select = 0u;
    config.timeout_ticks = s_spi.binding.timeout_ticks;

    status = spi_open_native(&config, software_ss);
    if (status == MCU_HAL_ENOTSUP &&
        config.bit_order == MCU_HAL_SPI_LSB_FIRST) {
        return record_driver_error(ARM_SPI_ERROR_BIT_ORDER, status);
    }
    return map_status(status);
}

static int32_t spi_run(const void *tx, void *rx, uint32_t count)
{
    mcu_hal_spi_transfer_t transfer;
    mcu_hal_status_t status;
    uint32_t event = 0u;

    if (count == 0u || count > (uint32_t)SIZE_MAX) {
        return map_status(MCU_HAL_EINVAL);
    }
    if (!s_spi.opened || !s_spi.configured) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (s_spi.busy) {
        return map_status(MCU_HAL_EBUSY);
    }

    s_spi.busy = true;
    s_spi.status.busy = 1u;
    s_spi.status.data_lost = 0u;
    s_spi.data_count = 0u;

    transfer.tx = (const uint8_t *)tx;
    transfer.rx = (uint8_t *)rx;
    transfer.length = (size_t)count;
    transfer.fill_byte = s_spi.default_tx;

    status = mcu_hal_spi_transfer(s_spi.binding.bus, &transfer);
    if (status == MCU_HAL_OK) {
        s_spi.data_count = count;
        event = ARM_SPI_EVENT_TRANSFER_COMPLETE;
    } else if (status == MCU_HAL_EIO) {
        s_spi.status.data_lost = 1u;
        event = ARM_SPI_EVENT_DATA_LOST;
    }
    if (status == MCU_HAL_EIO || status == MCU_HAL_ETIMEOUT) {
        s_spi.opened = false;
        s_spi.configured = false;
    }

    s_spi.status.busy = 0u;
    s_spi.busy = false;

    if (event != 0u && s_spi.callback != NULL) {
        s_spi.callback(event);
    }
    return map_status(status);
}

static int32_t spi_send(const void *data, uint32_t count)
{
    if (data == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    return spi_run(data, NULL, count);
}

static int32_t spi_receive(void *data, uint32_t count)
{
    if (data == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    return spi_run(NULL, data, count);
}

static int32_t spi_transfer(const void *tx, void *rx, uint32_t count)
{
    if (tx == NULL || rx == NULL) {
        return map_status(MCU_HAL_EINVAL);
    }
    return spi_run(tx, rx, count);
}

static uint32_t spi_get_data_count(void)
{
    return s_spi.data_count;
}

static int32_t spi_control(uint32_t control, uint32_t arg)
{
    const uint32_t operation = control & ARM_SPI_CONTROL_Msk;
    mcu_hal_status_t status;

    if (operation == ARM_SPI_MODE_INACTIVE) {
        if (s_spi.opened) {
            mcu_hal_spi_close(s_spi.binding.bus);
        }
        s_spi.opened = false;
        s_spi.configured = false;
        return map_status(MCU_HAL_OK);
    }

    if (operation == ARM_SPI_MODE_MASTER ||
        operation == ARM_SPI_MODE_SLAVE) {
        return spi_configure(control, arg);
    }

    switch (operation) {
        case ARM_SPI_SET_BUS_SPEED: {
            mcu_hal_spi_config_t config = s_spi.config;
            if (!s_spi.configured || arg == 0u) {
                return map_status(MCU_HAL_EINVAL);
            }
            config.frequency_hz = arg;
            return map_status(spi_open_native(&config, s_spi.software_ss));
        }

        case ARM_SPI_GET_BUS_SPEED:
            if (!s_spi.configured ||
                s_spi.config.frequency_hz > (uint32_t)INT32_MAX) {
                return map_status(MCU_HAL_ESTATE);
            }
            s_last_status = MCU_HAL_OK;
            return (int32_t)s_spi.config.frequency_hz;

        case ARM_SPI_SET_DEFAULT_TX_VALUE:
            s_spi.default_tx = (uint8_t)arg;
            return map_status(MCU_HAL_OK);

        case ARM_SPI_CONTROL_SS:
            if (!s_spi.software_ss || s_spi.binding.set_ss == NULL) {
                return record_driver_error(
                    ARM_SPI_ERROR_SS_MODE,
                    MCU_HAL_ENOTSUP);
            }
            if (arg != ARM_SPI_SS_ACTIVE &&
                arg != ARM_SPI_SS_INACTIVE) {
                return map_status(MCU_HAL_EINVAL);
            }
            status = s_spi.binding.set_ss(
                arg == ARM_SPI_SS_ACTIVE,
                s_spi.binding.ss_context);
            if (status == MCU_HAL_OK) {
                s_spi.ss_asserted = arg == ARM_SPI_SS_ACTIVE;
            }
            return map_status(status);

        case ARM_SPI_ABORT_TRANSFER:
            /* The profile is synchronous, so no transfer remains after return. */
            return s_spi.busy ?
                map_status(MCU_HAL_EBUSY) : map_status(MCU_HAL_OK);

        default:
            return record_driver_error(
                ARM_DRIVER_ERROR_UNSUPPORTED,
                MCU_HAL_ENOTSUP);
    }
}

static ARM_SPI_STATUS spi_get_status(void)
{
    return s_spi.status;
}

ARM_DRIVER_SPI Driver_SPI0 = {
    spi_get_version,
    spi_get_capabilities,
    spi_initialize,
    spi_uninitialize,
    spi_power_control,
    spi_send,
    spi_receive,
    spi_transfer,
    spi_get_data_count,
    spi_control,
    spi_get_status,
};

/* ------------------------------------------------------------------------- */
/* I2C                                                                        */
/* ------------------------------------------------------------------------- */

static ARM_DRIVER_VERSION i2c_get_version(void)
{
    const ARM_DRIVER_VERSION version = {
        ARM_I2C_API_VERSION,
        CMSIS_DRIVER_IMPL_VERSION,
    };
    return version;
}

static ARM_I2C_CAPABILITIES i2c_get_capabilities(void)
{
    ARM_I2C_CAPABILITIES capabilities;
    memset(&capabilities, 0, sizeof(capabilities));
    return capabilities;
}

static int32_t i2c_initialize(ARM_I2C_SignalEvent_t callback)
{
    s_i2c.callback = callback;
    s_i2c.initialized = true;
    return map_status(MCU_HAL_OK);
}

static int32_t i2c_uninitialize(void)
{
    if (s_i2c.opened) {
        mcu_hal_i2c_close(s_i2c.binding.bus);
    }

    s_i2c.initialized = false;
    s_i2c.powered = false;
    s_i2c.opened = false;
    s_i2c.busy = false;
    s_i2c.pending_valid = false;
    s_i2c.pending_length = 0u;
    s_i2c.callback = NULL;
    return map_status(MCU_HAL_OK);
}

static mcu_hal_status_t i2c_open_native(void)
{
    mcu_hal_status_t status;

    if (!s_i2c.bound || !s_i2c.initialized || !s_i2c.powered) {
        return MCU_HAL_ESTATE;
    }

    if (s_i2c.opened) {
        mcu_hal_i2c_close(s_i2c.binding.bus);
        s_i2c.opened = false;
    }

    status = mcu_hal_i2c_open(s_i2c.binding.bus, &s_i2c.config);
    if (status == MCU_HAL_OK) {
        s_i2c.opened = true;
    }
    return status;
}

static int32_t i2c_power_control(ARM_POWER_STATE state)
{
    if (!s_i2c.initialized) {
        return map_status(MCU_HAL_ESTATE);
    }

    switch (state) {
        case ARM_POWER_OFF:
            if (s_i2c.opened) {
                mcu_hal_i2c_close(s_i2c.binding.bus);
            }
            s_i2c.opened = false;
            s_i2c.powered = false;
            s_i2c.pending_valid = false;
            s_i2c.pending_length = 0u;
            return map_status(MCU_HAL_OK);

        case ARM_POWER_FULL:
            if (!s_i2c.bound) {
                return map_status(MCU_HAL_ESTATE);
            }
            s_i2c.powered = true;
            s_i2c.config.timeout_ticks = s_i2c.binding.timeout_ticks;
            if (s_i2c.config.frequency_hz == 0u) {
                s_i2c.config.frequency_hz = UINT32_C(100000);
            }
            return map_status(i2c_open_native());

        case ARM_POWER_LOW:
        default:
            return record_driver_error(
                ARM_DRIVER_ERROR_UNSUPPORTED,
                MCU_HAL_ENOTSUP);
    }
}

static mcu_hal_status_t i2c_master_request_status(
    uint32_t address, const void *data, uint32_t count)
{
    if (data == NULL || count == 0u) {
        return MCU_HAL_EINVAL;
    }
    if ((address & (ARM_I2C_ADDRESS_10BIT | ARM_I2C_ADDRESS_GC)) != 0u) {
        return MCU_HAL_ENOTSUP;
    }
    if (address < UINT32_C(0x08) || address > UINT32_C(0x77)) {
        return MCU_HAL_EINVAL;
    }
    if (!s_i2c.opened) {
        return MCU_HAL_ESTATE;
    }
    return s_i2c.busy ? MCU_HAL_EBUSY : MCU_HAL_OK;
}

static uint32_t i2c_event_for_status(mcu_hal_status_t status)
{
    switch (status) {
        case MCU_HAL_OK:
            return ARM_I2C_EVENT_TRANSFER_DONE;
        case MCU_HAL_ENACK:
            return ARM_I2C_EVENT_TRANSFER_INCOMPLETE |
                   ARM_I2C_EVENT_ADDRESS_NACK;
        case MCU_HAL_ECOLLISION:
            return ARM_I2C_EVENT_TRANSFER_INCOMPLETE |
                   ARM_I2C_EVENT_ARBITRATION_LOST;
        case MCU_HAL_EIO:
            return ARM_I2C_EVENT_TRANSFER_INCOMPLETE |
                   ARM_I2C_EVENT_BUS_ERROR;
        default:
            return ARM_I2C_EVENT_TRANSFER_INCOMPLETE;
    }
}

static int32_t i2c_run(
    uint16_t address,
    const uint8_t *write_data,
    uint32_t write_length,
    uint8_t *read_data,
    uint32_t read_length)
{
    mcu_hal_i2c_transfer_t transfer;
    mcu_hal_status_t status;
    uint32_t event;

    if (!s_i2c.opened) {
        return map_status(MCU_HAL_ESTATE);
    }
    if (s_i2c.busy) {
        return map_status(MCU_HAL_EBUSY);
    }
    if (write_length > (uint32_t)SIZE_MAX ||
        read_length > (uint32_t)SIZE_MAX) {
        return map_status(MCU_HAL_ERANGE);
    }

    s_i2c.busy = true;
    s_i2c.status.busy = 1u;
    s_i2c.status.mode = 1u;
    s_i2c.status.direction = read_length != 0u ? 1u : 0u;
    s_i2c.status.arbitration_lost = 0u;
    s_i2c.status.bus_error = 0u;
    s_i2c.data_count = 0u;

    transfer.address = address;
    transfer.write_data = write_data;
    transfer.write_length = (size_t)write_length;
    transfer.read_data = read_data;
    transfer.read_length = (size_t)read_length;

    status = mcu_hal_i2c_transfer(s_i2c.binding.bus, &transfer);
    if (status == MCU_HAL_OK) {
        s_i2c.data_count = write_length + read_length;
    }
    s_i2c.status.arbitration_lost =
        status == MCU_HAL_ECOLLISION ? 1u : 0u;
    s_i2c.status.bus_error = status == MCU_HAL_EIO ? 1u : 0u;
    s_i2c.status.busy = 0u;
    s_i2c.busy = false;

    event = i2c_event_for_status(status);
    if (s_i2c.callback != NULL) {
        s_i2c.callback(event);
    }
    return map_status(status);
}

static int32_t i2c_master_transmit(
    uint32_t address,
    const uint8_t *data,
    uint32_t count,
    bool transfer_pending)
{
    const mcu_hal_status_t status = i2c_master_request_status(address, data, count);
    if (status != MCU_HAL_OK) {
        return map_status(status);
    }

    if (transfer_pending) {
        if (s_i2c.pending_valid &&
            s_i2c.pending_address != (uint16_t)address) {
            return map_status(MCU_HAL_EBUSY);
        }
        if (count > MCU_HAL_CMSIS_I2C_PENDING_MAX -
                    s_i2c.pending_length) {
            return map_status(MCU_HAL_ERANGE);
        }

        memcpy(&s_i2c.pending_data[s_i2c.pending_length], data, count);
        s_i2c.pending_address = (uint16_t)address;
        s_i2c.pending_length += count;
        s_i2c.pending_valid = true;
        s_i2c.data_count = count;
        return map_status(MCU_HAL_OK);
    }

    if (s_i2c.pending_valid) {
        uint32_t total;
        if (s_i2c.pending_address != (uint16_t)address ||
            count > MCU_HAL_CMSIS_I2C_PENDING_MAX -
                    s_i2c.pending_length) {
            return map_status(MCU_HAL_EBUSY);
        }
        memcpy(&s_i2c.pending_data[s_i2c.pending_length], data, count);
        total = s_i2c.pending_length + count;
        s_i2c.pending_valid = false;
        s_i2c.pending_length = 0u;
        return i2c_run(
            (uint16_t)address,
            s_i2c.pending_data,
            total,
            NULL,
            0u);
    }

    return i2c_run((uint16_t)address, data, count, NULL, 0u);
}

static int32_t i2c_master_receive(
    uint32_t address,
    uint8_t *data,
    uint32_t count,
    bool transfer_pending)
{
    uint32_t write_length = 0u;
    const uint8_t *write_data = NULL;

    const mcu_hal_status_t status = i2c_master_request_status(address, data, count);
    if (status != MCU_HAL_OK) {
        return map_status(status);
    }
    if (transfer_pending) {
        return record_driver_error(
            ARM_DRIVER_ERROR_UNSUPPORTED,
            MCU_HAL_ENOTSUP);
    }

    if (s_i2c.pending_valid) {
        if (s_i2c.pending_address != (uint16_t)address) {
            return map_status(MCU_HAL_EBUSY);
        }
        write_data = s_i2c.pending_data;
        write_length = s_i2c.pending_length;
        s_i2c.pending_valid = false;
        s_i2c.pending_length = 0u;
    }

    return i2c_run(
        (uint16_t)address,
        write_data,
        write_length,
        data,
        count);
}

static int32_t i2c_slave_transmit(const uint8_t *data, uint32_t count)
{
    (void)data;
    (void)count;
    return record_driver_error(
        ARM_DRIVER_ERROR_UNSUPPORTED,
        MCU_HAL_ENOTSUP);
}

static int32_t i2c_slave_receive(uint8_t *data, uint32_t count)
{
    (void)data;
    (void)count;
    return record_driver_error(
        ARM_DRIVER_ERROR_UNSUPPORTED,
        MCU_HAL_ENOTSUP);
}

static int32_t i2c_get_data_count(void)
{
    return s_i2c.data_count <= (uint32_t)INT32_MAX ?
        (int32_t)s_i2c.data_count : ARM_DRIVER_ERROR;
}

static int32_t i2c_control(uint32_t control, uint32_t arg)
{
    switch (control) {
        case ARM_I2C_BUS_SPEED:
            switch (arg) {
                case ARM_I2C_BUS_SPEED_STANDARD:
                    s_i2c.config.frequency_hz = UINT32_C(100000);
                    break;
                case ARM_I2C_BUS_SPEED_FAST:
                    s_i2c.config.frequency_hz = UINT32_C(400000);
                    break;
                default:
                    return record_driver_error(
                        ARM_DRIVER_ERROR_UNSUPPORTED,
                        MCU_HAL_ENOTSUP);
            }
            return map_status(i2c_open_native());

        case ARM_I2C_ABORT_TRANSFER:
            if (s_i2c.busy) {
                return map_status(MCU_HAL_EBUSY);
            }
            s_i2c.pending_valid = false;
            s_i2c.pending_length = 0u;
            return map_status(MCU_HAL_OK);

        case ARM_I2C_OWN_ADDRESS:
        case ARM_I2C_BUS_CLEAR:
        default:
            return record_driver_error(
                ARM_DRIVER_ERROR_UNSUPPORTED,
                MCU_HAL_ENOTSUP);
    }
}

static ARM_I2C_STATUS i2c_get_status(void)
{
    return s_i2c.status;
}

ARM_DRIVER_I2C Driver_I2C0 = {
    i2c_get_version,
    i2c_get_capabilities,
    i2c_initialize,
    i2c_uninitialize,
    i2c_power_control,
    i2c_master_transmit,
    i2c_master_receive,
    i2c_slave_transmit,
    i2c_slave_receive,
    i2c_get_data_count,
    i2c_control,
    i2c_get_status,
};

/* ------------------------------------------------------------------------- */
/* GPIO                                                                       */
/* ------------------------------------------------------------------------- */

static cmsis_gpio_slot_t *gpio_find(ARM_GPIO_Pin_t pin, bool create)
{
    size_t index;
    cmsis_gpio_slot_t *free_slot = NULL;

    for (index = 0u; index < MCU_HAL_CMSIS_GPIO_SLOTS; ++index) {
        if (s_gpio[index].used && s_gpio[index].pin == pin) {
            return &s_gpio[index];
        }
        if (!s_gpio[index].used && free_slot == NULL) {
            free_slot = &s_gpio[index];
        }
    }

    if (!create || free_slot == NULL || pin > UINT16_MAX) {
        return NULL;
    }

    memset(free_slot, 0, sizeof(*free_slot));
    free_slot->used = true;
    free_slot->pin = pin;
    free_slot->config.direction = MCU_HAL_GPIO_INPUT;
    free_slot->config.drive = MCU_HAL_GPIO_PUSH_PULL;
    return free_slot;
}

static int32_t gpio_apply(cmsis_gpio_slot_t *slot)
{
    if (slot == NULL || slot->pin > UINT16_MAX) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    return map_status(mcu_hal_gpio_configure(
        (mcu_hal_gpio_t)slot->pin,
        &slot->config));
}

static int32_t gpio_setup(
    ARM_GPIO_Pin_t pin,
    ARM_GPIO_SignalEvent_t callback)
{
    cmsis_gpio_slot_t *slot = gpio_find(pin, true);
    if (slot == NULL) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    slot->callback = callback;
    return gpio_apply(slot);
}

static int32_t gpio_set_direction(
    ARM_GPIO_Pin_t pin,
    ARM_GPIO_DIRECTION direction)
{
    cmsis_gpio_slot_t *slot;
    if (pin > UINT16_MAX) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    if (direction != ARM_GPIO_INPUT && direction != ARM_GPIO_OUTPUT) {
        return map_status(MCU_HAL_EINVAL);
    }
    slot = gpio_find(pin, true);
    if (slot == NULL) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    slot->config.direction = direction == ARM_GPIO_OUTPUT ?
        MCU_HAL_GPIO_OUTPUT : MCU_HAL_GPIO_INPUT;
    return gpio_apply(slot);
}

static int32_t gpio_set_output_mode(
    ARM_GPIO_Pin_t pin,
    ARM_GPIO_OUTPUT_MODE mode)
{
    cmsis_gpio_slot_t *slot;
    if (pin > UINT16_MAX) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    if (mode != ARM_GPIO_PUSH_PULL && mode != ARM_GPIO_OPEN_DRAIN) {
        return map_status(MCU_HAL_EINVAL);
    }
    slot = gpio_find(pin, true);
    if (slot == NULL) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    slot->config.drive = mode == ARM_GPIO_OPEN_DRAIN ?
        MCU_HAL_GPIO_OPEN_DRAIN : MCU_HAL_GPIO_PUSH_PULL;
    return gpio_apply(slot);
}

static int32_t gpio_set_pull(
    ARM_GPIO_Pin_t pin,
    ARM_GPIO_PULL_RESISTOR resistor)
{
    cmsis_gpio_slot_t *slot;
    if (pin > UINT16_MAX) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    if (resistor == ARM_GPIO_PULL_DOWN) {
        return record_driver_error(
            ARM_DRIVER_ERROR_UNSUPPORTED,
            MCU_HAL_ENOTSUP);
    }
    if (resistor != ARM_GPIO_PULL_NONE &&
        resistor != ARM_GPIO_PULL_UP) {
        return map_status(MCU_HAL_EINVAL);
    }
    slot = gpio_find(pin, true);
    if (slot == NULL) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    slot->config.pull_up = resistor == ARM_GPIO_PULL_UP;
    return gpio_apply(slot);
}

static int32_t gpio_set_event_trigger(
    ARM_GPIO_Pin_t pin,
    ARM_GPIO_EVENT_TRIGGER trigger)
{
    if (gpio_find(pin, true) == NULL) {
        return record_driver_error(ARM_GPIO_ERROR_PIN, MCU_HAL_EINVAL);
    }
    if (trigger != ARM_GPIO_TRIGGER_NONE) {
        return record_driver_error(
            ARM_DRIVER_ERROR_UNSUPPORTED,
            MCU_HAL_ENOTSUP);
    }
    return map_status(MCU_HAL_OK);
}

static void gpio_set_output(ARM_GPIO_Pin_t pin, uint32_t value)
{
    if (pin > UINT16_MAX) {
        s_last_status = MCU_HAL_EINVAL;
        return;
    }
    s_last_status = mcu_hal_gpio_write(
        (mcu_hal_gpio_t)pin,
        value != 0u);
}

static uint32_t gpio_get_input(ARM_GPIO_Pin_t pin)
{
    bool level = false;
    if (pin > UINT16_MAX) {
        s_last_status = MCU_HAL_EINVAL;
        return 0u;
    }
    s_last_status = mcu_hal_gpio_read((mcu_hal_gpio_t)pin, &level);
    return s_last_status == MCU_HAL_OK && level ? 1u : 0u;
}

ARM_DRIVER_GPIO Driver_GPIO0 = {
    gpio_setup,
    gpio_set_direction,
    gpio_set_output_mode,
    gpio_set_pull,
    gpio_set_event_trigger,
    gpio_set_output,
    gpio_get_input,
};

#include <xc.h>
#include "mc_board.h"
#include "mc_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/time.h"

static mcu_hal_status_t p32_target_adc_open(
    const mcu_hal_adc_config_t *cfg);
static mcu_hal_status_t p32_target_adc_read(
    uint16_t *raw, mcu_hal_tick_t timeout_ticks);
static void p32_target_adc_close(void);

#define P32_SPI_REGS SERCOM0_REGS
#define P32_I2C_REGS SERCOM1_REGS
#define P32_SERCOM_CLOCK_HZ PIC32CM_MC_SERCOM_CLOCK_HZ
#define P32_SPI_CS_TOKEN PIC32CM_MC_SPI_CS
#define P32_SPI_CS_SET(high) mc_hal_spi_cs_set(high)
#define P32_PLATFORM_READY() mc_hal_platform_is_ready()
#define P32_SPI_MODE_MASTER SERCOM_SPI_CTRLA_MODE_SPI_MASTER
#define P32_SPI_DOPO SERCOM_SPI_CTRLA_DOPO_0x0
#define P32_SPI_DIPO SERCOM_SPI_CTRLA_DIPO_PAD2
#define P32_SPI_CPOL_LOW SERCOM_SPI_CTRLA_CPOL_IDLE_LOW
#define P32_SPI_CPOL_HIGH SERCOM_SPI_CTRLA_CPOL_IDLE_HIGH
#define P32_SPI_CHSIZE_8 SERCOM_SPI_CTRLB_CHSIZE_8_BIT
#define P32_ADC_CHANNEL PIC32CM_MC_ADC_CHANNEL
#define P32_ADC_REFERENCE MCU_HAL_ADC_REF_INTERNAL
#define P32_ADC_OPEN(cfg) p32_target_adc_open(cfg)
#define P32_ADC_READ(raw, timeout) p32_target_adc_read(raw, timeout)
#define P32_ADC_CLOSE() p32_target_adc_close()
#define P32_GPIO_BINDING_COUNT 1u
#define P32_GPIO_CONFIGURE(pin, cfg) mc_hal_gpio_configure_token((pin), (cfg))
#define P32_GPIO_WRITE(pin, level) mc_hal_gpio_write_token((pin), (level))
#define P32_GPIO_READ(pin, level) mc_hal_gpio_read_token((pin), (level))
#define P32_PWM_COUNT 1u
#define P32_PWM_CENTER_ALIGNED true
#define P32_PWM_ATOMIC_UPDATE true
#define P32_PWM_SAFE_STOP true
#define P32_PWM_REGS TCC0_REGS
#define P32_PWM_SOURCE_CLOCK_HZ PIC32CM_MC_PWM_CLOCK_HZ
#define P32_PWM_MAX_PERIOD PIC32CM_MC_PWM_MAX_PERIOD
#define P32_PWM_ROUTE(peripheral, high_z, level) \
    mc_hal_pwm_route((peripheral), (high_z), (level))

#include "../pic32cm_common/pic32cm_sercom_hal.inc"
#include "../pic32cm_common/pic32cm_tcc_pwm.inc"
#include "../pic32cm_common/pic32cm_standard_adc.inc"

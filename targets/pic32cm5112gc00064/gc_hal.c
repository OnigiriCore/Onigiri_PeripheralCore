#include <xc.h>
#include "gc_board.h"
#include "gc_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/time.h"

static mcu_hal_status_t p32_target_adc_open(
    const mcu_hal_adc_config_t *cfg);
static mcu_hal_status_t p32_target_adc_read(
    uint16_t *raw, mcu_hal_tick_t timeout_ticks);
static void p32_target_adc_close(void);

#define P32_SPI_REGS SERCOM4_REGS
#define P32_I2C_REGS SERCOM5_REGS
#define P32_SERCOM_CLOCK_HZ PIC32CM_GC_SERCOM_CLOCK_HZ
#define P32_SPI_CS_TOKEN PIC32CM_GC_SPI_CS
#define P32_SPI_CS_SET(high) gc_hal_spi_cs_set(high)
#define P32_PLATFORM_READY() gc_hal_platform_is_ready()
#define P32_SPI_MODE_MASTER SERCOM_SPI_CTRLA_MODE_MASTER
#define P32_SPI_DOPO SERCOM_SPI_CTRLA_DOPO_PAD0
#define P32_SPI_DIPO SERCOM_SPI_CTRLA_DIPO_PAD2
#define P32_SPI_CPOL_LOW SERCOM_SPI_CTRLA_CPOL_LOW
#define P32_SPI_CPOL_HIGH SERCOM_SPI_CTRLA_CPOL_HIGH
#define P32_SPI_CHSIZE_8 SERCOM_SPI_CTRLB_CHSIZE_8BITS
#define P32_ADC_CHANNEL PIC32CM_GC_ADC_CHANNEL
#define P32_ADC_OPEN(cfg) p32_target_adc_open(cfg)
#define P32_ADC_READ(raw, timeout) p32_target_adc_read(raw, timeout)
#define P32_ADC_CLOSE() p32_target_adc_close()

#include "../pic32cm_common/pic32cm_sercom_hal.inc"

static mcu_hal_status_t gc_adc_wait_sync(
    uint32_t mask,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;
    while ((ADC_REGS->ADC_SYNCBUSY & mask) != 0u) {
        status = p32_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_target_adc_open(
    const mcu_hal_adc_config_t *cfg)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status =
        mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    ADC_REGS->ADC_CTRLA = ADC_CTRLA_SWRST_Msk;
    status = gc_adc_wait_sync(ADC_SYNCBUSY_SWRST_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }

    ADC_REGS->ADC_CTRLD =
        ADC_CTRLD_CTLCKDIV(1u) |
        ADC_CTRLD_CHNEN0_Msk |
        ADC_CTRLD_ANLEN0_Msk |
        ADC_CTRLD_VREFSEL_AVDD_AVSS;
    ADC_REGS->CONFIG[0].ADC_CORCTRL =
        ADC_CORCTRL_SAMC(15u) |
        ADC_CORCTRL_SELRES_12_BITS |
        ADC_CORCTRL_ADCDIV(1u);
    ADC_REGS->CONFIG[0].ADC_CHNCFG4 =
        ADC_CHNCFG4_TRGSRC4_GLOBAL_SOFTWARE_TRIGGER;
    ADC_REGS->ADC_CTRLB =
        ADC_CTRLB_ADCHSEL(PIC32CM_GC_ADC_CHANNEL) |
        ADC_CTRLB_SWCNVEN_Msk;
    ADC_REGS->ADC_CTLINTFLAG = ADC_CTLINTFLAG_Msk;
    ADC_REGS->INT[0].ADC_INTFLAG = ADC_INTFLAG_Msk;
    ADC_REGS->ADC_CTRLA =
        ADC_CTRLA_ANAEN_Msk |
        ADC_CTRLA_AIPMPEN_Msk |
        ADC_CTRLA_ENABLE_Msk;
    status = gc_adc_wait_sync(ADC_SYNCBUSY_ENABLE_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    while ((ADC_REGS->ADC_CTLINTFLAG &
            ADC_CTLINTFLAG_CRRDY(1u)) == 0u) {
        status = p32_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            ADC_REGS->ADC_CTRLA &= ~ADC_CTRLA_ENABLE_Msk;
            return status;
        }
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_target_adc_read(
    uint16_t *raw,
    mcu_hal_tick_t timeout_ticks)
{
    const uint32_t ready_mask =
        ADC_INTFLAG_CHRDY(UINT32_C(1) << PIC32CM_GC_ADC_CHANNEL);
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status =
        mcu_hal_deadline_start(&deadline, timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    ADC_REGS->INT[0].ADC_INTFLAG = ready_mask;
    ADC_REGS->ADC_CTRLB |= ADC_CTRLB_GSWTRG_Msk;
    P32_HAL_TEST_HOOK(P32_HOOK_ADC_TRIGGER);
    while ((ADC_REGS->INT[0].ADC_INTFLAG & ready_mask) == 0u) {
        status = p32_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    *raw = (uint16_t)((ADC_REGS->ADC_CHRDYDAT &
                       ADC_CHRDYDAT_CHRDYDAT_Msk) >>
                      ADC_CHRDYDAT_CHRDYDAT_Pos);
    ADC_REGS->INT[0].ADC_INTFLAG = ready_mask;
    return MCU_HAL_OK;
}

static void p32_target_adc_close(void)
{
    ADC_REGS->ADC_CTRLA &= ~ADC_CTRLA_ENABLE_Msk;
}

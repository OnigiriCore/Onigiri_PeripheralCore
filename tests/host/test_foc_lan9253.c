#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mcu_hal/time.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/foc.h"
#include "mcu_hal/ethercat.h"

static uint32_t s_tick = 100u;
static mcu_hal_tick_t mock_now(void) { return ++s_tick; }

static uint32_t s_lan_csr_data = 0u;
static uint32_t s_lan_al_ctrl = ECAT_AL_STATE_INIT;
static uint32_t s_lan_al_status = ECAT_AL_STATE_INIT;
static uint32_t s_lan_wdt_status = 1u;
static uint8_t s_pram_rx[16];
static uint8_t s_pram_tx[16];
static unsigned s_pram_rd_idx = 0u, s_pram_wr_idx = 0u;

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

mcu_hal_status_t mcu_hal_spi_open(uint8_t bus, const mcu_hal_spi_config_t *cfg)
{ (void)bus; (void)cfg; return MCU_HAL_OK; }
void mcu_hal_spi_close(uint8_t bus) { (void)bus; }

mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus, const mcu_hal_spi_transfer_t *xfer)
{
    uint8_t cmd; uint16_t addr;
    (void)bus;
    assert(xfer && xfer->tx && xfer->length == 7u);
    cmd = xfer->tx[0];
    addr = (uint16_t)(((uint16_t)xfer->tx[1] << 8) | xfer->tx[2]);
    if (cmd == LAN9253_SPI_CMD_READ) {
        uint32_t v = 0u;
        if (addr == LAN9253_REG_BYTE_TEST) v = LAN9253_BYTE_TEST_MAGIC;
        else if (addr == LAN9253_REG_HW_CFG) v = LAN9253_HW_CFG_READY_BIT;
        else if (addr == LAN9253_REG_ECAT_CSR_CMD) v = 0u;
        else if (addr == LAN9253_REG_ECAT_CSR_DATA) v = s_lan_csr_data;
        else if (addr == LAN9253_REG_ECAT_PRAM_RD_CMD) v = 0u;
        else if (addr == LAN9253_REG_ECAT_PRAM_WR_CMD) v = 0u;
        else if (addr == LAN9253_REG_PRAM_RD_FIFO) {
            v = le32(&s_pram_rx[(s_pram_rd_idx++ & 3u) * 4u]);
        }
        if (xfer->rx) put_le32(&xfer->rx[3], v);
    } else if (cmd == LAN9253_SPI_CMD_WRITE) {
        uint32_t v = le32(&xfer->tx[3]);
        if (addr == LAN9253_REG_ECAT_CSR_DATA) s_lan_csr_data = v;
        else if (addr == LAN9253_REG_ECAT_CSR_CMD) {
            uint16_t csr = (uint16_t)(v & 0xFFFFu);
            bool is_rd = (v & LAN9253_CSR_READ_BIT) != 0u;
            if (is_rd) {
                if (csr == ECAT_CSR_AL_CONTROL) s_lan_csr_data = s_lan_al_ctrl;
                else if (csr == ECAT_CSR_AL_STATUS) s_lan_csr_data = s_lan_al_status;
                else if (csr == ECAT_CSR_WDT_STATUS) s_lan_csr_data = s_lan_wdt_status;
            } else {
                if (csr == ECAT_CSR_AL_STATUS) s_lan_al_status = v ? s_lan_csr_data : 0u;
            }
        } else if (addr == LAN9253_REG_ECAT_PRAM_RD_CMD) {
            s_pram_rd_idx = 0u;
        } else if (addr == LAN9253_REG_ECAT_PRAM_WR_CMD) {
            s_pram_wr_idx = 0u;
        } else if (addr == LAN9253_REG_PRAM_WR_FIFO) {
            put_le32(&s_pram_tx[(s_pram_wr_idx++ & 3u) * 4u], v);
        }
    }
    return MCU_HAL_OK;
}

static void test_inverse_clarke_beta_gain(void)
{
    const struct {
        uint16_t angle;
        int16_t id_ref;
        int16_t iq_ref;
        int32_t expected_v_minus_w;
    } vectors[] = {
        {0u, 16000, 0, 0},
        {0u, 0, 16000, 1590},
        {0u, 0, -16000, -1590},
        {16384u, 16000, 0, 1590},
        {49152u, 16000, 0, -1590},
    };
    for (size_t k = 0u; k < sizeof(vectors) / sizeof(vectors[0]); ++k) {
        mcu_hal_foc_t foc;
        const mcu_hal_foc_input_t in = {
            .vbus_raw = 2000u,
            .id_ref_q15 = vectors[k].id_ref,
            .iq_ref_q15 = vectors[k].iq_ref,
            .angle_step_u16 = vectors[k].angle,
            .enable_outputs = true,
        };
        assert(mcu_hal_foc_init(&foc, 4000u, 80u, 32768, 0) == MCU_HAL_OK);
        assert(mcu_hal_foc_step(&foc, &in) == MCU_HAL_OK);
        assert(foc.outputs_enabled);
        /* 1880 * sqrt(3) * beta / 32768, with Q15/LUT roundoff. */
        const int32_t span = (int32_t)foc.duty_v - (int32_t)foc.duty_w;
        assert(span >= vectors[k].expected_v_minus_w - 2 &&
               span <= vectors[k].expected_v_minus_w + 2);
    }
}

int main(void)
{
    const mcu_hal_time_source_t ts = { mock_now, 2u };
    mcu_hal_foc_t foc;
    mcu_hal_lan9253_t esc;
    mcu_hal_foc_input_t in;
    unsigned k;

    test_inverse_clarke_beta_gain();
    assert(mcu_hal_time_bind(&ts) == MCU_HAL_OK);
    assert(mcu_hal_foc_init(&foc, MCU_HAL_FOC_PWM_PERIOD_TICKS,
                            MCU_HAL_FOC_DEADTIME_MIN_TICKS, 8192, 512) == MCU_HAL_OK);
    assert(mcu_hal_lan9253_init(&esc, 0u, 1000u) == MCU_HAL_OK);
    assert(esc.al_state == ECAT_AL_STATE_INIT);

    s_lan_al_ctrl = ECAT_AL_STATE_PREOP;
    assert(mcu_hal_lan9253_cycle(&esc, 0u) == MCU_HAL_OK);
    assert(esc.al_state == ECAT_AL_STATE_PREOP);

    s_lan_al_ctrl = ECAT_AL_STATE_SAFEOP;
    assert(mcu_hal_lan9253_cycle(&esc, 0u) == MCU_HAL_OK);
    assert(esc.al_state == ECAT_AL_STATE_SAFEOP);

    memset(s_pram_rx, 0, sizeof(s_pram_rx));
    s_pram_rx[0] = 0x0Fu; s_pram_rx[1] = 0x00u;
    s_pram_rx[4] = (uint8_t)(4000 & 0xFF); s_pram_rx[5] = (uint8_t)(4000 >> 8);
    s_pram_rx[6] = 0x00u; s_pram_rx[7] = 0x01u;

    s_lan_al_ctrl = ECAT_AL_STATE_OP;
    assert(mcu_hal_lan9253_cycle(&esc, 0u) == MCU_HAL_OK);
    assert(esc.al_state == ECAT_AL_STATE_OP);
    assert(esc.rxpdo.controlword == 0x000Fu);
    assert(esc.rxpdo.target_iq_q15 == 4000);

    for (k = 0u; k < 100u; ++k) {
        in.ia_q15 = 500;
        in.ib_q15 = -250;
        in.vbus_raw = 2400u;
        in.id_ref_q15 = esc.rxpdo.target_id_q15;
        in.iq_ref_q15 = esc.rxpdo.target_iq_q15;
        in.angle_step_u16 = esc.rxpdo.angle_step_u16;
        in.enable_outputs = (esc.al_state == ECAT_AL_STATE_OP);
        assert(mcu_hal_foc_step(&foc, &in) == MCU_HAL_OK);
        assert(foc.outputs_enabled);
        assert(foc.duty_u >= MCU_HAL_FOC_PWM_MIN_DUTY_TICKS &&
               foc.duty_u <= MCU_HAL_FOC_PWM_MAX_DUTY_TICKS);
        assert(foc.duty_v >= MCU_HAL_FOC_PWM_MIN_DUTY_TICKS &&
               foc.duty_v <= MCU_HAL_FOC_PWM_MAX_DUTY_TICKS);
        assert(foc.duty_w >= MCU_HAL_FOC_PWM_MIN_DUTY_TICKS &&
               foc.duty_w <= MCU_HAL_FOC_PWM_MAX_DUTY_TICKS);
    }

    s_lan_wdt_status = 0u;
    assert(mcu_hal_lan9253_cycle(&esc, 0u) == MCU_HAL_OK);
    assert(esc.al_state == ECAT_AL_STATE_SAFEOP);

    in.ia_q15 = 30000;
    assert(mcu_hal_foc_step(&foc, &in) == MCU_HAL_ERANGE);
    assert(!foc.outputs_enabled);
    assert((foc.fault_mask & MCU_HAL_FOC_FAULT_OVERCURRENT) != 0u);

    puts("host FOC + LAN9253 EtherCAT integration tests: PASS");
    return 0;
}

#include "mcu_hal/ethercat.h"
#include "mcu_hal/spi.h"
#include <stddef.h>
#include <string.h>

static uint32_t load_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t load_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void store_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

mcu_hal_status_t mcu_hal_lan9253_reg_read32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t *val)
{
    uint8_t tx[7] = { LAN9253_SPI_CMD_READ, (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFu), 0, 0, 0, 0 };
    uint8_t rx[7] = { 0 };
    mcu_hal_spi_transfer_t xfer = { tx, rx, sizeof(tx), 0u };
    mcu_hal_status_t st;
    if (!esc || !val) return MCU_HAL_EINVAL;
    st = mcu_hal_spi_transfer(esc->spi_bus, &xfer);
    if (st != MCU_HAL_OK) return st;
    *val = load_le32(&rx[3]);
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_lan9253_reg_write32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t val)
{
    uint8_t tx[7] = { LAN9253_SPI_CMD_WRITE, (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFu), 0, 0, 0, 0 };
    mcu_hal_spi_transfer_t xfer = { tx, NULL, sizeof(tx), 0u };
    if (!esc) return MCU_HAL_EINVAL;
    store_le32(&tx[3], val);
    return mcu_hal_spi_transfer(esc->spi_bus, &xfer);
}

static mcu_hal_status_t wait_csr_idle(const mcu_hal_lan9253_t *esc)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    if (st != MCU_HAL_OK) return st;
    for (;;) {
        uint32_t cmd = 0u;
        bool expired = false;
        st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_ECAT_CSR_CMD, &cmd);
        if (st != MCU_HAL_OK) return st;
        if ((cmd & LAN9253_CSR_BUSY_BIT) == 0u) return MCU_HAL_OK;
        st = mcu_hal_deadline_expired(&dl, &expired);
        if (st != MCU_HAL_OK) return st;
        if (expired) return MCU_HAL_ETIMEOUT;
    }
}

mcu_hal_status_t mcu_hal_lan9253_csr_read32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t *val)
{
    mcu_hal_status_t st;
    uint32_t cmd;
    if (!esc || !val || (size != 1u && size != 2u && size != 4u)) return MCU_HAL_EINVAL;
    cmd = LAN9253_CSR_BUSY_BIT | LAN9253_CSR_READ_BIT | ((uint32_t)size << 16) | (uint32_t)csr_addr;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_CSR_CMD, cmd);
    if (st != MCU_HAL_OK) return st;
    st = wait_csr_idle(esc);
    if (st != MCU_HAL_OK) return st;
    return mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_ECAT_CSR_DATA, val);
}

mcu_hal_status_t mcu_hal_lan9253_csr_write32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t val)
{
    mcu_hal_status_t st;
    uint32_t cmd;
    if (!esc || (size != 1u && size != 2u && size != 4u)) return MCU_HAL_EINVAL;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_CSR_DATA, val);
    if (st != MCU_HAL_OK) return st;
    cmd = LAN9253_CSR_BUSY_BIT | ((uint32_t)size << 16) | (uint32_t)csr_addr;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_CSR_CMD, cmd);
    if (st != MCU_HAL_OK) return st;
    return wait_csr_idle(esc);
}

static mcu_hal_status_t pram_read_16(const mcu_hal_lan9253_t *esc, uint16_t pram_addr, uint8_t out[16])
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    unsigned i;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_PRAM_RD_ADDR,
                                     ((uint32_t)16u << 16) | (uint32_t)pram_addr);
    if (st != MCU_HAL_OK) return st;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_PRAM_RD_CMD, LAN9253_PRAM_BUSY_BIT);
    if (st != MCU_HAL_OK) return st;
    st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    if (st != MCU_HAL_OK) return st;
    for (;;) {
        uint32_t st_reg = 0u;
        bool expired = false;
        st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_ECAT_PRAM_RD_CMD, &st_reg);
        if (st != MCU_HAL_OK) return st;
        if ((st_reg & LAN9253_PRAM_BUSY_BIT) == 0u) break;
        st = mcu_hal_deadline_expired(&dl, &expired);
        if (st != MCU_HAL_OK) return st;
        if (expired) return MCU_HAL_ETIMEOUT;
    }
    for (i = 0u; i < 4u; ++i) {
        uint32_t word = 0u;
        st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_PRAM_RD_FIFO, &word);
        if (st != MCU_HAL_OK) return st;
        store_le32(&out[i * 4u], word);
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t pram_write_16(const mcu_hal_lan9253_t *esc, uint16_t pram_addr, const uint8_t in[16])
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    unsigned i;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_PRAM_WR_ADDR,
                                     ((uint32_t)16u << 16) | (uint32_t)pram_addr);
    if (st != MCU_HAL_OK) return st;
    st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_ECAT_PRAM_WR_CMD, LAN9253_PRAM_BUSY_BIT);
    if (st != MCU_HAL_OK) return st;
    for (i = 0u; i < 4u; ++i) {
        st = mcu_hal_lan9253_reg_write32(esc, LAN9253_REG_PRAM_WR_FIFO, load_le32(&in[i * 4u]));
        if (st != MCU_HAL_OK) return st;
    }
    st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    if (st != MCU_HAL_OK) return st;
    for (;;) {
        uint32_t st_reg = 0u;
        bool expired = false;
        st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_ECAT_PRAM_WR_CMD, &st_reg);
        if (st != MCU_HAL_OK) return st;
        if ((st_reg & LAN9253_PRAM_BUSY_BIT) == 0u) return MCU_HAL_OK;
        st = mcu_hal_deadline_expired(&dl, &expired);
        if (st != MCU_HAL_OK) return st;
        if (expired) return MCU_HAL_ETIMEOUT;
    }
}

uint32_t mcu_hal_ecat_esm_next_state(uint32_t cur_state, uint32_t req_state,
                                     bool wdt_ok, uint32_t fault_mask)
{
    uint32_t req = req_state & 0x0Fu;
    if (!wdt_ok || fault_mask != 0u) {
        return (cur_state == ECAT_AL_STATE_OP || cur_state == ECAT_AL_STATE_SAFEOP)
            ? ECAT_AL_STATE_SAFEOP
            : ECAT_AL_STATE_INIT;
    }
    if (req == ECAT_AL_STATE_INIT) return ECAT_AL_STATE_INIT;
    if (req == ECAT_AL_STATE_PREOP) return ECAT_AL_STATE_PREOP;
    if (req == ECAT_AL_STATE_SAFEOP) {
        if (cur_state == ECAT_AL_STATE_PREOP || cur_state == ECAT_AL_STATE_SAFEOP || cur_state == ECAT_AL_STATE_OP)
            return ECAT_AL_STATE_SAFEOP;
        return cur_state;
    }
    if (req == ECAT_AL_STATE_OP) {
        if (cur_state == ECAT_AL_STATE_SAFEOP || cur_state == ECAT_AL_STATE_OP)
            return ECAT_AL_STATE_OP;
        return cur_state;
    }
    return ECAT_AL_STATE_INIT;
}

mcu_hal_status_t mcu_hal_lan9253_init(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
                                      mcu_hal_tick_t csr_timeout_ticks)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    uint32_t magic = 0u, hw_cfg = 0u;
    if (!esc || !mcu_hal_timeout_is_valid(csr_timeout_ticks)) return MCU_HAL_EINVAL;
    memset(esc, 0, sizeof(*esc));
    esc->spi_bus = spi_bus;
    esc->csr_timeout_ticks = csr_timeout_ticks;
    esc->al_state = ECAT_AL_STATE_INIT;

    st = mcu_hal_deadline_start(&dl, csr_timeout_ticks);
    if (st != MCU_HAL_OK) return st;
    for (;;) {
        bool expired = false;
        st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_BYTE_TEST, &magic);
        if (st != MCU_HAL_OK) return st;
        if (magic == LAN9253_BYTE_TEST_MAGIC) break;
        st = mcu_hal_deadline_expired(&dl, &expired);
        if (st != MCU_HAL_OK) return st;
        if (expired) return MCU_HAL_ETIMEOUT;
    }

    st = mcu_hal_lan9253_reg_read32(esc, LAN9253_REG_HW_CFG, &hw_cfg);
    if (st != MCU_HAL_OK) return st;
    if ((hw_cfg & LAN9253_HW_CFG_READY_BIT) == 0u) return MCU_HAL_ESTATE;

    st = mcu_hal_lan9253_csr_write32(esc, ECAT_CSR_AL_STATUS, 2u, ECAT_AL_STATE_INIT);
    if (st != MCU_HAL_OK) return st;
    esc->initialized = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_lan9253_cycle(mcu_hal_lan9253_t *esc, uint32_t fault_mask)
{
    mcu_hal_status_t st;
    uint32_t al_ctrl = 0u, wdt = 0u, next_state;
    uint8_t buf[16];
    if (!esc || !esc->initialized) return MCU_HAL_ESTATE;

    st = mcu_hal_lan9253_csr_read32(esc, ECAT_CSR_AL_CONTROL, 2u, &al_ctrl);
    if (st != MCU_HAL_OK) return st;
    st = mcu_hal_lan9253_csr_read32(esc, ECAT_CSR_WDT_STATUS, 2u, &wdt);
    if (st != MCU_HAL_OK) return st;

    esc->wdt_ok = (wdt & 0x01u) != 0u;
    next_state = mcu_hal_ecat_esm_next_state(esc->al_state, al_ctrl, esc->wdt_ok, fault_mask);
    if (next_state != esc->al_state) {
        uint32_t al_status_word = next_state | ((!esc->wdt_ok || fault_mask != 0u) ? ECAT_AL_STATE_ERR_IND : 0u);
        st = mcu_hal_lan9253_csr_write32(esc, ECAT_CSR_AL_STATUS, 2u, al_status_word);
        if (st != MCU_HAL_OK) return st;
        esc->al_state = next_state;
    }

    if (esc->al_state == ECAT_AL_STATE_SAFEOP || esc->al_state == ECAT_AL_STATE_OP) {
        st = pram_read_16(esc, ECAT_PRAM_RXPDO_ADDR, buf);
        if (st != MCU_HAL_OK) return st;
        esc->rxpdo.controlword    = load_le16(&buf[0]);
        esc->rxpdo.target_id_q15  = (int16_t)load_le16(&buf[2]);
        esc->rxpdo.target_iq_q15  = (int16_t)load_le16(&buf[4]);
        esc->rxpdo.angle_step_u16 = load_le16(&buf[6]);
        esc->rxpdo.seq            = load_le32(&buf[8]);
        esc->rxpdo.reserved       = load_le32(&buf[12]);

        store_le16(&buf[0], esc->txpdo.statusword);
        store_le16(&buf[2], (uint16_t)esc->txpdo.actual_id_q15);
        store_le16(&buf[4], (uint16_t)esc->txpdo.actual_iq_q15);
        store_le16(&buf[6], esc->txpdo.duty_u);
        store_le16(&buf[8], esc->txpdo.duty_v);
        store_le16(&buf[10], esc->txpdo.duty_w);
        store_le32(&buf[12], esc->txpdo.fault_mask);
        st = pram_write_16(esc, ECAT_PRAM_TXPDO_ADDR, buf);
        if (st != MCU_HAL_OK) return st;
    }
    return MCU_HAL_OK;
}

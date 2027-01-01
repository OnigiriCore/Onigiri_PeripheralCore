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

static int16_t load_i16(const uint8_t *p)
{
    const uint16_t bits = load_le16(p);
    /* Bias the unsigned wire code first. The subtraction then fits int16_t. */
    const uint16_t biased = bits ^ 0x8000u;
    const int32_t value = (int32_t)biased - INT32_C(32768);
    return (int16_t)value;
}

static void store_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

mcu_hal_status_t mcu_hal_lan9253_reg_read32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t *val)
{
    uint8_t tx[7] = { LAN9253_SPI_CMD_READ, (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFu), 0, 0, 0, 0xffu };
    uint8_t rx[7] = { 0 };
    mcu_hal_spi_transfer_t xfer = { tx, rx, sizeof(tx), 0u };
    mcu_hal_status_t st;
    if ((esc == NULL) || (val == NULL)) {
        return MCU_HAL_EINVAL;
    }
    st = mcu_hal_spi_transfer(esc->spi_bus, &xfer);
    if (st != MCU_HAL_OK) {
        return st;
    }
    *val = load_le32(&rx[3]);
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_lan9253_reg_write32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t val)
{
    uint8_t tx[7] = { LAN9253_SPI_CMD_WRITE, (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFu), 0, 0, 0, 0 };
    mcu_hal_spi_transfer_t xfer = { tx, NULL, sizeof(tx), 0u };
    if (esc == NULL) {
        return MCU_HAL_EINVAL;
    }
    store_le32(&tx[3], val);
    return mcu_hal_spi_transfer(esc->spi_bus, &xfer);
}

/* DS00003421B: sections 9.2.5.1, 11.13.1 and 11.15.
 * SPI is configured externally for ordinary READ, <=30 MHz, zero dummy bytes.
 * No stack-specific AL state, mailbox, or PDO assumptions in this layer. */
#define PDI_CSR_LIMIT UINT32_C(0x1000)
#define PDI_LIMIT UINT32_C(0x2000)
#define PDI_CONTROL 0x0140u
#define PDI_INDIRECT_SPI UINT32_C(0x80)
#define PRAM_AVAILABLE UINT32_C(1)

static mcu_hal_status_t check_deadline(const mcu_hal_deadline_t *dl)
{
    bool expired = false;
    mcu_hal_status_t st = mcu_hal_deadline_expired(dl, &expired);
    return st != MCU_HAL_OK ? st : (expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK);
}

static mcu_hal_status_t rd(const mcu_hal_lan9253_t *esc,
    const mcu_hal_deadline_t *dl, uint16_t reg, uint32_t *value)
{
    mcu_hal_status_t st = check_deadline(dl);
    if (st == MCU_HAL_OK) {
        st = mcu_hal_lan9253_reg_read32(esc, reg, value);
    }
    return st == MCU_HAL_OK ? check_deadline(dl) : st;
}

static mcu_hal_status_t wr(const mcu_hal_lan9253_t *esc,
    const mcu_hal_deadline_t *dl, uint16_t reg, uint32_t value)
{
    mcu_hal_status_t st = check_deadline(dl);
    if (st == MCU_HAL_OK) {
        st = mcu_hal_lan9253_reg_write32(esc, reg, value);
    }
    return st == MCU_HAL_OK ? check_deadline(dl) : st;
}

static mcu_hal_status_t wait_idle(const mcu_hal_lan9253_t *esc,
    const mcu_hal_deadline_t *dl, uint16_t reg)
{
    for (;;) {
        uint32_t cmd;
        mcu_hal_status_t st = rd(esc, dl, reg, &cmd);
        if (st != MCU_HAL_OK) {
            return st;
        }
        if ((cmd & LAN9253_CSR_BUSY_BIT) == 0u) {
            return MCU_HAL_OK;
        }
    }
}

static bool csr_valid(uint16_t addr, uint8_t size)
{
    return (size == 1u || size == 2u || size == 4u) &&
           (addr & (uint16_t)(size - 1u)) == 0u &&
           (uint32_t)addr + size <= PDI_CSR_LIMIT;
}

/* Caller supplies one deadline for all chunks; no new command while busy. */
static mcu_hal_status_t csr_transfer(const mcu_hal_lan9253_t *esc,
    const mcu_hal_deadline_t *dl, uint16_t addr, uint8_t size,
    bool read, uint32_t *value)
{
    mcu_hal_status_t st = wait_idle(esc, dl, LAN9253_REG_ECAT_CSR_CMD);
    uint32_t cmd = LAN9253_CSR_BUSY_BIT | ((uint32_t)size << 16) | addr;
    if (st != MCU_HAL_OK) {
        return st;
    }
    if (!read) {
        st = wr(esc, dl, LAN9253_REG_ECAT_CSR_DATA, *value);
        if (st != MCU_HAL_OK) {
            return st;
        }
    } else {
        cmd |= LAN9253_CSR_READ_BIT;
    }
    st = wr(esc, dl, LAN9253_REG_ECAT_CSR_CMD, cmd);
    if (st != MCU_HAL_OK) {
        return st;
    }
    st = wait_idle(esc, dl, LAN9253_REG_ECAT_CSR_CMD);
    if (st == MCU_HAL_OK && read) {
        st = rd(esc, dl, LAN9253_REG_ECAT_CSR_DATA, value);
        if (st == MCU_HAL_OK && size < 4u) {
            *value &= (UINT32_C(1) << (8u * size)) - 1u;
        }
    }
    return st;
}

mcu_hal_status_t mcu_hal_lan9253_csr_read32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t *val)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    if ((esc == NULL) || (val == NULL) || !csr_valid(csr_addr, size)) {
        return MCU_HAL_EINVAL;
    }
    st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    return st == MCU_HAL_OK ? csr_transfer(esc, &dl, csr_addr, size, true, val) : st;
}

mcu_hal_status_t mcu_hal_lan9253_csr_write32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t val)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    if ((esc == NULL) || !csr_valid(csr_addr, size)) {
        return MCU_HAL_EINVAL;
    }
    st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    return st == MCU_HAL_OK ? csr_transfer(esc, &dl, csr_addr, size, false, &val) : st;
}

static mcu_hal_status_t pram_transfer(const mcu_hal_lan9253_t *esc,
    const mcu_hal_deadline_t *dl, uint16_t addr,
    uint8_t *out, const uint8_t *in, size_t length)
{
    const bool read = out != NULL;
    const uint16_t cmd = read ? LAN9253_REG_ECAT_PRAM_RD_CMD : LAN9253_REG_ECAT_PRAM_WR_CMD;
    const uint16_t addr_reg = read ? LAN9253_REG_ECAT_PRAM_RD_ADDR : LAN9253_REG_ECAT_PRAM_WR_ADDR;
    const uint16_t fifo = read ? LAN9253_REG_PRAM_RD_FIFO : LAN9253_REG_PRAM_WR_FIFO;
    size_t pos = 0u;
    uint8_t offset = addr & 3u;
    mcu_hal_status_t st = wait_idle(esc, dl, cmd);
    if (st != MCU_HAL_OK) {
        return st;
    }
    st = wr(esc, dl, addr_reg, ((uint32_t)length << 16) | addr);
    if (st != MCU_HAL_OK) {
        return st;
    }
    st = wr(esc, dl, cmd, LAN9253_PRAM_BUSY_BIT);
    if (st != MCU_HAL_OK) {
        return st;
    }
    while (pos < length) {
        uint32_t status, count;
        st = rd(esc, dl, cmd, &status);
        if (st != MCU_HAL_OK) {
            return st;
        }
        count = (status >> 8u) & UINT32_C(0x1f);
        if ((status & LAN9253_PRAM_BUSY_BIT) == 0u || count > 16u) {
            return MCU_HAL_EIO;
        }
        if ((status & PRAM_AVAILABLE) == 0u || count == 0u) {
            continue;
        }
#if defined(MCU_HAL_LAN9253_BURST)
        /* DS00003421B 9.2.5/6: fixed DWORD address, CS held across
         * the advertised FIFO words. The final read byte ends prefetch.
         * Bound a single SPI transfer even if the full FIFO is available. */
        size_t words = (offset + length - pos + 3u) / 4u;
        if (words > count) {
            words = count;
        }
        if (words > 8u) {
            words = 8u;
        }
        size_t n = 4u * words - offset;
        if (n > length - pos) {
            n = length - pos;
        }
        uint8_t tx[35] = {0};
        tx[0] = read ? LAN9253_SPI_CMD_READ : LAN9253_SPI_CMD_WRITE;
        tx[1] = (uint8_t)(fifo >> 8u);
        tx[2] = (uint8_t)fifo;
        uint8_t rx[35];
        mcu_hal_spi_transfer_t xfer = {tx, read ? rx : NULL, 3u + 4u * words, 0u};
        if (read) {
            tx[xfer.length - 1u] = 0xffu;
        } else {
            (void)memcpy(&tx[3u + offset], &in[pos], n);
        }
        st = check_deadline(dl);
        if (st == MCU_HAL_OK) {
            st = mcu_hal_spi_transfer(esc->spi_bus, &xfer);
        }
        if (st == MCU_HAL_OK) {
            st = check_deadline(dl);
        }
        if (st != MCU_HAL_OK) {
            return st;
        }
        if (read) {
            (void)memcpy(&out[pos], &rx[3u + offset], n);
        }
        pos += n;
        offset = 0u;
#else
        while ((count > 0u) && (pos < length)) {
            --count;
            uint32_t word = 0u;
            size_t n = 4u - offset;
            size_t i;
            if (n > length - pos) {
                n = length - pos;
            }
            if (read) {
                st = rd(esc, dl, fifo, &word);
                if (st != MCU_HAL_OK) {
                    return st;
                }
                for (i = 0u; i < n; ++i) {
                    out[pos + i] = (uint8_t)(word >> (8u * (offset + i)));
                }
            } else {
                for (i = 0u; i < n; ++i) {
                    word |= (uint32_t)in[pos + i] << (8u * (offset + i));
                }
                st = wr(esc, dl, fifo, word);
                if (st != MCU_HAL_OK) {
                    return st;
                }
            }
            pos += n;
            offset = 0u;
        }
#endif
    }
    /* READ BUSY clears only after draining the FIFO; WRITE after transfer. */
    return wait_idle(esc, dl, cmd);
}

static void invalidate(mcu_hal_lan9253_t *esc)
{
    esc->initialized = false;
    esc->legacy_esm_owner = false;
    esc->wdt_ok = false;
    esc->al_state = ECAT_AL_STATE_INIT; /* local view only; no AL write */
    (void)memset(&esc->rxpdo, 0, sizeof(esc->rxpdo));
}

static mcu_hal_status_t pdi_transfer(mcu_hal_lan9253_t *esc,
    uint16_t addr, uint8_t *out, const uint8_t *in, size_t length)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    size_t pos = 0u;
    if ((esc == NULL) || !esc->initialized) {
        return MCU_HAL_ESTATE;
    }
    if (((out == NULL) && (in == NULL)) || length == 0u) {
        return MCU_HAL_EINVAL;
    }
    if ((uint32_t)addr >= PDI_LIMIT || length > PDI_LIMIT - (uint32_t)addr) {
        return MCU_HAL_ERANGE;
    }
    if ((uint32_t)addr < PDI_CSR_LIMIT && length > PDI_CSR_LIMIT - (uint32_t)addr) {
        return MCU_HAL_ERANGE;
    }
    st = mcu_hal_deadline_start(&dl, esc->csr_timeout_ticks);
    if (st == MCU_HAL_OK && (uint32_t)addr >= PDI_CSR_LIMIT) {
        st = pram_transfer(esc, &dl, addr, out, in, length);
    } else {
        while (st == MCU_HAL_OK && pos < length) {
            uint32_t word = 0u;
            uint16_t a = (uint16_t)(addr + pos);
            uint8_t n = ((a & 3u) == 0u && length - pos >= 4u) ? 4u :
                        ((a & 1u) == 0u && length - pos >= 2u) ? 2u : 1u;
            uint8_t i;
            if (in != NULL) {
                for (i = 0u; i < n; ++i) {
                    word |= (uint32_t)in[pos + i] << (8u * i);
                }
            }
            st = csr_transfer(esc, &dl, a, n, out != NULL, &word);
            if (st == MCU_HAL_OK && (out != NULL)) {
                for (i = 0u; i < n; ++i) {
                    out[pos + i] = (uint8_t)(word >> (8u * i));
                }
            }
            pos += n;
        }
    }
    if (st != MCU_HAL_OK) {
        invalidate(esc);
    }
    return st;
}

mcu_hal_status_t mcu_hal_lan9253_pdi_read(mcu_hal_lan9253_t *esc,
    uint16_t address, uint8_t *data, size_t length)
{
    return pdi_transfer(esc, address, data, NULL, length);
}

mcu_hal_status_t mcu_hal_lan9253_pdi_write(mcu_hal_lan9253_t *esc,
    uint16_t address, const uint8_t *data, size_t length)
{
    return pdi_transfer(esc, address, NULL, data, length);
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
    if (req == ECAT_AL_STATE_INIT) {
        return ECAT_AL_STATE_INIT;
    }
    if (req == ECAT_AL_STATE_PREOP) {
        return ECAT_AL_STATE_PREOP;
    }
    if (req == ECAT_AL_STATE_SAFEOP) {
        if (cur_state == ECAT_AL_STATE_PREOP || cur_state == ECAT_AL_STATE_SAFEOP || cur_state == ECAT_AL_STATE_OP) {
            return ECAT_AL_STATE_SAFEOP;
        }
        return cur_state;
    }
    if (req == ECAT_AL_STATE_OP) {
        if (cur_state == ECAT_AL_STATE_SAFEOP || cur_state == ECAT_AL_STATE_OP) {
            return ECAT_AL_STATE_OP;
        }
        return cur_state;
    }
    return ECAT_AL_STATE_INIT;
}

static mcu_hal_status_t open_pdi(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
    mcu_hal_tick_t timeout, bool legacy)
{
    mcu_hal_deadline_t dl;
    mcu_hal_status_t st;
    uint32_t value;
    if (esc == NULL) {
        return MCU_HAL_EINVAL;
    }
    (void)memset(esc, 0, sizeof(*esc));
    if (!mcu_hal_timeout_is_valid(timeout)) {
        return MCU_HAL_EINVAL;
    }
    esc->spi_bus = spi_bus;
    esc->csr_timeout_ticks = timeout;
    esc->al_state = ECAT_AL_STATE_INIT;
    st = mcu_hal_deadline_start(&dl, timeout);
    if (st != MCU_HAL_OK) {
        return st;
    }
    do {
        st = rd(esc, &dl, LAN9253_REG_BYTE_TEST, &value);
        if (st != MCU_HAL_OK) {
            return st;
        }
    } while (value != LAN9253_BYTE_TEST_MAGIC);
    do {
        st = rd(esc, &dl, LAN9253_REG_HW_CFG, &value);
        if (st != MCU_HAL_OK) {
            return st;
        }
    } while ((value & LAN9253_HW_CFG_READY_BIT) == 0u);
    st = csr_transfer(esc, &dl, PDI_CONTROL, 1u, true, &value);
    if (st != MCU_HAL_OK) {
        return st;
    }
    if (value != PDI_INDIRECT_SPI) {
        return MCU_HAL_ENOTSUP;
    }
    if (legacy) {
        value = ECAT_AL_STATE_INIT;
        st = csr_transfer(esc, &dl, ECAT_CSR_AL_STATUS, 2u, false, &value);
        if (st != MCU_HAL_OK) {
            return st;
        }
    }
    esc->legacy_esm_owner = legacy;
    esc->initialized = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_lan9253_pdi_open(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
    mcu_hal_tick_t timeout_ticks)
{
    return open_pdi(esc, spi_bus, timeout_ticks, false);
}

mcu_hal_status_t mcu_hal_lan9253_init(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
    mcu_hal_tick_t csr_timeout_ticks)
{
    return open_pdi(esc, spi_bus, csr_timeout_ticks, true);
}

mcu_hal_status_t mcu_hal_lan9253_cycle(mcu_hal_lan9253_t *esc, uint32_t fault_mask)
{
    mcu_hal_status_t st;
    uint32_t al_ctrl = 0u, wdt = 0u, next_state;
    uint8_t buf[16];
    if ((esc == NULL) || !esc->initialized || !esc->legacy_esm_owner) {
        return MCU_HAL_ESTATE;
    }

    st = mcu_hal_lan9253_pdi_read(esc, ECAT_CSR_AL_CONTROL, buf, 2u);
    if (st != MCU_HAL_OK) {
        return st;
    }
    al_ctrl = load_le16(buf);
    st = mcu_hal_lan9253_pdi_read(esc, ECAT_CSR_WDT_STATUS, buf, 2u);
    if (st != MCU_HAL_OK) {
        return st;
    }
    wdt = load_le16(buf);

    esc->wdt_ok = (wdt & 0x01u) != 0u;
    next_state = mcu_hal_ecat_esm_next_state(esc->al_state, al_ctrl, esc->wdt_ok, fault_mask);
    if (next_state != esc->al_state) {
        uint32_t al_status_word = next_state | ((!esc->wdt_ok || fault_mask != 0u) ? ECAT_AL_STATE_ERR_IND : 0u);
        store_le16(buf, (uint16_t)al_status_word);
        st = mcu_hal_lan9253_pdi_write(esc, ECAT_CSR_AL_STATUS, buf, 2u);
        if (st != MCU_HAL_OK) {
            return st;
        }
        esc->al_state = next_state;
    }

    if (esc->al_state == ECAT_AL_STATE_SAFEOP || esc->al_state == ECAT_AL_STATE_OP) {
        st = mcu_hal_lan9253_pdi_read(esc, ECAT_PRAM_RXPDO_ADDR, buf, sizeof(buf));
        if (st != MCU_HAL_OK) {
            return st;
        }
        esc->rxpdo.controlword    = load_le16(&buf[0]);
        esc->rxpdo.target_id_q15  = load_i16(&buf[2]);
        esc->rxpdo.target_iq_q15  = load_i16(&buf[4]);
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
        st = mcu_hal_lan9253_pdi_write(esc, ECAT_PRAM_TXPDO_ADDR, buf, sizeof(buf));
        if (st != MCU_HAL_OK) {
            return st;
        }
    }
    return MCU_HAL_OK;
}

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mcu_hal/time.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/foc.h"
#include "mcu_hal/ethercat.h"

static uint32_t s_tick = 100u;
static mcu_hal_tick_t mock_now(void) { return ++s_tick; }

/* Register/FIFO behavioral mock, independent of the driver's polling order.
 * BUSY remains asserted until the requested DWORDs have actually moved.
 * FIFO capacity varies from one to sixteen DWORDs. Availability is delayed
 * between batches, and write completion can lag the final FIFO submission.
 * These are host tests, not an ESC timing/electrical model. */
static uint32_t s_lan_csr_data = 0u;
static uint32_t s_lan_al_ctrl = ECAT_AL_STATE_INIT;
static uint32_t s_lan_al_status = ECAT_AL_STATE_INIT;
static uint32_t s_lan_wdt_status = 1u;
static uint8_t s_mem[0x2000];
static uint8_t s_pdi_mode = 0x80u;
static unsigned s_transfers, s_al_writes, s_csr_count;
static bool s_stall_csr, s_stall_read, s_stall_write, s_early_complete;
static bool s_fail_next, s_delay_ready;
static unsigned s_ready_polls;
static unsigned s_fifo_capacity = 1u, s_write_drain_polls;
static unsigned s_invalid_fifo_count;
static size_t s_fail_fifo_after;

typedef struct {
    uint32_t address_length;
    size_t pos, length;
    uint16_t address;
    unsigned available, drain_polls;
    bool busy, wait_poll;
} pram_model_t;
static pram_model_t s_read, s_write;

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void start_fifo(pram_model_t *p)
{
    assert(!p->busy);
    p->address = (uint16_t)p->address_length;
    p->length = p->address_length >> 16;
    p->pos = 0u;
    assert(p->length && p->address >= 0x1000u &&
           p->address + p->length <= sizeof(s_mem));
    p->busy = true;
    p->available = p->drain_polls = 0u;
    p->wait_poll = true;
}
static uint32_t fifo_status(pram_model_t *p, bool stall)
{
    if (!p->busy || s_early_complete) return 0u;
    if (stall) return UINT32_C(0x80000000);
    if (p->pos == p->length) {
        if (p->drain_polls > 0u) {
            --p->drain_polls;
            return UINT32_C(0x80000000);
        }
        p->busy = false;
        return 0u;
    }
    if (s_invalid_fifo_count != 0u)
        return UINT32_C(0x80000001) | ((uint32_t)s_invalid_fifo_count << 8);
    if (p->available == 0u) {
        const unsigned offset = p->pos == 0u ? p->address & 3u : 0u;
        const size_t words = (p->length - p->pos + offset + 3u) / 4u;
        if (p->wait_poll) {
            p->wait_poll = false;
            return UINT32_C(0x80000000);
        }
        p->available = s_fifo_capacity;
        if (p == &s_read && p->available > words)
            p->available = (unsigned)words;
        p->wait_poll = true;
    }
    return UINT32_C(0x80000001) | ((uint32_t)p->available << 8);
}
static uint32_t move_fifo(pram_model_t *p, bool read, uint32_t word)
{
    unsigned offset = p->pos == 0u ? p->address & 3u : 0u;
    size_t n = 4u - offset;
    size_t i;
    assert(p->busy && p->available > 0u);
    if (n > p->length - p->pos) n = p->length - p->pos;
    for (i = 0u; i < n; ++i) {
        uint8_t *b = &s_mem[p->address + p->pos + i];
        if (read) word |= (uint32_t)*b << (8u * (offset + i));
        else *b = (uint8_t)(word >> (8u * (offset + i)));
    }
    p->pos += n;
    --p->available;
    if (p->pos == p->length) {
        p->drain_polls = read ? 0u : s_write_drain_polls;
        if (p->drain_polls == 0u) p->busy = false;
    }
    return word;
}
static void reset_fixture(void)
{
    memset(&s_read, 0, sizeof(s_read));
    memset(&s_write, 0, sizeof(s_write));
    s_stall_csr = s_stall_read = s_stall_write = s_early_complete = false;
    s_fail_next = s_delay_ready = false;
    s_ready_polls = 0u;
    s_fifo_capacity = 1u;
    s_write_drain_polls = s_invalid_fifo_count = 0u;
    s_fail_fifo_after = 0u;
}

mcu_hal_status_t mcu_hal_spi_open(uint8_t bus, const mcu_hal_spi_config_t *cfg)
{ (void)bus; (void)cfg; return MCU_HAL_OK; }
void mcu_hal_spi_close(uint8_t bus) { (void)bus; }

mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus, const mcu_hal_spi_transfer_t *xfer)
{
    uint8_t cmd;
    uint16_t addr;
    (void)bus;
    assert(xfer && xfer->tx);
#ifdef MCU_HAL_LAN9253_BURST
    assert(xfer->length >= 7u && xfer->length <= 35u && (xfer->length - 3u) % 4u == 0u);
#else
    assert(xfer->length == 7u);
#endif
    ++s_transfers;
    if (s_fail_next) { s_fail_next = false; return MCU_HAL_EIO; }
    cmd = xfer->tx[0];
    addr = (uint16_t)(((uint16_t)xfer->tx[1] << 8) | xfer->tx[2]);
    if (s_fail_fifo_after != 0u &&
        ((cmd == LAN9253_SPI_CMD_READ && addr == LAN9253_REG_PRAM_RD_FIFO &&
          s_read.pos >= s_fail_fifo_after) ||
         (cmd == LAN9253_SPI_CMD_WRITE && addr == LAN9253_REG_PRAM_WR_FIFO &&
          s_write.pos >= s_fail_fifo_after)))
        return MCU_HAL_EIO;
#ifdef MCU_HAL_LAN9253_BURST
    if (xfer->length > 7u) {
        if (cmd == LAN9253_SPI_CMD_READ) {
            assert(addr == LAN9253_REG_PRAM_RD_FIFO && xfer->rx);
            for (size_t i = 3u; i < xfer->length; ++i) {
                assert(xfer->tx[i] == ((i + 1u == xfer->length) ? 0xffu : 0u));
            }
            for (size_t i = 3u; i < xfer->length; i += 4u) {
                put_le32(&xfer->rx[i], move_fifo(&s_read, true, 0u));
            }
        } else {
            assert(cmd == LAN9253_SPI_CMD_WRITE && addr == LAN9253_REG_PRAM_WR_FIFO);
            for (size_t i = 3u; i < xfer->length; i += 4u) {
                (void)move_fifo(&s_write, false, le32(&xfer->tx[i]));
            }
        }
        return MCU_HAL_OK;
    }
#endif
    if (cmd == LAN9253_SPI_CMD_READ) {
        uint32_t v = 0u;
        /* DS00003421B section 9.2.5.1; detect premature or missing termination. */
        assert(xfer->tx[3] == 0u && xfer->tx[4] == 0u &&
               xfer->tx[5] == 0u && xfer->tx[6] == 0xffu);
        if (addr == LAN9253_REG_BYTE_TEST) v = LAN9253_BYTE_TEST_MAGIC;
        else if (addr == LAN9253_REG_HW_CFG) {
            if (!s_delay_ready || ++s_ready_polls >= 3u) v = LAN9253_HW_CFG_READY_BIT;
        }
        else if (addr == LAN9253_REG_ECAT_CSR_CMD) v = s_stall_csr ? UINT32_C(0x80000000) : 0u;
        else if (addr == LAN9253_REG_ECAT_CSR_DATA) v = s_lan_csr_data;
        else if (addr == LAN9253_REG_ECAT_PRAM_RD_CMD) v = fifo_status(&s_read, s_stall_read);
        else if (addr == LAN9253_REG_ECAT_PRAM_WR_CMD) v = fifo_status(&s_write, s_stall_write);
        else if (addr == LAN9253_REG_PRAM_RD_FIFO) v = move_fifo(&s_read, true, 0u);
        else assert(0 && "unexpected raw read");
        if (xfer->rx) put_le32(&xfer->rx[3], v);
    } else if (cmd == LAN9253_SPI_CMD_WRITE) {
        uint32_t v = le32(&xfer->tx[3]);
        if (addr == LAN9253_REG_ECAT_CSR_DATA) s_lan_csr_data = v;
        else if (addr == LAN9253_REG_ECAT_CSR_CMD) {
            uint16_t csr = (uint16_t)v;
            unsigned n = (unsigned)((v >> 16) & 7u);
            bool is_rd = (v & LAN9253_CSR_READ_BIT) != 0u;
            unsigned i;
            assert(!s_stall_csr && (n == 1u || n == 2u || n == 4u));
            assert((csr & (n - 1u)) == 0u && csr + n <= 0x1000u);
            ++s_csr_count;
            if (is_rd) {
                if (csr == 0x0140u) s_lan_csr_data = s_pdi_mode;
                else if (csr == ECAT_CSR_AL_CONTROL) s_lan_csr_data = s_lan_al_ctrl;
                else if (csr == ECAT_CSR_AL_STATUS) s_lan_csr_data = s_lan_al_status;
                else if (csr == ECAT_CSR_WDT_STATUS) s_lan_csr_data = s_lan_wdt_status;
                else {
                    s_lan_csr_data = 0u;
                    for (i = 0u; i < n; ++i)
                        s_lan_csr_data |= (uint32_t)s_mem[csr + i] << (8u * i);
                }
            } else {
                if (csr == ECAT_CSR_AL_STATUS) {
                    s_lan_al_status = s_lan_csr_data;
                    ++s_al_writes;
                } else for (i = 0u; i < n; ++i)
                    s_mem[csr + i] = (uint8_t)(s_lan_csr_data >> (8u * i));
            }
        } else if (addr == LAN9253_REG_ECAT_PRAM_RD_ADDR) {
            assert(!s_read.busy); s_read.address_length = v;
        } else if (addr == LAN9253_REG_ECAT_PRAM_WR_ADDR) {
            assert(!s_write.busy); s_write.address_length = v;
        } else if (addr == LAN9253_REG_ECAT_PRAM_RD_CMD) {
            assert(v == LAN9253_PRAM_BUSY_BIT); start_fifo(&s_read);
        } else if (addr == LAN9253_REG_ECAT_PRAM_WR_CMD) {
            assert(v == LAN9253_PRAM_BUSY_BIT); start_fifo(&s_write);
        } else if (addr == LAN9253_REG_PRAM_WR_FIFO) {
            (void)move_fifo(&s_write, false, v);
        } else assert(0 && "unexpected raw write");
    } else assert(0 && "unexpected SPI opcode");
    return MCU_HAL_OK;
}

static void test_stack_pdi(void)
{
    mcu_hal_lan9253_t e;
    uint8_t data[129], out[131];
    size_t i;
    unsigned before;
    uint32_t val;
    reset_fixture();
    s_delay_ready = true;
    before = s_al_writes;
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 4000u) == MCU_HAL_OK);
    assert(s_ready_polls == 3u && s_al_writes == before && !e.legacy_esm_owner);
    assert(mcu_hal_lan9253_cycle(&e, 0u) == MCU_HAL_ESTATE);
    for (i = 0u; i < sizeof(data); ++i) data[i] = (uint8_t)(i * 17u + 3u);
    memset(s_mem, 0xa5, sizeof(s_mem));
    before = s_csr_count;
    assert(mcu_hal_lan9253_pdi_write(&e, 0x0911u, data, 7u) == MCU_HAL_OK);
    assert(s_csr_count - before == 3u); /* 1, 2, 4 */
    assert(s_mem[0x0910] == 0xa5u && s_mem[0x0918] == 0xa5u);
    assert(mcu_hal_lan9253_pdi_read(&e, 0x0911u, out, 7u) == MCU_HAL_OK);
    assert(!memcmp(data, out, 7u));
    for (i = 0u; i < 4u; ++i) {
        uint16_t a = (uint16_t)(0x1100u + i);
        memset(s_mem + 0x10ff, 0xa5, 140u);
        memset(out, 0x5a, sizeof(out));
        assert(mcu_hal_lan9253_pdi_write(&e, a, data, sizeof(data)) == MCU_HAL_OK);
        assert(s_mem[a - 1u] == 0xa5u && s_mem[a + sizeof(data)] == 0xa5u);
        assert(mcu_hal_lan9253_pdi_read(&e, a, out + 1u, sizeof(data)) == MCU_HAL_OK);
        assert(out[0] == 0x5au && out[130] == 0x5au && !memcmp(data, out + 1u, sizeof(data)));
    }
    assert(mcu_hal_lan9253_pdi_write(&e, 0x1fffu, data, 1u) == MCU_HAL_OK);
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1fffu, out, 1u) == MCU_HAL_OK && out[0] == data[0]);
    before = s_transfers;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x0fffu, out, 2u) == MCU_HAL_ERANGE);
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1fffu, out, 2u) == MCU_HAL_ERANGE);
    assert(mcu_hal_lan9253_pdi_read(&e, 0x2000u, out, 1u) == MCU_HAL_ERANGE);
    assert(mcu_hal_lan9253_pdi_read(&e, 0u, out, 0u) == MCU_HAL_EINVAL);
    assert(mcu_hal_lan9253_csr_read32(&e, 0x0111u, 2u, &val) == MCU_HAL_EINVAL);
    assert(s_transfers == before);
    e.csr_timeout_ticks = 40u;
    s_tick = UINT32_MAX - 15u;
    s_stall_read = true;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1101u, out, 9u) == MCU_HAL_ETIMEOUT);
    assert(!e.initialized && !e.wdt_ok && s_read.pos == 0u);
    before = s_transfers;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1101u, out, 9u) == MCU_HAL_ESTATE);
    assert(before == s_transfers);
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 100u) == MCU_HAL_OK);
    e.csr_timeout_ticks = 40u;
    s_stall_write = true;
    assert(mcu_hal_lan9253_pdi_write(&e, 0x1101u, data, 9u) == MCU_HAL_ETIMEOUT);
    assert(!e.initialized && s_write.pos == 0u);
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 100u) == MCU_HAL_OK);
    s_early_complete = true;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1101u, out, 9u) == MCU_HAL_EIO);
    assert(!e.initialized);
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 100u) == MCU_HAL_OK);
    s_stall_csr = true;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x0911u, out, 7u) == MCU_HAL_ETIMEOUT);
    assert(!e.initialized);
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 100u) == MCU_HAL_OK);
    s_fail_next = true;
    assert(mcu_hal_lan9253_pdi_read(&e, 0x1100u, out, 4u) == MCU_HAL_EIO);
    assert(!e.initialized);
    reset_fixture();
    s_pdi_mode = 0x82u;
    before = s_al_writes;
    assert(mcu_hal_lan9253_pdi_open(&e, 0u, 100u) == MCU_HAL_ENOTSUP);
    assert(!e.initialized && before == s_al_writes);
    s_pdi_mode = 0x80u;
    reset_fixture();
    s_lan_al_ctrl = ECAT_AL_STATE_INIT;
    s_lan_al_status = ECAT_AL_STATE_INIT;
    s_lan_wdt_status = 1u;
    puts("LAN9253 stack-neutral indirect SPI/CSR/PRAM host tests: PASS");
}

static void test_fifo_boundaries_and_failures(void)
{
    static const size_t lengths[] = {
        1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u,
        63u, 64u, 65u, 127u, 128u, 129u, 255u, 256u, 257u
    };
    static const unsigned capacities[] = { 1u, 4u, 16u };
    mcu_hal_lan9253_t esc;
    uint8_t data[257], out[259];
    size_t c, n, i;
    unsigned offset, before, round_trips = 0u;
    for (i = 0u; i < sizeof(data); ++i) data[i] = (uint8_t)(i ^ 0x39u);
    for (c = 0u; c < sizeof(capacities) / sizeof(capacities[0]); ++c) {
        reset_fixture();
        s_fifo_capacity = capacities[c];
        s_write_drain_polls = 3u;
        assert(mcu_hal_lan9253_pdi_open(&esc, 0u, 4000u) == MCU_HAL_OK);
        for (offset = 0u; offset < 4u; ++offset) {
            const uint16_t address = (uint16_t)(0x1800u + offset);
            for (n = 0u; n < sizeof(lengths) / sizeof(lengths[0]); ++n) {
                memset(s_mem + 0x17ff, 0xa5, sizeof(out) + 4u);
                memset(out, 0x5a, sizeof(out));
                assert(mcu_hal_lan9253_pdi_write(&esc, address, data, lengths[n]) == MCU_HAL_OK);
                assert(!s_write.busy && s_write.drain_polls == 0u);
                assert(s_mem[address - 1u] == 0xa5u && s_mem[address + lengths[n]] == 0xa5u);
                assert(mcu_hal_lan9253_pdi_read(&esc, address, out + 1u, lengths[n]) == MCU_HAL_OK);
                assert(!s_read.busy && s_read.pos == lengths[n]);
                assert(!memcmp(data, out + 1u, lengths[n]));
                assert(out[0] == 0x5au && out[lengths[n] + 1u] == 0x5au);
                ++round_trips;
            }
        }
    }

    before = s_transfers;
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1000u, NULL, 1u) == MCU_HAL_EINVAL);
    assert(mcu_hal_lan9253_pdi_write(&esc, 0x1000u, NULL, 1u) == MCU_HAL_EINVAL);
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1000u, out, SIZE_MAX) == MCU_HAL_ERANGE);
    assert(esc.initialized && s_transfers == before);

    /* An available count outside the documented 16-DWORD FIFO is rejected. */
    s_invalid_fifo_count = 17u;
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1800u, out, 4u) == MCU_HAL_EIO);
    assert(!esc.initialized && s_read.pos == 0u);

    /* A fast, long transfer must share one deadline across all FIFO batches. */
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&esc, 0u, 100u) == MCU_HAL_OK);
    esc.csr_timeout_ticks = 40u;
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1800u, out, 33u) == MCU_HAL_ETIMEOUT);
    assert(!esc.initialized && s_read.pos > 0u && s_read.pos < 33u);

    /* Mid-transfer SPI failures must not authorize any subsequent PDI traffic.
     * Reads/writes are explicitly non-atomic: callers discard a partial read. */
    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&esc, 0u, 1000u) == MCU_HAL_OK);
    s_fail_fifo_after = 8u;
    memset(out, 0x5a, sizeof(out));
    esc.rxpdo.controlword = 0x000fu;
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1800u, out, 20u) == MCU_HAL_EIO);
    assert(!esc.initialized && esc.rxpdo.controlword == 0u && s_read.pos == 8u);
    assert(!memcmp(out, s_mem + 0x1800u, 8u) && out[8] == 0x5au);
    before = s_transfers;
    assert(mcu_hal_lan9253_pdi_write(&esc, 0x1800u, data, 4u) == MCU_HAL_ESTATE);
    assert(s_transfers == before);

    reset_fixture();
    assert(mcu_hal_lan9253_pdi_open(&esc, 0u, 1000u) == MCU_HAL_OK);
    memset(s_mem + 0x1800, 0xa5, 20u);
    s_fail_fifo_after = 8u;
    assert(mcu_hal_lan9253_pdi_write(&esc, 0x1800u, data, 20u) == MCU_HAL_EIO);
    assert(!esc.initialized && s_write.pos == 8u);
    assert(!memcmp(data, s_mem + 0x1800u, 8u) && s_mem[0x1808] == 0xa5u);
    before = s_transfers;
    assert(mcu_hal_lan9253_pdi_read(&esc, 0x1800u, out, 4u) == MCU_HAL_ESTATE);
    assert(s_transfers == before);
    reset_fixture();
    printf("LAN9253 FIFO boundary tests: PASS (%u round trips; deadline/fault cases)\n", round_trips);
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
    test_stack_pdi();
    test_fifo_boundaries_and_failures();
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

    memset(s_mem + ECAT_PRAM_RXPDO_ADDR, 0, 16u);
    s_mem[ECAT_PRAM_RXPDO_ADDR + 0u] = 0x0Fu; s_mem[ECAT_PRAM_RXPDO_ADDR + 1u] = 0x00u;
    s_mem[ECAT_PRAM_RXPDO_ADDR + 4u] = (uint8_t)(4000 & 0xFF); s_mem[ECAT_PRAM_RXPDO_ADDR + 5u] = (uint8_t)(4000 >> 8);
    s_mem[ECAT_PRAM_RXPDO_ADDR + 6u] = 0x00u; s_mem[ECAT_PRAM_RXPDO_ADDR + 7u] = 0x01u;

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

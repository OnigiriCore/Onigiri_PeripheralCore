#include <string.h>
#include "xc.h"

sercom_registers_t p32_mock_spi_regs;
sercom_registers_t p32_mock_i2c_regs;
bool p32_mock_cs_high;
bool p32_mock_hold_spi_rx;
uint8_t p32_mock_spi_reply;
bool p32_mock_i2c_nack_next;
bool p32_mock_hold_stop_sync;
bool p32_mock_i2c_collision_next;
uint8_t p32_mock_i2c_rx_data[16];
size_t p32_mock_i2c_rx_length;
size_t p32_mock_i2c_rx_index;
unsigned p32_mock_events[64];
size_t p32_mock_event_count;
bool p32_mock_adc_opened;
bool p32_mock_adc_timeout;
uint16_t p32_mock_adc_result;

static void record(unsigned event)
{
    if (p32_mock_event_count <
        sizeof(p32_mock_events) / sizeof(p32_mock_events[0])) {
        p32_mock_events[p32_mock_event_count++] = event;
    }
}

void p32_mock_hook(unsigned event)
{
    switch (event) {
        case 1u: /* SPI write */
            if (!p32_mock_hold_spi_rx) {
                p32_mock_spi_regs.SPI.SERCOM_DATA = p32_mock_spi_reply;
                p32_mock_spi_regs.SPI.SERCOM_INTFLAG |=
                    SERCOM_SPI_INTFLAG_RXC_Msk |
                    SERCOM_SPI_INTFLAG_TXC_Msk;
            }
            break;
        case 2u: /* I2C address */
            record(0x100u |
                   (unsigned)(p32_mock_i2c_regs.I2CM.SERCOM_ADDR & 0xFFu));
            if (p32_mock_i2c_collision_next) {
                p32_mock_i2c_regs.I2CM.SERCOM_STATUS |=
                    SERCOM_I2CM_STATUS_ARBLOST_Msk;
                p32_mock_i2c_collision_next = false;
            } else if (p32_mock_i2c_nack_next) {
                p32_mock_i2c_regs.I2CM.SERCOM_STATUS |=
                    SERCOM_I2CM_STATUS_RXNACK_Msk;
                p32_mock_i2c_nack_next = false;
            } else if ((p32_mock_i2c_regs.I2CM.SERCOM_ADDR & 1u) != 0u) {
                p32_mock_i2c_regs.I2CM.SERCOM_INTFLAG |=
                    SERCOM_I2CM_INTFLAG_SB_Msk;
                if (p32_mock_i2c_rx_index < p32_mock_i2c_rx_length) {
                    p32_mock_i2c_regs.I2CM.SERCOM_DATA =
                        p32_mock_i2c_rx_data[p32_mock_i2c_rx_index];
                }
            } else {
                p32_mock_i2c_regs.I2CM.SERCOM_INTFLAG |=
                    SERCOM_I2CM_INTFLAG_MB_Msk;
            }
            p32_mock_i2c_regs.I2CM.SERCOM_STATUS =
                (p32_mock_i2c_regs.I2CM.SERCOM_STATUS &
                 (uint16_t)~SERCOM_I2CM_STATUS_BUSSTATE_Msk) |
                SERCOM_I2CM_STATUS_BUSSTATE(2u);
            break;
        case 3u: /* I2C write */
            record(0x200u | p32_mock_i2c_regs.I2CM.SERCOM_DATA);
            p32_mock_i2c_regs.I2CM.SERCOM_INTFLAG |=
                SERCOM_I2CM_INTFLAG_MB_Msk;
            break;
        case 4u: /* I2C read */
            record(0x300u);
            if (p32_mock_i2c_rx_index < p32_mock_i2c_rx_length) {
                p32_mock_i2c_regs.I2CM.SERCOM_DATA =
                    p32_mock_i2c_rx_data[p32_mock_i2c_rx_index++];
            }
            if (p32_mock_i2c_rx_index < p32_mock_i2c_rx_length) {
                p32_mock_i2c_regs.I2CM.SERCOM_INTFLAG |=
                    SERCOM_I2CM_INTFLAG_SB_Msk;
            }
            break;
        case 5u: /* I2C stop */
            record(0x400u);
            if (p32_mock_hold_stop_sync) {
                p32_mock_i2c_regs.I2CM.SERCOM_SYNCBUSY = 1u;
                break;
            }
            p32_mock_i2c_regs.I2CM.SERCOM_STATUS =
                (p32_mock_i2c_regs.I2CM.SERCOM_STATUS &
                 (uint16_t)~SERCOM_I2CM_STATUS_BUSSTATE_Msk) |
                SERCOM_I2CM_STATUS_BUSSTATE(1u);
            break;
        case 6u: /* ADC trigger */
            break;
        default:
            break;
    }
}

void p32_mock_reset(void)
{
    memset(&p32_mock_spi_regs, 0, sizeof(p32_mock_spi_regs));
    memset(&p32_mock_i2c_regs, 0, sizeof(p32_mock_i2c_regs));
    p32_mock_spi_regs.SPI.SERCOM_INTFLAG =
        SERCOM_SPI_INTFLAG_DRE_Msk;
    p32_mock_i2c_regs.I2CM.SERCOM_STATUS =
        SERCOM_I2CM_STATUS_BUSSTATE(1u);
    p32_mock_cs_high = true;
    p32_mock_hold_spi_rx = false;
    p32_mock_hold_stop_sync = false;
    p32_mock_spi_reply = 0u;
    p32_mock_i2c_nack_next = false;
    p32_mock_i2c_collision_next = false;
    memset(p32_mock_i2c_rx_data, 0, sizeof(p32_mock_i2c_rx_data));
    p32_mock_i2c_rx_length = 0u;
    p32_mock_i2c_rx_index = 0u;
    memset(p32_mock_events, 0, sizeof(p32_mock_events));
    p32_mock_event_count = 0u;
    p32_mock_adc_opened = false;
    p32_mock_adc_timeout = false;
    p32_mock_adc_result = 0u;
}

#include <string.h>
#include "xc.h"

volatile uint32_t LATD, ODCD, TRISD;
volatile uint32_t ANSELB, TRISB, ODCB, CNPUB, CNPDB;
volatile uint32_t ANSELA, TRISA;
volatile ak_rpcon_bits_t RPCONbits;
volatile ak_rpinr10_bits_t RPINR10bits;
volatile ak_rpor12_bits_t RPOR12bits;
volatile uint32_t SPI1CON1, SPI1CON2, SPI1STAT, SPI1BRG, SPI1BUF;
volatile ak_spi_con1_bits_t SPI1CON1bits;
volatile ak_spi_stat_bits_t SPI1STATbits;
volatile uint32_t I2C1CON1, I2C1CON2, I2C1STAT1, I2C1STAT2;
volatile uint32_t I2C1LBRG, I2C1HBRG, I2C1TRN, I2C1RCV;
volatile ak_i2c_con1_bits_t I2C1CON1bits;
volatile ak_i2c_con2_bits_t I2C1CON2bits;
volatile ak_i2c_stat1_bits_t I2C1STAT1bits;
volatile ak_i2c_stat2_bits_t I2C1STAT2bits;
volatile uint32_t AD1CON, AD1STAT, AD1SWTRG, AD1CH0CON, AD1CH0DATA;
volatile ak_ad1con_bits_t AD1CONbits;
volatile ak_ad1stat_bits_t AD1STATbits;
volatile ak_ad1ch0con_bits_t AD1CH0CONbits;
volatile ak_ad1swtrg_bits_t AD1SWTRGbits;
volatile ak_wdt_bits_t WDTCONbits;

bool ak_mock_hold_spi_rx;
uint8_t ak_mock_spi_reply;
bool ak_mock_hold_stop;
bool ak_mock_i2c_nack_next;
bool ak_mock_i2c_collision_next;
uint8_t ak_mock_i2c_rx_data[16];
size_t ak_mock_i2c_rx_length;
size_t ak_mock_i2c_rx_index;
unsigned ak_mock_events[64];
size_t ak_mock_event_count;
bool ak_mock_hold_adc_power;
bool ak_mock_hold_adc_conversion;
uint16_t ak_mock_adc_result;
unsigned ak_mock_wdt_clear_count;

static void record(unsigned event)
{
    if (ak_mock_event_count < sizeof(ak_mock_events) / sizeof(ak_mock_events[0])) {
        ak_mock_events[ak_mock_event_count++] = event;
    }
}

void ak_mock_clrwdt(void)
{
    ++ak_mock_wdt_clear_count;
}

void ak_mock_hook(unsigned event)
{
    switch (event) {
        case 1u:
            if (!ak_mock_hold_spi_rx) {
                SPI1BUF = ak_mock_spi_reply;
                SPI1STATbits.SPIRBE = 0u;
            }
            break;
        case 2u:
            record(event);
            I2C1CON1bits.SEN = 0u;
            break;
        case 3u:
            record(event);
            I2C1CON1bits.RSEN = 0u;
            break;
        case 4u:
            record(0x100u | (unsigned)(I2C1TRN & 0xFFu));
            I2C1STAT1bits.TBF = 0u;
            I2C1STAT1bits.TRSTAT = 0u;
            if (ak_mock_i2c_collision_next) {
                I2C1STAT1bits.BCL = 1u;
                ak_mock_i2c_collision_next = false;
            }
            if (ak_mock_i2c_nack_next) {
                I2C1STAT1bits.ACKSTAT = 1u;
                ak_mock_i2c_nack_next = false;
            } else {
                I2C1STAT1bits.ACKSTAT = 0u;
            }
            break;
        case 5u:
            record(event);
            I2C1CON1bits.RCEN = 0u;
            I2C1STAT1bits.RBF = 1u;
            if (ak_mock_i2c_rx_index < ak_mock_i2c_rx_length) {
                I2C1RCV = ak_mock_i2c_rx_data[ak_mock_i2c_rx_index++];
            }
            break;
        case 6u:
            record(0x200u | I2C1CON1bits.ACKDT);
            I2C1CON1bits.ACKEN = 0u;
            I2C1STAT1bits.RBF = 0u;
            break;
        case 7u:
            record(event);
            if (!ak_mock_hold_stop) {
                I2C1CON1bits.PEN = 0u;
            }
            break;
        case 8u:
            if (!ak_mock_hold_adc_power) {
                AD1CONbits.ADRDY = 1u;
            }
            break;
        case 9u:
            if (!ak_mock_hold_adc_conversion) {
                AD1CH0DATA = ak_mock_adc_result;
                AD1STATbits.CH0RDY = 1u;
            }
            break;
        default:
            break;
    }
}

void ak_mock_reset(void)
{
    LATD = ODCD = TRISD = 0u;
    ANSELB = TRISB = ODCB = CNPUB = CNPDB = 0u;
    ANSELA = TRISA = 0u;
    memset((void *)&RPCONbits, 0, sizeof(RPCONbits));
    memset((void *)&RPINR10bits, 0, sizeof(RPINR10bits));
    memset((void *)&RPOR12bits, 0, sizeof(RPOR12bits));
    SPI1CON1 = SPI1CON2 = SPI1STAT = SPI1BRG = SPI1BUF = 0u;
    memset((void *)&SPI1CON1bits, 0, sizeof(SPI1CON1bits));
    memset((void *)&SPI1STATbits, 0, sizeof(SPI1STATbits));
    I2C1CON1 = I2C1CON2 = I2C1STAT1 = I2C1STAT2 = 0u;
    I2C1LBRG = I2C1HBRG = I2C1TRN = I2C1RCV = 0u;
    memset((void *)&I2C1CON1bits, 0, sizeof(I2C1CON1bits));
    memset((void *)&I2C1CON2bits, 0, sizeof(I2C1CON2bits));
    memset((void *)&I2C1STAT1bits, 0, sizeof(I2C1STAT1bits));
    memset((void *)&I2C1STAT2bits, 0, sizeof(I2C1STAT2bits));
    AD1CON = AD1STAT = AD1SWTRG = AD1CH0CON = AD1CH0DATA = 0u;
    memset((void *)&AD1CONbits, 0, sizeof(AD1CONbits));
    memset((void *)&AD1STATbits, 0, sizeof(AD1STATbits));
    memset((void *)&AD1CH0CONbits, 0, sizeof(AD1CH0CONbits));
    memset((void *)&AD1SWTRGbits, 0, sizeof(AD1SWTRGbits));
    memset((void *)&WDTCONbits, 0, sizeof(WDTCONbits));
    ak_mock_hold_stop = false;
    ak_mock_hold_spi_rx = false;
    ak_mock_spi_reply = 0u;
    ak_mock_i2c_nack_next = false;
    ak_mock_i2c_collision_next = false;
    memset(ak_mock_i2c_rx_data, 0, sizeof(ak_mock_i2c_rx_data));
    ak_mock_i2c_rx_length = ak_mock_i2c_rx_index = 0u;
    memset(ak_mock_events, 0, sizeof(ak_mock_events));
    ak_mock_event_count = 0u;
    ak_mock_hold_adc_power = false;
    ak_mock_hold_adc_conversion = false;
    ak_mock_adc_result = 0u;
    ak_mock_wdt_clear_count = 0u;
}

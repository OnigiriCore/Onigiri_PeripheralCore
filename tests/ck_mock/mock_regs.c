#include <string.h>
#include "xc.h"

volatile uint16_t LATD, PORTD, TRISD, ANSELD, ODCD;
volatile uint16_t TRISB, ANSELB;
volatile uint16_t SPI1CON1L, SPI1CON1H, SPI1CON2L, SPI1STATL;
volatile uint16_t SPI1BRGL, SPI1BUFL;
volatile ck_spi_con1l_bits_t SPI1CON1Lbits;
volatile ck_spi_statl_bits_t SPI1STATLbits;
volatile uint16_t I2C1CONL, I2C1STAT, I2C1BRG, I2C1TRN, I2C1RCV;
volatile ck_i2c_conl_bits_t I2C1CONLbits;
volatile ck_i2c_stat_bits_t I2C1STATbits;
volatile uint16_t ADCON1L, ADCON1H, ADCON2L, ADCON2H;
volatile uint16_t ADCON3L, ADCON3H, ADCON4L, ADCON4H;
volatile uint16_t ADCON5H, ADMOD0L, ADMOD0H, ADMOD1L, ADMOD1H;
volatile uint16_t ADIEL, ADIEH, ADCORE0L, ADCORE0H, ADTRIG0L;
volatile uint16_t TRISA, ANSELA, ADCBUF0;
volatile ck_adcon1l_bits_t ADCON1Lbits;
volatile ck_adcon3l_bits_t ADCON3Lbits;
volatile ck_adcon3h_bits_t ADCON3Hbits;
volatile ck_adcon5l_bits_t ADCON5Lbits;
volatile ck_adcon5h_bits_t ADCON5Hbits;
volatile ck_adstatl_bits_t ADSTATLbits;
volatile uint16_t WDTCONH;
volatile ck_wdtconl_bits_t WDTCONLbits;
volatile ck_rpinr20_bits_t RPINR20bits;
volatile ck_rpor20_bits_t RPOR20bits;
volatile ck_rpor19_bits_t RPOR19bits;

bool ck_mock_hold_spi_rx;
uint8_t ck_mock_spi_reply;
bool ck_mock_i2c_nack_next;
bool ck_mock_i2c_collision_next;
uint8_t ck_mock_i2c_rx_data[16];
size_t ck_mock_i2c_rx_length;
size_t ck_mock_i2c_rx_index;
unsigned ck_mock_i2c_events[64];
size_t ck_mock_i2c_event_count;
bool ck_mock_hold_adc_power;
bool ck_mock_hold_adc_conversion;
uint16_t ck_mock_adc_result;

static void record_event(unsigned event)
{
    if (ck_mock_i2c_event_count <
        sizeof(ck_mock_i2c_events) / sizeof(ck_mock_i2c_events[0])) {
        ck_mock_i2c_events[ck_mock_i2c_event_count++] = event;
    }
}

void ck_mock_write_rpcon(uint16_t value)
{
    (void)value;
}

void ck_mock_hook(unsigned event)
{
    switch (event) {
        case 1u: /* SPI write */
            if (!ck_mock_hold_spi_rx) {
                SPI1BUFL = ck_mock_spi_reply;
                SPI1STATLbits.SPIRBE = 0u;
            }
            break;
        case 2u: /* I2C START */
            record_event(event);
            I2C1CONLbits.SEN = 0u;
            break;
        case 3u: /* I2C repeated START */
            record_event(event);
            I2C1CONLbits.RSEN = 0u;
            break;
        case 4u: /* I2C write */
            record_event((unsigned)(0x100u | (I2C1TRN & 0xFFu)));
            I2C1STATbits.TBF = 0u;
            I2C1STATbits.TRSTAT = 0u;
            if (ck_mock_i2c_collision_next) {
                I2C1STATbits.BCL = 1u;
                ck_mock_i2c_collision_next = false;
            }
            if (ck_mock_i2c_nack_next) {
                I2C1STATbits.ACKSTAT = 1u;
                ck_mock_i2c_nack_next = false;
            } else {
                I2C1STATbits.ACKSTAT = 0u;
            }
            break;
        case 5u: /* I2C read */
            record_event(event);
            I2C1CONLbits.RCEN = 0u;
            I2C1STATbits.RBF = 1u;
            if (ck_mock_i2c_rx_index < ck_mock_i2c_rx_length) {
                I2C1RCV = ck_mock_i2c_rx_data[ck_mock_i2c_rx_index++];
            } else {
                I2C1RCV = 0u;
            }
            break;
        case 6u: /* I2C ACK/NACK */
            record_event((unsigned)(0x200u | I2C1CONLbits.ACKDT));
            I2C1CONLbits.ACKEN = 0u;
            I2C1STATbits.RBF = 0u;
            break;
        case 7u: /* I2C STOP */
            record_event(event);
            I2C1CONLbits.PEN = 0u;
            break;
        case 8u: /* ADC power */
            if (!ck_mock_hold_adc_power) {
                ADCON5Lbits.C0RDY = 1u;
            }
            break;
        case 9u: /* ADC trigger */
            if (!ck_mock_hold_adc_conversion) {
                ADCBUF0 = ck_mock_adc_result;
                ADSTATLbits.AN0RDY = 1u;
            }
            break;
        default:
            break;
    }
}

void ck_mock_reset(void)
{
    LATD = PORTD = TRISD = ANSELD = ODCD = 0u;
    TRISB = ANSELB = 0u;
    SPI1CON1L = SPI1CON1H = SPI1CON2L = SPI1STATL = 0u;
    SPI1BRGL = SPI1BUFL = 0u;
    memset((void *)&SPI1CON1Lbits, 0, sizeof(SPI1CON1Lbits));
    memset((void *)&SPI1STATLbits, 0, sizeof(SPI1STATLbits));
    I2C1CONL = I2C1STAT = I2C1BRG = I2C1TRN = I2C1RCV = 0u;
    memset((void *)&I2C1CONLbits, 0, sizeof(I2C1CONLbits));
    memset((void *)&I2C1STATbits, 0, sizeof(I2C1STATbits));
    ADCON1L = ADCON1H = ADCON2L = ADCON2H = 0u;
    ADCON3L = ADCON3H = ADCON4L = ADCON4H = 0u;
    ADCON5H = ADMOD0L = ADMOD0H = ADMOD1L = ADMOD1H = 0u;
    ADIEL = ADIEH = ADCORE0L = ADCORE0H = ADTRIG0L = 0u;
    TRISA = ANSELA = ADCBUF0 = 0u;
    memset((void *)&ADCON1Lbits, 0, sizeof(ADCON1Lbits));
    memset((void *)&ADCON3Lbits, 0, sizeof(ADCON3Lbits));
    memset((void *)&ADCON3Hbits, 0, sizeof(ADCON3Hbits));
    memset((void *)&ADCON5Lbits, 0, sizeof(ADCON5Lbits));
    memset((void *)&ADCON5Hbits, 0, sizeof(ADCON5Hbits));
    memset((void *)&ADSTATLbits, 0, sizeof(ADSTATLbits));
    WDTCONH = 0u;
    memset((void *)&WDTCONLbits, 0, sizeof(WDTCONLbits));
    memset((void *)&RPINR20bits, 0, sizeof(RPINR20bits));
    memset((void *)&RPOR20bits, 0, sizeof(RPOR20bits));
    memset((void *)&RPOR19bits, 0, sizeof(RPOR19bits));
    ck_mock_hold_spi_rx = false;
    ck_mock_spi_reply = 0u;
    ck_mock_i2c_nack_next = false;
    ck_mock_i2c_collision_next = false;
    memset(ck_mock_i2c_rx_data, 0, sizeof(ck_mock_i2c_rx_data));
    ck_mock_i2c_rx_length = 0u;
    ck_mock_i2c_rx_index = 0u;
    memset(ck_mock_i2c_events, 0, sizeof(ck_mock_i2c_events));
    ck_mock_i2c_event_count = 0u;
    ck_mock_hold_adc_power = false;
    ck_mock_hold_adc_conversion = false;
    ck_mock_adc_result = 0u;
}

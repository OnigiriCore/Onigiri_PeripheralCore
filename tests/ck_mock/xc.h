#ifndef CK_MOCK_XC_H
#define CK_MOCK_XC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned SPIEN:1;
    unsigned MSTEN:1;
    unsigned MODE16:1;
    unsigned MODE32:1;
    unsigned MCLKEN:1;
    unsigned CKP:1;
    unsigned CKE:1;
    unsigned ENHBUF:1;
} ck_spi_con1l_bits_t;

typedef struct {
    unsigned SPITBF:1;
    unsigned SPIRBE:1;
    unsigned SPIROV:1;
} ck_spi_statl_bits_t;

typedef struct {
    unsigned I2CEN:1;
    unsigned SEN:1;
    unsigned RSEN:1;
    unsigned PEN:1;
    unsigned RCEN:1;
    unsigned ACKEN:1;
    unsigned ACKDT:1;
} ck_i2c_conl_bits_t;

typedef struct {
    unsigned ACKSTAT:1;
    unsigned IWCOL:1;
    unsigned BCL:1;
    unsigned I2COV:1;
    unsigned TRSTAT:1;
    unsigned TBF:1;
    unsigned RBF:1;
} ck_i2c_stat_bits_t;

typedef struct { unsigned ADON:1; } ck_adcon1l_bits_t;
typedef struct { unsigned SWCTRG:1; unsigned CNVCHSEL:6; } ck_adcon3l_bits_t;
typedef struct { unsigned C0EN:1; } ck_adcon3h_bits_t;
typedef struct { unsigned C0PWR:1; unsigned C0RDY:1; } ck_adcon5l_bits_t;
typedef struct { unsigned WARMTIME:4; } ck_adcon5h_bits_t;
typedef struct { unsigned AN0RDY:1; } ck_adstatl_bits_t;
typedef struct { unsigned ON:1; } ck_wdtconl_bits_t;
typedef struct { unsigned SCK1R:8; unsigned SDI1R:8; } ck_rpinr20_bits_t;
typedef struct { unsigned RP72R:8; } ck_rpor20_bits_t;
typedef struct { unsigned RP70R:8; } ck_rpor19_bits_t;

extern volatile uint16_t LATD, PORTD, TRISD, ANSELD, ODCD;
extern volatile uint16_t TRISB, ANSELB;
extern volatile uint16_t SPI1CON1L, SPI1CON1H, SPI1CON2L, SPI1STATL;
extern volatile uint16_t SPI1BRGL, SPI1BUFL;
extern volatile ck_spi_con1l_bits_t SPI1CON1Lbits;
extern volatile ck_spi_statl_bits_t SPI1STATLbits;
extern volatile uint16_t I2C1CONL, I2C1STAT, I2C1BRG, I2C1TRN, I2C1RCV;
extern volatile ck_i2c_conl_bits_t I2C1CONLbits;
extern volatile ck_i2c_stat_bits_t I2C1STATbits;
extern volatile uint16_t ADCON1L, ADCON1H, ADCON2L, ADCON2H;
extern volatile uint16_t ADCON3L, ADCON3H, ADCON4L, ADCON4H;
extern volatile uint16_t ADCON5H, ADMOD0L, ADMOD0H, ADMOD1L, ADMOD1H;
extern volatile uint16_t ADIEL, ADIEH, ADCORE0L, ADCORE0H, ADTRIG0L;
extern volatile uint16_t TRISA, ANSELA, ADCBUF0;
extern volatile ck_adcon1l_bits_t ADCON1Lbits;
extern volatile ck_adcon3l_bits_t ADCON3Lbits;
extern volatile ck_adcon3h_bits_t ADCON3Hbits;
extern volatile ck_adcon5l_bits_t ADCON5Lbits;
extern volatile ck_adcon5h_bits_t ADCON5Hbits;
extern volatile ck_adstatl_bits_t ADSTATLbits;
extern volatile uint16_t WDTCONH;
extern volatile ck_wdtconl_bits_t WDTCONLbits;
extern volatile ck_rpinr20_bits_t RPINR20bits;
extern volatile ck_rpor20_bits_t RPOR20bits;
extern volatile ck_rpor19_bits_t RPOR19bits;

void ck_mock_write_rpcon(uint16_t value);
void ck_mock_hook(unsigned event);
void ck_mock_reset(void);

extern bool ck_mock_hold_spi_rx;
extern uint8_t ck_mock_spi_reply;
extern bool ck_mock_i2c_nack_next;
extern bool ck_mock_i2c_collision_next;
extern uint8_t ck_mock_i2c_rx_data[16];
extern size_t ck_mock_i2c_rx_length;
extern size_t ck_mock_i2c_rx_index;
extern unsigned ck_mock_i2c_events[64];
extern size_t ck_mock_i2c_event_count;
extern bool ck_mock_hold_adc_power;
extern bool ck_mock_hold_adc_conversion;
extern uint16_t ck_mock_adc_result;

#define __builtin_write_RPCON(value) ck_mock_write_rpcon((uint16_t)(value))
#define CK_HAL_TEST_HOOK(event) ck_mock_hook((unsigned)(event))

#endif

#ifndef AK_MOCK_XC_H
#define AK_MOCK_XC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned SDI1R:8;
    unsigned SCK1R:8;
    unsigned SS1R:8;
    unsigned reserved:8;
} ak_rpinr10_bits_t;

typedef struct {
    unsigned RP49R:7; unsigned r0:1;
    unsigned RP50R:7; unsigned r1:1;
    unsigned RP51R:7; unsigned r2:1;
    unsigned RP52R:7; unsigned r3:1;
} ak_rpor12_bits_t;

typedef struct {
    unsigned ENHBUF:1; unsigned SPIFE:1; unsigned MCLKEN:1;
    unsigned DISSCK:1; unsigned DISSDI:1; unsigned MSTEN:1;
    unsigned CKP:1; unsigned SSEN:1; unsigned CKE:1;
    unsigned SMP:1; unsigned MODE16:1; unsigned MODE32:1;
    unsigned DISSDO:1; unsigned SIDL:1; unsigned r0:1;
    unsigned ON:1;
} ak_spi_con1_bits_t;

typedef struct {
    unsigned SPIRBF:1; unsigned SPITBF:1; unsigned r0:1;
    unsigned SPITBE:1; unsigned r1:1; unsigned SPIRBE:1;
    unsigned SPIROV:1; unsigned SRMT:1; unsigned SPITUR:1;
    unsigned r2:23;
} ak_spi_stat_bits_t;

typedef struct {
    unsigned SEN:1; unsigned RSEN:1; unsigned PEN:1;
    unsigned RCEN:1; unsigned ACKEN:1; unsigned ACKDT:1;
    unsigned STREN:1; unsigned GCEN:1; unsigned r0:1;
    unsigned DISSLW:1; unsigned A10M:1; unsigned STRICT:1;
    unsigned SCLREL:1; unsigned SIDL:1; unsigned r1:1;
    unsigned ON:1;
} ak_i2c_con1_bits_t;

typedef struct {
    unsigned PSZ:16; unsigned BITE:1; unsigned SMEN:1;
    unsigned NDA:1; unsigned EOPSC:2; unsigned HNACKIGN:1;
    unsigned ACKC:2; unsigned reserved:8;
} ak_i2c_con2_bits_t;

typedef struct {
    unsigned TBF:1; unsigned RBF:1; unsigned R_W:1;
    unsigned S:1; unsigned P:1; unsigned D_A:1;
    unsigned I2COV:1; unsigned IWCOL:1; unsigned ADD10:1;
    unsigned GCSTAT:1; unsigned BCL:1; unsigned r0:2;
    unsigned ACKTIM:1; unsigned TRSTAT:1; unsigned ACKSTAT:1;
    unsigned reserved:16;
} ak_i2c_stat1_bits_t;

typedef struct {
    unsigned SCLCNT:4; unsigned r0:7; unsigned ERR:1;
    unsigned reserved:20;
} ak_i2c_stat2_bits_t;

typedef struct {
    unsigned r0:5; unsigned CALCNT:2; unsigned BUFEN:1;
    unsigned TSTEN:1; unsigned r1:1; unsigned TSTLOCK:1;
    unsigned r2:2; unsigned SIDL:1; unsigned r3:1;
    unsigned ON:1; unsigned STNDBY:1; unsigned VREFMOD:1;
    unsigned RPTCNT:6; unsigned MODE:2; unsigned CALRATE:2;
    unsigned ACALEN:1; unsigned CALREQ:1; unsigned CALRDY:1;
    unsigned ADRDY:1;
} ak_ad1con_bits_t;

typedef struct {
    unsigned CH0RDY:1; unsigned reserved:31;
} ak_ad1stat_bits_t;

typedef struct {
    unsigned TRG1SRC:5; unsigned SAMC:3; unsigned NINSEL:2;
    unsigned LEFT:1; unsigned PINSEL:4; unsigned DIFF:1;
    unsigned CMPMOD:3; unsigned TRG2SRC:5; unsigned EIEN:1;
    unsigned TRG1POL:1; unsigned ACCRO:1; unsigned ACCBRST:1;
    unsigned ACCNUM:2; unsigned MODE:2;
} ak_ad1ch0con_bits_t;

typedef struct {
    unsigned CH0TRG:1; unsigned reserved:31;
} ak_ad1swtrg_bits_t;

typedef struct { unsigned IOLOCK:1; unsigned reserved:31; } ak_rpcon_bits_t;
typedef struct { unsigned WINDIS:1; unsigned r0:14; unsigned ON:1; } ak_wdt_bits_t;

extern volatile uint32_t LATD, ODCD, TRISD;
extern volatile uint32_t ANSELB, TRISB, ODCB, CNPUB, CNPDB;
extern volatile uint32_t ANSELA, TRISA;
extern volatile ak_rpcon_bits_t RPCONbits;
extern volatile ak_rpinr10_bits_t RPINR10bits;
extern volatile ak_rpor12_bits_t RPOR12bits;
extern volatile uint32_t SPI1CON1, SPI1CON2, SPI1STAT, SPI1BRG, SPI1BUF;
extern volatile ak_spi_con1_bits_t SPI1CON1bits;
extern volatile ak_spi_stat_bits_t SPI1STATbits;
extern volatile uint32_t I2C1CON1, I2C1CON2, I2C1STAT1, I2C1STAT2;
extern volatile uint32_t I2C1LBRG, I2C1HBRG, I2C1TRN, I2C1RCV;
extern volatile ak_i2c_con1_bits_t I2C1CON1bits;
extern volatile ak_i2c_con2_bits_t I2C1CON2bits;
extern volatile ak_i2c_stat1_bits_t I2C1STAT1bits;
extern volatile ak_i2c_stat2_bits_t I2C1STAT2bits;
extern volatile uint32_t AD1CON, AD1STAT, AD1SWTRG, AD1CH0CON, AD1CH0DATA;
extern volatile ak_ad1con_bits_t AD1CONbits;
extern volatile ak_ad1stat_bits_t AD1STATbits;
extern volatile ak_ad1ch0con_bits_t AD1CH0CONbits;
extern volatile ak_ad1swtrg_bits_t AD1SWTRGbits;
extern volatile ak_wdt_bits_t WDTCONbits;

void ak_mock_clrwdt(void);
void ak_mock_hook(unsigned event);
void ak_mock_reset(void);

extern bool ak_mock_hold_spi_rx;
extern uint8_t ak_mock_spi_reply;
extern bool ak_mock_hold_stop;
extern bool ak_mock_i2c_nack_next;
extern bool ak_mock_i2c_collision_next;
extern uint8_t ak_mock_i2c_rx_data[16];
extern size_t ak_mock_i2c_rx_length;
extern size_t ak_mock_i2c_rx_index;
extern unsigned ak_mock_events[64];
extern size_t ak_mock_event_count;
extern bool ak_mock_hold_adc_power;
extern bool ak_mock_hold_adc_conversion;
extern uint16_t ak_mock_adc_result;
extern unsigned ak_mock_wdt_clear_count;

#define __builtin_clrwdt() ak_mock_clrwdt()
#define AK_HAL_TEST_HOOK(event) ak_mock_hook((unsigned)(event))

#endif

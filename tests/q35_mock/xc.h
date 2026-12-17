#ifndef MOCK_XC_H
#define MOCK_XC_H

#include <stdint.h>

/* Register bitfield models used only by the host behavioral harness. */
typedef struct { unsigned EN:1; unsigned MST:1; unsigned LSBF:1; } spi_con0_bits_t;
typedef struct { unsigned SSP:1; unsigned CKP:1; unsigned CKE:1; } spi_con1_bits_t;
typedef struct { unsigned RXR:1; unsigned TXR:1; } spi_con2_bits_t;
typedef struct { unsigned CLRBF:1; unsigned RXRE:1; unsigned TXWE:1; } spi_status_bits_t;
typedef struct { unsigned SPI1RXIF:1; } pir6_bits_t;
typedef struct { unsigned MODE:3; unsigned RSEN:1; unsigned S:1; unsigned EN:1; unsigned MDR:1; } i2c_con0_bits_t;
typedef struct { unsigned ACKCNT:1; unsigned ACKSTAT:1; } i2c_con1_bits_t;
typedef struct { unsigned MMA:1; } i2c_stat0_bits_t;
typedef struct { unsigned TXBE:1; unsigned RXBF:1; } i2c_stat1_bits_t;
typedef struct { unsigned NACKIF:1; unsigned BCLIF:1; unsigned BTOIF:1; } i2c_err_bits_t;
typedef struct { unsigned ADGO:1; unsigned ADFM:1; unsigned ADCS:1; unsigned ADON:1; } adcon0_bits_t;
typedef struct { unsigned GIE:1; } intcon0_bits_t;
typedef struct { unsigned PPSLOCKED:1; } ppslock_bits_t;

extern volatile uint8_t PORTA,PORTB,PORTC,PORTD,PORTE,PORTF;
extern volatile uint8_t LATA,LATB,LATC,LATD,LATE,LATF;
extern volatile uint8_t TRISA,TRISB,TRISC,TRISD,TRISE,TRISF;
extern volatile uint8_t ANSELA,ANSELB,ANSELC,ANSELE,ANSELF;
extern volatile uint8_t WPUA,WPUB,WPUC,WPUD,WPUE,WPUF;
extern volatile uint8_t ODCONA,ODCONB,ODCONC,ODCOND,ODCONE,ODCONF;
extern volatile uint8_t SLRCONC,INLVLC;
extern volatile uint8_t PPSLOCK;
extern volatile ppslock_bits_t PPSLOCKbits;
extern volatile intcon0_bits_t INTCON0bits;

extern volatile uint8_t RC2PPS,RC3PPS,RC4PPS,RC6PPS;
extern volatile uint8_t SPI1SDIPPS,I2C1SCLPPS,I2C1SDAPPS;

extern volatile uint8_t SPI1CON0,SPI1CON1,SPI1CON2,SPI1CLK,SPI1BAUD,SPI1TWIDTH;
extern volatile uint8_t SPI1TCNTH,SPI1TCNTL,SPI1TXB,SPI1RXB;
extern volatile spi_con0_bits_t SPI1CON0bits;
extern volatile spi_con1_bits_t SPI1CON1bits;
extern volatile spi_con2_bits_t SPI1CON2bits;
extern volatile spi_status_bits_t SPI1STATUSbits;
extern volatile pir6_bits_t PIR6bits;

extern volatile uint8_t I2C1CON0,I2C1CON1,I2C1CON2,I2C1CON3;
extern volatile uint8_t I2C1PIE,I2C1PIR,I2C1ERR,I2C1CLK,I2C1BAUD;
extern volatile uint8_t I2C1ADB1,I2C1CNTL,I2C1CNTH,I2C1TXB,I2C1RXB;
extern volatile i2c_con0_bits_t I2C1CON0bits;
extern volatile i2c_con1_bits_t I2C1CON1bits;
extern volatile i2c_stat0_bits_t I2C1STAT0bits;
extern volatile i2c_stat1_bits_t I2C1STAT1bits;
extern volatile i2c_err_bits_t I2C1ERRbits;

extern volatile uint8_t ADREF,ADCON0,ADPCH,ADRESH,ADRESL;
extern volatile uint8_t ADACT,ADCON1,ADCON2,ADCON3;
extern volatile uint16_t ADPRE,ADACQ;
extern volatile adcon0_bits_t ADCON0bits;

void mock_regs_reset(void);
#define CLRWDT() do { } while (0)

#endif

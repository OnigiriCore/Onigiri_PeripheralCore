#include <string.h>
#include "xc.h"

volatile uint8_t PORTA,PORTB,PORTC,PORTD,PORTE,PORTF;
volatile uint8_t LATA,LATB,LATC,LATD,LATE,LATF;
volatile uint8_t TRISA,TRISB,TRISC,TRISD,TRISE,TRISF;
volatile uint8_t ANSELA,ANSELB,ANSELC,ANSELE,ANSELF;
volatile uint8_t WPUA,WPUB,WPUC,WPUD,WPUE,WPUF;
volatile uint8_t ODCONA,ODCONB,ODCONC,ODCOND,ODCONE,ODCONF;
volatile uint8_t SLRCONC,INLVLC;
volatile uint8_t PPSLOCK;
volatile ppslock_bits_t PPSLOCKbits;
volatile intcon0_bits_t INTCON0bits;

volatile uint8_t RC2PPS,RC3PPS,RC4PPS,RC6PPS;
volatile uint8_t SPI1SDIPPS,I2C1SCLPPS,I2C1SDAPPS;

volatile uint8_t SPI1CON0,SPI1CON1,SPI1CON2,SPI1CLK,SPI1BAUD,SPI1TWIDTH;
volatile uint8_t SPI1TCNTH,SPI1TCNTL,SPI1TXB,SPI1RXB;
volatile spi_con0_bits_t SPI1CON0bits;
volatile spi_con1_bits_t SPI1CON1bits;
volatile spi_con2_bits_t SPI1CON2bits;
volatile spi_status_bits_t SPI1STATUSbits;
volatile pir6_bits_t PIR6bits;

volatile uint8_t I2C1CON0,I2C1CON1,I2C1CON2,I2C1CON3;
volatile uint8_t I2C1PIE,I2C1PIR,I2C1ERR,I2C1CLK,I2C1BAUD;
volatile uint8_t I2C1ADB1,I2C1CNTL,I2C1CNTH,I2C1TXB,I2C1RXB;
volatile i2c_con0_bits_t I2C1CON0bits;
volatile i2c_con1_bits_t I2C1CON1bits;
volatile i2c_stat0_bits_t I2C1STAT0bits;
volatile i2c_stat1_bits_t I2C1STAT1bits;
volatile i2c_err_bits_t I2C1ERRbits;

volatile uint8_t ADREF,ADCON0,ADPCH,ADRESH,ADRESL;
volatile uint8_t ADACT,ADCON1,ADCON2,ADCON3;
volatile uint16_t ADPRE,ADACQ;
volatile adcon0_bits_t ADCON0bits;

void mock_regs_reset(void)
{
    ADACT=ADCON1=ADCON2=ADCON3=0u;
    ADPRE=ADACQ=0u;
    PORTA=PORTB=PORTC=PORTD=PORTE=PORTF=0u;
    LATA=LATB=LATC=LATD=LATE=LATF=0u;
    TRISA=TRISB=TRISC=TRISD=TRISE=TRISF=0xFFu;
    ANSELA=ANSELB=ANSELC=ANSELE=ANSELF=0xFFu;
    WPUA=WPUB=WPUC=WPUD=WPUE=WPUF=0u;
    ODCONA=ODCONB=ODCONC=ODCOND=ODCONE=ODCONF=0u;
    SLRCONC=INLVLC=PPSLOCK=0u;
    memset((void *)&PPSLOCKbits,0,sizeof(PPSLOCKbits));
    memset((void *)&INTCON0bits,0,sizeof(INTCON0bits));
    RC2PPS=RC3PPS=RC4PPS=RC6PPS=0u;
    SPI1SDIPPS=I2C1SCLPPS=I2C1SDAPPS=0u;
    SPI1CON0=SPI1CON1=SPI1CON2=SPI1CLK=SPI1BAUD=SPI1TWIDTH=0u;
    SPI1TCNTH=SPI1TCNTL=SPI1TXB=SPI1RXB=0u;
    memset((void *)&SPI1CON0bits,0,sizeof(SPI1CON0bits));
    memset((void *)&SPI1CON1bits,0,sizeof(SPI1CON1bits));
    memset((void *)&SPI1CON2bits,0,sizeof(SPI1CON2bits));
    memset((void *)&SPI1STATUSbits,0,sizeof(SPI1STATUSbits));
    memset((void *)&PIR6bits,0,sizeof(PIR6bits));
    I2C1CON0=I2C1CON1=I2C1CON2=I2C1CON3=0u;
    I2C1PIE=I2C1PIR=I2C1ERR=I2C1CLK=I2C1BAUD=0u;
    I2C1ADB1=I2C1CNTL=I2C1CNTH=I2C1TXB=I2C1RXB=0u;
    memset((void *)&I2C1CON0bits,0,sizeof(I2C1CON0bits));
    memset((void *)&I2C1CON1bits,0,sizeof(I2C1CON1bits));
    memset((void *)&I2C1STAT0bits,0,sizeof(I2C1STAT0bits));
    memset((void *)&I2C1STAT1bits,0,sizeof(I2C1STAT1bits));
    memset((void *)&I2C1ERRbits,0,sizeof(I2C1ERRbits));
    ADREF=ADCON0=ADPCH=ADRESH=ADRESL=0u;
    memset((void *)&ADCON0bits,0,sizeof(ADCON0bits));
}

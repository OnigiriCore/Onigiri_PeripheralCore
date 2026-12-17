#include <xc.h>

/* Standalone static-reference image: internal FRC, software-controlled WDT. */
#pragma config BWRP = OFF
#pragma config BSS = DISABLED
#pragma config BSEN = OFF
#pragma config GWRP = OFF
#pragma config GSS = DISABLED
#pragma config CWRP = OFF
#pragma config CSS = DISABLED
#pragma config AIVTDIS = OFF
#pragma config BSLIM = 0x1FFF

#pragma config FNOSC = FRC
#pragma config IESO = OFF
#pragma config POSCMD = NONE
#pragma config OSCIOFNC = ON
#pragma config FCKSM = CSECMD
#pragma config XTCFG = G3
#pragma config XTBST = DISABLE

#pragma config RWDTPS = PS1048576
#pragma config RCLKSEL = LPRC
#pragma config WINDIS = ON
#pragma config WDTWIN = WIN25
#pragma config SWDTPS = PS1048576
#pragma config FWDTEN = ON_SW

#pragma config BISTDIS = DISABLED
#pragma config ICS = PGD3
#pragma config JTAGEN = OFF
#pragma config NOBTSWP = DISABLED

#pragma config DMTIVTL = 0x0
#pragma config DMTIVTH = 0x0
#pragma config DMTCNTL = 0x0
#pragma config DMTCNTH = 0x0
#pragma config DMTDIS = OFF

#pragma config ALTI2C1 = OFF
#pragma config ALTI2C2 = OFF
#pragma config ALTI2C3 = OFF
#pragma config SMBEN = SMBUS
#pragma config SPI2PIN = PPS

#pragma config CTXT1 = OFF
#pragma config CTXT2 = OFF
#pragma config CTXT3 = OFF
#pragma config CTXT4 = OFF

#pragma config BSEQ = 0xFFF
#pragma config IBSEQ = 0xFFF

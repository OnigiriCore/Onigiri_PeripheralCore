/* Link-only check for the portable examples. No register or pin access. */
#include "motion.h"
#include "filters.h"
#include "lanes.h"
#include "fanout.h"
static Receiver rx={.prev=0xffff};
static scan_store history;
static serial_op op;
static player p={.due=100};
static uint8_t packet[PAYLOAD];
static int32_t block[AXES*POINTS],active[POINTS];
static uint16_t raw[CHANNELS];
static int64_t early[CHANNELS],late[CHANNELS];
static volatile uint16_t input_word,completed;
static volatile int status;
static void receive(unsigned lane,uint8_t byte){
    completed=(uint16_t)((lane<<8)|byte);
}
int main(void){
    status=pack_block(packet,0,block);
    status=offer(&p,packet,sizeof packet,0);
    status=advance(&p,100,active);
    status=serial_begin(&op,24,3,-7,17,1);
    for(unsigned i=0;i<24;i++){
        uint16_t word=input_word;
        status=serial_bit(&op,word&1,(word>>1)&1);
        status=align_scan(&history,raw,early,late);
        completed=sample(&rx,word,receive).completed;
    }
    return status;
}

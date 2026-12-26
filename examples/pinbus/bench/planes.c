#include <stdio.h>
#include "../data.h"
int main(void){
    uint32_t image[SYMBOLS];
    prepare(image,65535u);
    for(unsigned i=0;i<SYMBOLS;i++) printf("%04x\n",(unsigned)image[i]);
    return 0;
}

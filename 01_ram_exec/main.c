#include <stdio.h>
#include <stdint.h>

#include "pico/stdlib.h"

#if !PICO_NO_FLASH
#error "This program must un from SARM"
#endif

int main(void){
    uint32_t count = 0;

    stdio_init_all();

    sleep_ms(2000);

    printf("Pico Flash Diagnostics\n");
    printf("SRAM Execution Test\n");

    while(true){
        printf("RAM running: %1u\n", (unsigned long)count);
        count++;

        sleep_ms(1000);
    }
}



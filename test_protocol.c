#include <assert.h>
#include <stdio.h>
#include "terminal/esp32/control.h"

int main(void) {
    const uint8_t request[] = {1,4,0,0,0,4,0xf1,0xc9};
    uint8_t reply[13];
    Parser parser = {0};
    Climate value = update_climate(IDLE,-123,450);
    assert(frame_crc(request,8)==0);
    for (int i=0;i<8;i++) {
        assert(!receive_byte(&parser,request[i] ^ (i==7),value,reply));
    }
    for (int i=0;i<7;i++) assert(!receive_byte(&parser,request[i],value,reply));
    assert(receive_byte(&parser,request[7],value,reply)==13);
    assert(reply[3]==0xff && reply[4]==0x85 && frame_crc(reply,13)==0);
    assert(update_climate(IDLE,300,500).state==COOLING);
    assert(update_climate(COOLING,281,500).state==COOLING);
    assert(update_climate(COOLING,280,500).state==IDLE);
    assert(update_climate(IDLE,230,1001).state==SENSOR_FAULT);
    puts("PASS RTU CRC recovery, signed encoding, hysteresis boundaries and bad humidity");
}

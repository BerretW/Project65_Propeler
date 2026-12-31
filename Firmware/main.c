#include "pico/stdlib.h"
#include "hardware/gpio.h"
#define A0 8
#define RD 11
#define CS 12
#define WR 13
#define EE_CS 14
#define IRQ 15
#define SCK 26
#define MISO 27
#define MOSI 28
#define RESET 29
#define DATA 255u
// Diagnostic polling prototype: bus timing is not validated.
static uint8_t spi_byte(uint8_t v) {
    uint8_t r=0;
    for(int i=7;i>=0;i--){
        gpio_put(MOSI,(v>>i)&1);
        busy_wait_us_32(1);
        gpio_put(SCK,1);
        busy_wait_us_32(1);
        r=(r<<1)|gpio_get(MISO);
        gpio_put(SCK,0);
    }
    return r;
}
static void output(unsigned p,bool v){
    gpio_init(p); gpio_put(p,v); gpio_set_dir(p,GPIO_OUT);
}
int main(void){
    for(unsigned i=0;i<8;i++) gpio_init(i);
    const unsigned inputs[]={A0,RD,CS,WR,RESET,MISO,IRQ,9,10};
    for(unsigned i=0;i<sizeof(inputs)/sizeof(inputs[0]);i++) gpio_init(inputs[i]);
    output(EE_CS,1); output(SCK,0); output(MOSI,0);
    uint8_t response=0xff, status=0x10;
    bool selected=false;
    while(true){
        uint32_t p=gpio_get_all();
        if(!(p&(1u<<RESET))){
            gpio_set_dir_in_masked(DATA); gpio_put(EE_CS,1);
            selected=false; response=0xff; status=0x10; continue;
        }
        if(p&(1u<<CS)) continue;
        bool a=p&(1u<<A0);
        if(!(p&(1u<<RD)) && (p&(1u<<WR))){
            gpio_put_masked(DATA,a?response:(status|selected));
            gpio_set_dir_out_masked(DATA);
            while(!(gpio_get_all()&(1u<<RD)) && !(gpio_get_all()&(1u<<CS)) && gpio_get(RESET)) tight_loop_contents();
            gpio_set_dir_in_masked(DATA);
        } else if(!(p&(1u<<WR)) && (p&(1u<<RD))){
            uint8_t v=p&DATA;
            while(!(gpio_get_all()&(1u<<WR)) && !(gpio_get_all()&(1u<<CS)) && gpio_get(RESET)) {v=gpio_get_all()&DATA;}
            if(!gpio_get(RESET)) continue;
            if(!a){
                if(v==0 || v==1){selected=v;gpio_put(EE_CS,!selected);}
                else if(v==2){response=0x01;}
            } else if(selected) response=spi_byte(v);
        }
    }
}

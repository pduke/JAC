/* JAC - Paul Duke - MIT. jpic, Pico 2 W ICSP development probe. */
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>
#include "icsp.h"
static const unsigned led_pins[]={27,26,22}; /* verified blue, red, green */
void io_init(unsigned pin) {
    gpio_init(pin);
    gpio_set_dir(pin,GPIO_IN);
    gpio_disable_pulls(pin);
    gpio_put(pin,false);
}
void io_dir(unsigned pin,bool out) { gpio_set_dir(pin,out?GPIO_OUT:GPIO_IN); }
void io_put(unsigned pin,bool value) { gpio_put(pin,value); }
bool io_get(unsigned pin) { return gpio_get(pin); }
void io_wait_us(uint32_t us) { busy_wait_us_32(us); }
static void leds(unsigned mask) {
    for (unsigned i=0;i<3;++i) gpio_put(led_pins[i],!(mask&(1u<<i)));
}
static void led_init(void) {
    for (unsigned i=0;i<3;++i) {
        gpio_init(led_pins[i]);
        gpio_put(led_pins[i],true); /* common anode, initially off */
        gpio_set_dir(led_pins[i],GPIO_OUT);
    }
}
static void led_test(void) {
    for (unsigned i=0;i<3;++i) {
        static const char *const color[]={"blue","red","green"};
        printf("LED GP%u %s\n",led_pins[i],color[i]);
        leds(1u<<i);
        sleep_ms(1000);
        leds(0);
        sleep_ms(200);
    }
    puts("LED all");
    leds(7);
    sleep_ms(1000);
    leds(0);
    puts("END");
}
static void identify(void) {
    leds(7);
    icsp_identity first=icsp_probe(), second=icsp_probe();
    leds(0);
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.device,(unsigned)first.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.device,(unsigned)second.revision);
    if (first.device==PIC18F27Q43_ID && second.device==first.device &&
        first.revision==second.revision && first.revision!=0 && first.revision!=0xffffu)
        puts("OK PIC18F27Q43");
    else
        puts("ERROR device not confirmed; check power, MCLR, ICSPCLK, ICSPDAT and LVP");
    puts("END");
}
static void inspect(void) {
    icsp_snapshot first={0},second={0};
    leds(1); /* blue: busy */
    bool valid=icsp_inspect(&first);
    bool repeat=icsp_inspect(&second);
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.id.device,(unsigned)first.id.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.id.device,(unsigned)second.id.revision);
    if (!valid || !repeat || !icsp_same_snapshot(&first,&second)) {
        puts("ERROR repeated inspection does not match");
        leds(2);
    } else {
        for (unsigned i=0;i<CONFIG_COUNT;++i)
            printf("CONFIG%u [0x%06lX]=0x%02X\n",i+1,(unsigned long)(0x300000u+i),(unsigned)first.config[i]);
        printf("LVP=%s CP=%s PPS1WAY=%s\n",first.config[3]&0x20?"ON":"OFF",
               first.config[9]&1?"OFF":"ON",first.config[3]&8?"ON":"OFF");
        static const char *const dci_names[]={"ERSIZ (words)","WLSIZ (words)","URSIZ (pages)","EESIZ (bytes)","PCNT (pins)"};
        for (unsigned i=0;i<DCI_COUNT;++i)
            printf("DCI %s=%u (0x%04X)\n",dci_names[i],(unsigned)first.dci[i],(unsigned)first.dci[i]);
        for (unsigned i=0;i<SAMPLE_WORDS;++i)
            printf("FLASH[0x%06lX]=0x%04X\n",(unsigned long)(2u*i),(unsigned)first.flash[i]);
        printf("FLASH[0x01FFFE]=0x%04X\n",(unsigned)first.last_word);
        if (icsp_geometry_ok(&first) && (first.config[3]&0x20)) {
            puts("OK inspection");
            leds(4);
        } else {
            puts("ERROR geometry or LVP does not match expected device");
            leds(2);
        }
    }
    puts("END");
}
static void selftest(void) {
    puts("TEST final initially blank flash page 0x01FF00-0x01FFFF");
    leds(1);
    icsp_test_result r=icsp_flash_selftest();
    switch (r.status) {
    case ICSP_TEST_OK:
        puts("WRITE 0x01FFFE=0xA55A VERIFIED");
        puts("ERASE 0x01FF00-0x01FFFF VERIFIED (128 words)");
        puts("CONFIGURATION and DCI unchanged");
        puts("OK flash selftest");
        leds(4);
        break;
    case ICSP_TEST_TARGET:
        puts("ERROR requires confirmed PIC18F27Q43, factory config and geometry; no write");
        leds(2); break;
    case ICSP_TEST_NOT_BLANK:
        printf("ERROR page not blank at 0x%06lX: 0x%04X; no write\n",(unsigned long)r.address,(unsigned)r.actual);
        leds(2); break;
    case ICSP_TEST_WRITE_VERIFY:
        printf("ERROR write verification at 0x%06lX: 0x%04X; no erase attempted\n",(unsigned long)r.address,(unsigned)r.actual);
        leds(2); break;
    case ICSP_TEST_ERASE_VERIFY:
        printf("ERROR erase verification at 0x%06lX: 0x%04X\n",(unsigned long)r.address,(unsigned)r.actual);
        leds(2); break;
    default:
        puts("ERROR final device/configuration check failed");
        leds(2); break;
    }
    puts("END");
}
/* RAM staging only; USB data does not reach ICSP until explicit commit. */
static uint16_t image[PIC_PAGES*PAGE_WORDS];
static bool pages[PIC_PAGES], loading;
static int hex_digit(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    if (c>='A' && c<='F') return c-'A'+10;
    return -1;
}
static bool parse_hex(const char *s,unsigned n,uint32_t *v) {
    *v=0;
    while (n--) {
        int d=hex_digit(*s++);
        if (d<0) return false;
        *v=(*v<<4)|(unsigned)d;
    }
    return true;
}
static bool stage_page(const char *s) {
    uint32_t addr;
    if (!loading || strlen(s)!=6+1+512 || s[6]!=' ' ||
        !parse_hex(s,6,&addr) || (addr&255u) || addr>=0x20000u) return false;
    unsigned p=addr/256u;
    if (pages[p]) return false;
    for (unsigned w=0;w<PAGE_WORDS;++w) {
        uint32_t lo,hi;
        if (!parse_hex(s+7+4*w,2,&lo) || !parse_hex(s+9+4*w,2,&hi)) return false;
        image[p*PAGE_WORDS+w]=(uint16_t)(lo|(hi<<8));
    }
    pages[p]=true;
    return true;
}
static void commit_image(void) {
    if (!loading) { puts("ERROR no staged image\nEND"); return; }
    loading=false;
    leds(1);
    icsp_image_result r=icsp_write_image(image,pages);
    if (r.status==IMAGE_OK) {
        printf("WORDS WRITTEN=%u\n",r.words_written);
        puts("FLASH AND CONFIG VERIFIED\nOK image");
        leds(4);
    } else {
        printf("ERROR image status=%u address=0x%06lX actual=0x%04X expected=0x%04X\n",
               (unsigned)r.status,(unsigned long)r.address,(unsigned)r.actual,(unsigned)r.expected);
        leds(2);
    }
    puts("END");
}
int main(void) {
    icsp_init();
    led_init();
    stdio_init_all();
    char command[540];
    unsigned len=0;
    bool overflow=false;
    for (;;) {
        int c=getchar_timeout_us(10000);
        if (c<0) continue;
        if (c=='\n' || c=='\r') {
            if (overflow) { loading=false; puts("ERROR command too long\nEND"); }
            else if (len) {
                command[len]=0;
                if (!strcmp(command,"load-heartbeat")) {
                    memset(pages,0,sizeof pages);
                    loading=true;
                    puts("OK load\nEND");
                } else if (!strncmp(command,"page ",5)) {
                    if (stage_page(command+5)) puts("OK page\nEND");
                    else { loading=false; puts("ERROR invalid or duplicate page\nEND"); }
                } else if (!strcmp(command,"commit-heartbeat")) commit_image();
                else if (loading) { loading=false; puts("ERROR interrupted image transfer\nEND"); }
                else if (!strcmp(command,"id")) identify();
                else if (!strcmp(command,"led")) led_test();
                else if (!strcmp(command,"inspect")) inspect();
                else if (!strcmp(command,"test-blank-page")) selftest();
                else if (!strcmp(command,"help")) puts("jpic 05: id | led | inspect | test-blank-page | load-heartbeat | page | commit-heartbeat | help\nEND");
                else puts("ERROR unknown command\nEND");
            }
            len=0; overflow=false;
        } else if (len+1<sizeof command && !overflow) command[len++]=(char)c;
        else overflow=true;
    }
}

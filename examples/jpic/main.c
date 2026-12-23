/* JAC - Paul Duke - MIT. jpic, Pico 2 W ICSP development probe. */
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "status-led.h"
#include <stdio.h>
#include <string.h>
#include "icsp.h"
#include "pic16-profile.h"
#include "icsp-pic24.h"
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
#ifndef JPIC_PIC24_HALF_NS
#define JPIC_PIC24_HALF_NS 250
#endif
static uint32_t pic24_half_cycles;
void io_wait_pic24_half(void) { busy_wait_at_least_cycles(pic24_half_cycles); }

enum { PIC24_ACTIVITY_PIN=20 };
static bool pic24_activity;
uint64_t io_pic24_now_us(void) { return time_us_64(); }
void io_pic24_page_start(void) {
    pic24_activity=!pic24_activity;
    gpio_put(PIC24_ACTIVITY_PIN,pic24_activity); /* active high, no delay */
}
static led_status indicator;
static uint64_t now_ms(void) { return time_us_64()/1000u; }
static void led_apply(led_output out) {
    gpio_put(led_pins[0],!out.blue);
    gpio_put(led_pins[1],!out.red);
    /* Common anode: high means off. Wrap 255, level 256 is always high. */
    pwm_set_gpio_level(led_pins[2],256u-out.green);
}
static void led_refresh(void) {
    led_apply(led_status_sample(&indicator,now_ms()));
}
static void led_set(led_mode mode) {
    led_status_set(&indicator,mode,now_ms());
    led_refresh();
}
static void leds(unsigned mask) { /* manual LED test only */
    led_apply((led_output){(mask&1u)!=0,(mask&2u)!=0,(mask&4u)?256:0});
}
static void led_init(void) {
    for (unsigned i=0;i<3;++i) {
        gpio_init(led_pins[i]);
        gpio_put(led_pins[i],true);
        gpio_set_dir(led_pins[i],GPIO_OUT);
    }
    unsigned slice=pwm_gpio_to_slice_num(led_pins[2]);
    pwm_set_wrap(slice,255);
    pwm_set_clkdiv(slice,16.0f);
    pwm_set_gpio_level(led_pins[2],256);
    pwm_set_enabled(slice,true);
    gpio_set_function(led_pins[2],GPIO_FUNC_PWM);
    led_set(LED_IDLE);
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
    led_set(LED_IDLE);
    puts("END");
}
/* Meter-friendly board-only diagnostic. Remove target with power off.
 * No entry key or programming commands. Only one ICSP signal at a
 * time is actively driven; MCLR is never driven high. */
static bool pin_diagnostic_step(unsigned pin,const char *name,bool level) {
    sleep_ms(10);
    bool actual=io_get(pin);
    printf("%s expected=%u readback=%u; measure now (10 seconds)\n",
           name,(unsigned)level,(unsigned)actual);
    fflush(stdout);
    sleep_ms(10000);
    return actual==level;
}
static void pin_diagnostic(void) {
    led_set(LED_BUSY);
    io_dir(ICSP_CLK,false);
    io_dir(ICSP_DAT,false);
    io_dir(ICSP_MCLR,false);
    bool ok=pin_diagnostic_step(ICSP_MCLR,"MCLR released (Pico 20 / PIC 4)",true);
    io_put(ICSP_MCLR,false); io_dir(ICSP_MCLR,true);
    ok &= pin_diagnostic_step(ICSP_MCLR,"MCLR LOW (Pico 20 / PIC 4)",false);
    io_dir(ICSP_MCLR,false);
    io_put(ICSP_CLK,false); io_dir(ICSP_CLK,true);
    ok &= pin_diagnostic_step(ICSP_CLK,"ICSPCLK LOW (Pico 24 / PIC 18)",false);
    io_put(ICSP_CLK,true);
    ok &= pin_diagnostic_step(ICSP_CLK,"ICSPCLK HIGH (Pico 24 / PIC 18)",true);
    io_put(ICSP_CLK,false); io_dir(ICSP_CLK,false);
    io_put(ICSP_DAT,false); io_dir(ICSP_DAT,true);
    ok &= pin_diagnostic_step(ICSP_DAT,"ICSPDAT LOW (Pico 25 / PIC 19)",false);
    io_put(ICSP_DAT,true);
    ok &= pin_diagnostic_step(ICSP_DAT,"ICSPDAT HIGH (Pico 25 / PIC 19)",true);
    io_put(ICSP_DAT,false); io_dir(ICSP_DAT,false);
    io_dir(ICSP_MCLR,false);
    puts(ok?"OK pin diagnostic":"ERROR pin readback mismatch");
    led_set(ok?LED_SUCCESS:LED_ERROR);
    puts("END");
}
static void identify(void) {
    led_set(LED_BUSY);
    icsp_identity first=icsp_probe(), second=icsp_probe();
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.device,(unsigned)first.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.device,(unsigned)second.revision);
    if (first.device==PIC18F27Q43_ID && second.device==first.device &&
        first.revision==second.revision && first.revision!=0 && first.revision!=0xffffu) {
        puts("OK PIC18F27Q43");
        led_set(LED_SUCCESS);
    } else {
        puts("ERROR device not confirmed; check power, MCLR, ICSPCLK, ICSPDAT and LVP");
        led_set(LED_ERROR);
    }
    puts("END");
}
static void identify_pic16(void) {
    led_set(LED_BUSY);
    icsp_identity first=icsp_pic16_probe(), second=icsp_pic16_probe();
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.device,(unsigned)first.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.device,(unsigned)second.revision);
    if (icsp_pic16_confirm(first,second)) {
        puts("OK PIC16F18446");
        led_set(LED_SUCCESS);
    } else {
        puts("ERROR PIC16 device not confirmed; check VDD, MCLR, ICSPCLK, ICSPDAT and LVP");
        led_set(LED_ERROR);
    }
    puts("END");
}
static void inspect_pic16(void) {
    led_set(LED_BUSY);
    icsp_pic16_snapshot s;
    bool ok=icsp_pic16_inspect(&s);
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)s.id.device,(unsigned)s.id.revision);
    if (ok) {
        static const char *const names[]={"ERSIZ (words)","WLSIZ (latches)",
            "URSIZ (rows)","EESIZ (bytes)","PCNT (pins)"};
        for (unsigned i=0;i<PIC16_CONFIG_COUNT;++i)
            printf("CONFIG%u [0x%04X]=0x%04X\n",i+1,0x8007u+i,(unsigned)s.config[i]);
        printf("LVP=%s CP=%s\n",(s.config[3]&0x2000u)?"ON":"OFF",
            (s.config[4]&1u)?"OFF":"ON");
        for (unsigned i=0;i<DCI_COUNT;++i)
            printf("DCI %s=%u (0x%04X)\n",names[i],(unsigned)s.dci[i],(unsigned)s.dci[i]);
        for (unsigned i=0;i<SAMPLE_WORDS;++i)
            printf("FLASH[0x%04X]=0x%04X\n",i,(unsigned)s.flash[i]);
        printf("FLASH[0x3FFF]=0x%04X\n",(unsigned)s.last_word);
        puts("OK PIC16 inspection");
    } else puts("ERROR PIC16 device not confirmed");
    led_set(ok?LED_SUCCESS:LED_ERROR);
    puts("END");
}
static void identify_pic24(void) {
    led_set(LED_BUSY);
    icsp_identity first=icsp_pic24_probe(), second=icsp_pic24_probe();
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.device,(unsigned)first.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.device,(unsigned)second.revision);
    if (icsp_pic24_confirm(first,second)) {
        puts("OK PIC24FJ64GA002");
        led_set(LED_SUCCESS);
    } else {
        puts("ERROR PIC24 device not confirmed; check VDD, VCAP, MCLR, PGEC1 and PGED1");
        led_set(LED_ERROR);
    }
    puts("END");
}
static void inspect_pic24(void) {
    led_set(LED_BUSY);
    pic24_snapshot first,second;
    bool a=icsp_pic24_inspect(&first), b=icsp_pic24_inspect(&second);
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.id.device,(unsigned)first.id.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.id.device,(unsigned)second.id.revision);
    if (!a || !b || !icsp_pic24_same_snapshot(&first,&second)) {
        puts("ERROR PIC24 repeated inspection does not match or unknown target");
        led_set(LED_ERROR);
    } else {
        printf("CW1 [0x%06X]=0x%04X\n",(unsigned)PIC24_CW1,(unsigned)first.cw1);
        printf("CW2 [0x%06X]=0x%04X\n",(unsigned)PIC24_CW2,(unsigned)first.cw2);
        for (unsigned i=0;i<PIC24_SAMPLE_WORDS;++i)
            printf("FLASH[0x%06X]=0x%06lX\n",2u*i,(unsigned long)first.flash[i]);
        printf("FLASH[0x%06X]=0x%06lX\n",(unsigned)PIC24_LAST_CODE,(unsigned long)first.last_word);
        puts("OK PIC24 inspection");
        led_set(LED_SUCCESS);
    }
    puts("END");
}
static void inspect(void) {
    icsp_snapshot first={0},second={0};
    led_set(LED_BUSY); /* blue: busy */
    bool valid=icsp_inspect(&first);
    bool repeat=icsp_inspect(&second);
    printf("DEVICE_ID=0x%04X REVISION=0x%04X\n",(unsigned)first.id.device,(unsigned)first.id.revision);
    printf("RECHECK=0x%04X REVISION=0x%04X\n",(unsigned)second.id.device,(unsigned)second.id.revision);
    if (!valid || !repeat || !icsp_same_snapshot(&first,&second)) {
        puts("ERROR repeated inspection does not match");
        led_set(LED_ERROR);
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
            led_set(LED_SUCCESS);
        } else {
            puts("ERROR geometry or LVP does not match expected device");
            led_set(LED_ERROR);
        }
    }
    puts("END");
}
static void selftest(void) {
    puts("TEST final initially blank flash page 0x01FF00-0x01FFFF");
    led_set(LED_BUSY);
    icsp_test_result r=icsp_flash_selftest();
    switch (r.status) {
    case ICSP_TEST_OK:
        puts("WRITE 0x01FFFE=0xA55A VERIFIED");
        puts("ERASE 0x01FF00-0x01FFFF VERIFIED (128 words)");
        puts("CONFIGURATION and DCI unchanged");
        puts("OK flash selftest");
        led_set(LED_SUCCESS);
        break;
    case ICSP_TEST_TARGET:
        puts("ERROR requires confirmed PIC18F27Q43, factory config and geometry; no write");
        led_set(LED_ERROR); break;
    case ICSP_TEST_NOT_BLANK:
        printf("ERROR page not blank at 0x%06lX: 0x%04X; no write\n",(unsigned long)r.address,(unsigned)r.actual);
        led_set(LED_ERROR); break;
    case ICSP_TEST_WRITE_VERIFY:
        printf("ERROR write verification at 0x%06lX: 0x%04X; no erase attempted\n",(unsigned long)r.address,(unsigned)r.actual);
        led_set(LED_ERROR); break;
    case ICSP_TEST_ERASE_VERIFY:
        printf("ERROR erase verification at 0x%06lX: 0x%04X\n",(unsigned long)r.address,(unsigned)r.actual);
        led_set(LED_ERROR); break;
    default:
        puts("ERROR final device/configuration check failed");
        led_set(LED_ERROR); break;
    }
    puts("END");
}
static void selftest_pic16(void) {
    led_set(LED_BUSY);
    puts("TEST PIC16 initially blank final row 0x3FE0-0x3FFF");
    icsp_test_result r=icsp_pic16_flash_selftest();
    if (r.status==ICSP_TEST_OK) {
        puts("WRITE 0x3FE0=0x1555 AND 0x3FFF=0x2AAA; ROW VERIFIED");
        puts("ERASE 0x3FE0-0x3FFF VERIFIED (32 words)");
        puts("CONFIGURATION UNCHANGED");
        puts("OK PIC16 flash selftest");
    } else {
        static const char *const reason[]={"OK","target/config/geometry mismatch (no write)",
            "row not blank (no write)","write verification failed (no erase)",
            "erase verification failed","configuration changed"};
        printf("ERROR PIC16 %s; address=0x%04lX actual=0x%04X\n",
            reason[r.status],(unsigned long)r.address,(unsigned)r.actual);
    }
    led_set(r.status==ICSP_TEST_OK?LED_SUCCESS:LED_ERROR);
    puts("END");
}
static void selftest_pic24(void) {
    led_set(LED_BUSY);
    puts("TEST PIC24 initially blank page 0x00A400-0x00A7FE, 512 words");
    pic24_test_result r=icsp_pic24_flash_selftest();
    if (r.status==PIC24_TEST_OK) {
        puts("WRITE 0x00A400=0xA55AC3 AND PAGE VERIFIED");
        puts("ERASE 0x00A400-0x00A7FE VERIFIED (512 words)");
        puts("CONFIGURATION AND ID UNCHANGED");
        puts("OK PIC24 flash selftest");
        led_set(LED_SUCCESS);
    } else {
        static const char *const reason[]={
            "OK","target mismatch (no write)","configuration mismatch (no write)",
            "page not blank (no write)","row programming status (no erase)",
            "row verification (no erase)","page erase status","page erase verification","final ID/config"
        };
        printf("ERROR PIC24 %s; address=0x%06lX actual=0x%06lX NVMCON=0x%04X\n",
               reason[r.status],(unsigned long)r.address,(unsigned long)r.actual,(unsigned)r.nvmcon);
        led_set(LED_ERROR);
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
static uint32_t image24[PIC24_IMAGE_ROWS*PIC24_ROW_WORDS];
static bool rows24[PIC24_IMAGE_ROWS],loading24;
static bool stage_row24(const char *s) {
    uint32_t addr;
    if (!loading24 || strlen(s)!=6+1+6*PIC24_ROW_WORDS || s[6]!=' ' ||
        !parse_hex(s,6,&addr) || (addr&127u) || addr>=PIC24_IMAGE_ROWS*128u) return false;
    unsigned row=addr/128u;
    if (rows24[row]) return false;
    for (unsigned i=0;i<PIC24_ROW_WORDS;++i)
        if (!parse_hex(s+7+i*6,6,&image24[row*PIC24_ROW_WORDS+i])) return false;
    rows24[row]=true;
    return true;
}
static void commit24(bool erase) {
    loading24=false;
    led_set(LED_BUSY);
    pic24_activity=false;
    gpio_put(PIC24_ACTIVITY_PIN,false);
    if (erase) puts("ERASING PIC24 USER FLASH ONLY; calibration space preserved");
    pic24_image_result r=erase?icsp_pic24_replace_image(image24,rows24):icsp_pic24_write_image(image24,rows24);
    gpio_put(PIC24_ACTIVITY_PIN,false);
    if (r.status==PIC24_IMAGE_OK) {
        printf("ROWS WRITTEN=%u\n",r.rows_written);
        printf("ERASE=%lu us | ROW NVM TOTAL=%lu us | ROW VERIFY=%lu us\n",
               (unsigned long)r.erase_us,(unsigned long)r.row_nvm_us,(unsigned long)r.verify_us);
        puts("PIC24 FLASH AND CONFIG VERIFIED\nOK PIC24 image");
        led_set(LED_SUCCESS);
    } else {
        printf("ERROR PIC24 image status=%u address=0x%06lX actual=0x%06lX NVMCON=0x%04X\n",
               (unsigned)r.status,(unsigned long)r.address,(unsigned long)r.actual,(unsigned)r.nvmcon);
        led_set(LED_ERROR);
    }
    puts("END");
}
static bool rows16[PIC16_ROWS],loading16;
static unsigned expected16,staged16;
static bool stage_row16(const char *s) {
    uint32_t addr;
    if (!loading16 || strlen(s)!=4+1+4*PIC16_ROW_WORDS || s[4]!=' ' ||
        !parse_hex(s,4,&addr) || (addr&31u) || addr>=PIC16_WORDS) return false;
    unsigned row=addr/PIC16_ROW_WORDS;
    if (rows16[row] || staged16>=expected16) return false;
    for (unsigned i=0;i<PIC16_ROW_WORDS;++i) {
        uint32_t value;
        if (!parse_hex(s+5+i*4,4,&value) || value>0x3fff) return false;
        image[addr+i]=(uint16_t)value;
    }
    rows16[row]=true; ++staged16;
    return true;
}
static void commit16(bool erase) {
    loading16=false;
    if (staged16!=expected16) { led_set(LED_ERROR); puts("ERROR incomplete PIC16 image\nEND"); return; }
    led_set(LED_BUSY);
    if (erase) puts("ERASING PIC16 PFM ONLY; verifying written rows");
    icsp_image_result r=icsp_pic16_write_image(image,rows16,erase);
    if (r.status==IMAGE_OK) {
        printf("WORDS WRITTEN=%u\n",r.words_written);
        puts("PIC16 FLASH AND CONFIG VERIFIED\nOK PIC16 image");
    } else printf("ERROR PIC16 image status=%u address=0x%04lX actual=0x%04X expected=0x%04X\n",
        (unsigned)r.status,(unsigned long)r.address,(unsigned)r.actual,(unsigned)r.expected);
    led_set(r.status==IMAGE_OK?LED_SUCCESS:LED_ERROR);
    puts("END");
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
static void commit_image(bool erase,bool full) {
    if (!loading) { led_set(LED_ERROR); puts("ERROR no staged image\nEND"); return; }
    loading=false;
    led_set(LED_BUSY);
    if (erase) puts(full?"ERASING PFM ONLY; verifying all 128 KiB (please wait)":"ERASING PFM ONLY; single final image-page verification");
    icsp_image_result r=erase?icsp_replace_image(image,pages,full):icsp_write_image(image,pages);
    if (r.status==IMAGE_OK) {
        if (erase) puts(full?"PFM ERASED AND FULL IMAGE VERIFIED; CONFIG UNCHANGED":"PFM ERASED AND IMAGE PAGES VERIFIED; CONFIG UNCHANGED");
        printf("WORDS WRITTEN=%u\n",r.words_written);
        puts("FLASH AND CONFIG VERIFIED\nOK image");
        led_set(LED_SUCCESS);
    } else {
        printf("ERROR image status=%u address=0x%06lX actual=0x%04X expected=0x%04X\n",
               (unsigned)r.status,(unsigned long)r.address,(unsigned)r.actual,(unsigned)r.expected);
        led_set(LED_ERROR);
    }
    puts("END");
}
int main(void) {
    icsp_init();
    /* Round up for arbitrary configured clk_sys and allow two-cycle guard.
       At nominal 150 MHz, 250 ns = 38 cycles, plus guard. */
    pic24_half_cycles=(uint32_t)(((uint64_t)clock_get_hz(clk_sys)*JPIC_PIC24_HALF_NS+999999999u)/1000000000u)+2u;
    gpio_init(PIC24_ACTIVITY_PIN);
    gpio_put(PIC24_ACTIVITY_PIN,false);
    gpio_set_dir(PIC24_ACTIVITY_PIN,GPIO_OUT);
    led_init();
    stdio_init_all();
    char command[540];
    unsigned len=0;
    bool overflow=false;
    for (;;) {
        led_refresh();
        int c=getchar_timeout_us(10000);
        if (c<0) continue;
        if (c=='\n' || c=='\r') {
            if (overflow) { loading=false; loading24=false; loading16=false; led_set(LED_ERROR); puts("ERROR command too long\nEND"); }
            else if (len) {
                command[len]=0;
                if (loading16) {
                    if (!strncmp(command,"row16 ",6) && stage_row16(command+6))
                        puts("OK row16\nEND");
                    else if (!strcmp(command,"commit16")) commit16(false);
                    else if (!strcmp(command,"commit16-erase")) commit16(true);
                    else { loading16=false; led_set(LED_ERROR); puts("ERROR invalid or interrupted PIC16 row transfer\nEND"); }
                } else if (!strncmp(command,"load-pic16 ",11) && !loading && !loading24) {
                    uint32_t n;
                    if (strlen(command)!=15 || !parse_hex(command+11,4,&n) || !n || n>PIC16_ROWS) {
                        led_set(LED_ERROR); puts("ERROR invalid PIC16 row count\nEND");
                    } else {
                        memset(rows16,0,sizeof rows16);
                        expected16=n; staged16=0;
                        loading16=true; led_set(LED_BUSY);
                        puts("OK load-pic16\nEND");
                    }
                } else if (loading24) {
                    if (!strncmp(command,"row24 ",6) && stage_row24(command+6))
                        puts("OK row24\nEND");
                    else if (!strcmp(command,"commit24")) commit24(false);
                    else if (!strcmp(command,"commit24-erase")) commit24(true);
                    else {
                        loading24=false; led_set(LED_ERROR);
                        puts("ERROR invalid, duplicate or interrupted PIC24 row transfer\nEND");
                    }
                } else if (!strcmp(command,"load-pic24") && !loading) {
                    memset(rows24,0,sizeof rows24);
                    loading24=true; led_set(LED_BUSY);
                    puts("OK load-pic24\nEND");
                } else if (!strcmp(command,"load-heartbeat")) {
                    memset(pages,0,sizeof pages);
                    loading=true;
                    led_set(LED_BUSY);
                    puts("OK load\nEND");
                } else if (!strncmp(command,"page ",5)) {
                    if (stage_page(command+5)) puts("OK page\nEND");
                    else { loading=false; led_set(LED_ERROR); puts("ERROR invalid or duplicate page\nEND"); }
                } else if (!strcmp(command,"commit-heartbeat")) commit_image(false,false);
                else if (!strcmp(command,"commit-erase-pfm")) commit_image(true,true);
                else if (!strcmp(command,"commit-erase-pages")) commit_image(true,false);
                else if (loading) { loading=false; led_set(LED_ERROR); puts("ERROR interrupted image transfer\nEND"); }
                else if (!strcmp(command,"id")) identify();
                else if (!strcmp(command,"id-pic24")) identify_pic24();
                else if (!strcmp(command,"id-pic16")) identify_pic16();
                else if (!strcmp(command,"inspect-pic16")) inspect_pic16();
                else if (!strcmp(command,"inspect-pic24")) inspect_pic24();
                else if (!strcmp(command,"led")) led_test();
                else if (!strcmp(command,"pins")) pin_diagnostic();
                else if (!strcmp(command,"inspect")) inspect();
                else if (!strcmp(command,"test-blank-page")) selftest();
                else if (!strcmp(command,"test-pic16-blank-row")) selftest_pic16();
                else if (!strcmp(command,"test-pic24-blank-page")) selftest_pic24();
                else if (!strcmp(command,"help")) puts("jpic 26: id | id-pic16 | inspect-pic16 | test-pic16-blank-row | load-pic16 | row16 | commit16 | commit16-erase | id-pic24 | inspect-pic24 | test-pic24-blank-page | load-pic24 | row24 | commit24 | commit24-erase | led | pins | inspect | test-blank-page | load-heartbeat | page | commit-heartbeat | commit-erase-pfm | commit-erase-pages | help\nEND");
                else { led_set(LED_ERROR); puts("ERROR unknown command\nEND"); }
            }
            len=0; overflow=false;
        } else if (len+1<sizeof command && !overflow) command[len++]=(char)c;
        else overflow=true;
    }
}

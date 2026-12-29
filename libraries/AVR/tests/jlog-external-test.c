/* Exercise production main, real TWI ISR, modeled RTC and 24LC256. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <util/twi.h>
#include "jac-client-keywords.h"
#define main firmware_main
#include "../examples/jlog-avr/main.c"
#undef main
#define W(k) JAC_WIRE_WORD(k)
unsigned mock_eeprom_writes;
volatile uint8_t TCCR0A,TCCR0B,TCNT0,OCR0A,TIFR0,TIMSK0;
volatile uint8_t TWBR,TWSR,TWCR,TWDR;
volatile uint8_t DDRB,PORTB,SPCR,SPSR,SPDR;
volatile uint8_t DDRD,PORTD,PIND=0xFF,TCCR1A,TCCR1B;
volatile uint16_t OCR1A;
void TWI_vect(void);
static uint8_t chip[32768], rtc[16]={0x33,0x22,0x11,7,0x20,0x12,0x26};
static unsigned rtc_reads, external_reads, external_writes;
static char tx[131072]; static size_t used;
static bool missing;
void jac_uart_init(void) {}
int jac_write(uint8_t ch) { assert(used+1<sizeof tx); tx[used++]=(char)ch; tx[used]=0; return 0; }
int jac_read(void) { return -1; }
static void event(uint8_t status,uint8_t byte) { TWSR=status; TWDR=byte; TWI_vect(); }
static void receive(uint8_t addr,const uint8_t *data,uint16_t n)
{
    assert(TWCR&_BV(TWSTA)); event(TW_REP_START,0); assert(TWDR==(uint8_t)(addr|1));
    event(TW_MR_SLA_ACK,0);
    for (uint16_t i=0;i<n;++i) {
        assert(!!(TWCR&_BV(TWEA))==(i+1<n));
        event(i+1<n?TW_MR_DATA_ACK:TW_MR_DATA_NACK,data[i]);
    }
}
static void service_bus(void)
{
    if (!(TWCR&_BV(TWSTA))) return;
    event(TW_START,0);
    if (phase==BUS_RTC) {
        assert(TWDR==0xD0); event(TW_MT_SLA_ACK,0); assert(TWDR==0);
        event(TW_MT_DATA_ACK,0); receive(0xD0,rtc,16); ++rtc_reads;
    } else {
        assert(phase==BUS_EXTERNAL && TWDR==0xA0);
        if (missing) event(TW_MT_SLA_NACK,0);
        else {
            event(TW_MT_SLA_ACK,0); uint16_t a=(uint16_t)TWDR<<8;
            event(TW_MT_DATA_ACK,0); a|=TWDR; event(TW_MT_DATA_ACK,0);
            if (TWCR&_BV(TWSTA)) {
                unsigned n=ext.state==EXT_SCAN||ext.state==EXT_ERASE_CHECK?64:
                    ext.state==EXT_HEADER||ext.state==EXT_MARK_CHECK||ext.state==EXT_FORMAT_CHECK?4:8;
                assert((uint32_t)a+n<=sizeof chip); receive(0xA0,chip+a,n); ++external_reads;
            } else {
                unsigned n=ext.state==EXT_ERASE?64:ext.state==EXT_APPEND?8:4;
                assert((uint32_t)a+n<=sizeof chip && a/64==(a+n-1)/64);
                for (unsigned i=0;i<n;++i) { chip[a+i]=TWDR; event(TW_MT_DATA_ACK,0); }
                ++external_writes;
            }
        }
    }
    assert(TWCR&_BV(TWSTO)); TWCR&=(uint8_t)~_BV(TWSTO);
}
static void tick(void)
{
    ++ticks; SPSR|=_BV(SPIF); loop(); service_bus();
}
static void run(uint8_t state)
{
    for (unsigned i=0;i<20000 && ext.state!=state;++i) tick();
    assert(ext.state==state);
}
static void action(uint16_t id) { jac_receive(JAC_ACTION,id,JAC_END,NULL); }
int main(void)
{
    memset(&ee_storage,0xFF,sizeof ee_storage); memset(chip,0xFF,sizeof chip);
    setup(); run(EXT_READY);
    assert(ext.count==0 && rtc_reads>2 && external_writes==513 && calendar_ok);
    ready=true; page=PAGE_CLOCK; paint_pending=false;
    action(ID_RECORD_EVENT);
    for (unsigned i=0;i<1000 && log_state!=LOG_OK;++i) tick();
    assert(log_state==LOG_OK && log_count==1 && !mock_eeprom_writes);
    rtc[0]=0x35;
    /* A short physical tap is accepted in production with the 24LC256. */
    PIND&=(uint8_t)~_BV(PD2);
    for (unsigned i=0;i<10;++i) tick(); /* first sample + 9 ms */
    assert(log_count==1 && log_state==LOG_OK);
    tick(); /* ten ms since the falling edge */
    assert(log_state!=LOG_OK && !button_armed);
    PIND|=_BV(PD2);
    for (unsigned i=0;i<100;++i) tick(); /* first sample + 99 ms */
    assert(!button_armed);
    tick();
    assert(button_armed);
    for (unsigned i=0;i<500;++i) tick();
    assert(log_count==2 && log_state==LOG_OK);
    /* Re-scan external memory and preserve AVR settings. */
    ext_init(&ext); run(EXT_READY); assert(log_count==2);
    /* Navigation is highlighted for each page, no repaint on current tab. */
    for (uint16_t id=ID_CLOCK;id<=ID_DIAG;++id) {
        page=(uint8_t)(id-ID_CLOCK); paint_pending=false; used=0; tx[0]=0;
        paint();
        char expected[128];
        const char *names[]={"Clock","Settings","Activity Log","Diagnostics"};
        snprintf(expected,sizeof expected,"\"ID\":\"%u\",\"" W(TEXT) "\":\"%s\"",(unsigned)id,names[id-ID_CLOCK]);
        char *nav=strstr(tx,expected); assert(nav);
        char *bg=strstr(nav,"\"" W(BGCOLOR) "\":\"2459A6\"");
        assert(bg && bg<strchr(nav,'\n'));
        char *fg=strstr(bg,"\"" W(FGCOLOR) "\":\"FFFFFF\"");
        assert(fg && fg<strchr(nav,'\n'));
        assert(!strstr(bg+1,"\"" W(BGCOLOR) "\":\"2459A6\""));
        used=0; tx[0]=0; action(id);
        assert(!paint_pending && !used);
    }
    page=PAGE_LOG; paint(); action(ID_UPLOAD);
    for (unsigned i=0;i<2000 && upload_state==UPLOAD_ACTIVE;++i) tick();
    assert(upload_state==UPLOAD_SENT && upload_count==2);
    assert(strstr(tx,"2026-12-20 11:22:33, 00:00:00") && strstr(tx,"2026-12-20 11:22:35, 00:00:02"));
    action(ID_CLEAR); assert(page==PAGE_CONFIRM);
    unsigned before_clear=external_writes;
    used=0; tx[0]=0; action(ID_CONFIRM);
    /* Busy is transmitted before the first erase transaction. */
    for (unsigned i=0;i<100 && !strstr(tx,"Erasing memory...");++i) tick();
    assert(strstr(tx,"Erasing memory...") && ext.state!=EXT_READY);
    assert(external_writes-before_clear<=1); /* only journal write may have started */
    run(EXT_READY); tick();
    assert(external_writes-before_clear==3); /* two header writes, one data page */
    assert(strstr(tx,"Log cleared") && strstr(tx,"\"ID\":\"25\""));
    assert(log_count==0 && log_state==LOG_CLEARED && !mock_eeprom_writes);
    log_feedback_service(led_started+4999u); assert(log_state==LOG_CLEARED);
    log_feedback_service(led_started+5000u); update();
    assert(log_state==LOG_IDLE && strstr(tx,"\"ID\":\"25\",\"" W(TEXT) "\":\"\""));
    /* Invalid RTC shows alternating dash/blank and won't log. */
    rtc[15]=0x80;
    bool dashes=false, blank=false;
    for (unsigned i=0;i<3500;++i) {
        tick();
        if (frame_valid && oscillator_stop) {
            if (!memcmp(last_frame+1,"----",4)) dashes=true;
            if (!memcmp(last_frame+1,"xxxx",4)) blank=true;
        }
    }
    assert(dashes && blank);
    action(ID_RECORD_EVENT);
    for (unsigned i=0;i<500;++i) tick();
    assert(log_state==LOG_BAD_TIME && !log_count);
    /* Missing EEPROM does not stop RTC polling. */
    missing=true; ext_init(&ext); run(EXT_ERROR);
    unsigned before=rtc_reads;
    for (unsigned i=0;i<2200;++i) tick();
    assert(rtc_reads>before && ext.state==EXT_ERROR);
    printf("production jlog: shared TWI, fresh format, RTC service, buttons, upload, fast clear + feedback, navigation, dashes, missing EEPROM passed\n");
}

/* JAC - Paul Duke - MIT. Verify exact bit stream and pin turnaround. */
#include "icsp.h"
#include <assert.h>
#include <stdio.h>
static bool dir[32],val[32];
static unsigned phase,bit_count,read_count;
static uint32_t sent;
static bool full,wrong_id;
static uint16_t answer(void) {
    if (read_count==0) return wrong_id?0x74a0:PIC18F27Q43_ID;
    if (read_count==1) return 0xa043;
    assert(full && !wrong_id);
    unsigned i=read_count-2;
    if (i<CONFIG_COUNT) return 0x5500u|(0xf0u+i); /* pad ignored */
    i-=CONFIG_COUNT;
    static const uint16_t dci[]={128,0,512,1024,28};
    if (i<DCI_COUNT) return dci[i];
    i-=DCI_COUNT;
    if (i<SAMPLE_WORDS) return (uint16_t)(0xab00u+i);
    assert(i==SAMPLE_WORDS);
    return 0xffffu;
}
static uint32_t address(void) {
    if (read_count==0) return 0x3ffffe;
    if (read_count==1) return 0x3ffffc;
    unsigned i=read_count-2;
    if (i<CONFIG_COUNT) return 0x300000u+i;
    i-=CONFIG_COUNT;
    if (i<DCI_COUNT) return 0x3c0000u+2u*i;
    i-=DCI_COUNT;
    if (i<SAMPLE_WORDS) return 2u*i;
    assert(i==SAMPLE_WORDS);
    return 0x1fffe;
}
void io_program_progress(void) { assert(0); }
void io_init(unsigned pin) { dir[pin]=false; val[pin]=false; }
void io_dir(unsigned pin,bool out) {
    if (pin==ICSP_MCLR && !out) assert(!dir[ICSP_CLK] && !dir[ICSP_DAT]);
    if ((pin==ICSP_CLK || pin==ICSP_DAT) && out) assert(dir[ICSP_MCLR] && !val[ICSP_MCLR]);
    dir[pin]=out;
}
void io_put(unsigned pin,bool value) {
    if (pin==ICSP_CLK && val[pin] && !value) {
        assert(dir[ICSP_CLK] && dir[ICSP_MCLR] && !val[ICSP_MCLR]);
        static const unsigned widths[]={32,8,24,8,24};
        assert(phase<5);
        assert(dir[ICSP_DAT]==(phase!=4));
        if (phase!=4) sent=(sent<<1)|val[ICSP_DAT];
        if (++bit_count==widths[phase]) {
            if (phase==0) assert(sent==0x4d434850);
            if (phase==1) assert(sent==0x80);
            if (phase==2) assert(sent==(address()<<1));
            if (phase==3) assert(sent==0xfc);
            if (phase==4) { ++read_count; phase=1; }
            else ++phase;
            sent=0; bit_count=0;
        }
    }
    val[pin]=value;
}
bool io_get(unsigned pin) {
    assert(pin==ICSP_DAT && !dir[pin] && val[ICSP_CLK] && phase==4);
    uint32_t incoming=(uint32_t)answer()<<1;
    return (incoming>>(23-bit_count))&1u;
}
void io_wait_us(uint32_t us) { assert(us>=1); }
static void begin(bool inspect,bool wrong) {
    phase=bit_count=read_count=sent=0;
    full=inspect; wrong_id=wrong;
}
static void end(unsigned count) {
    assert(read_count==count && phase==1 && bit_count==0);
    assert(!dir[ICSP_CLK] && !dir[ICSP_DAT] && !dir[ICSP_MCLR]);
}
int main(void) {
    icsp_init();
    for (unsigned i=0;i<2;++i) {
        begin(false,false);
        icsp_identity result=icsp_probe();
        assert(result.device==PIC18F27Q43_ID && result.revision==0xa043);
        end(2);
    }
    icsp_snapshot a={0},b={0};
    begin(true,false);
    assert(icsp_inspect(&a));
    end(2+CONFIG_COUNT+DCI_COUNT+SAMPLE_WORDS+1);
    assert(a.config[0]==0xf0 && a.config[9]==0xf9 && a.flash[15]==0xab0f && a.last_word==0xffff);
    assert(icsp_geometry_ok(&a));
    begin(true,false);
    assert(icsp_inspect(&b));
    end(2+CONFIG_COUNT+DCI_COUNT+SAMPLE_WORDS+1);
    assert(icsp_same_snapshot(&a,&b));
    ++b.config[2]; assert(!icsp_same_snapshot(&a,&b)); --b.config[2];
    ++b.dci[2]; assert(!icsp_geometry_ok(&b)); assert(!icsp_same_snapshot(&a,&b));
    begin(true,true);
    assert(!icsp_inspect(&b));
    end(2);
    puts("jpic: verified exact read-only command stream, ID, configuration, DCI, flash, repeat checks and unknown device gate");
}

/* JAC - Paul Duke - MIT. Verify PIC24 read-only wire protocol. */
#include "icsp-pic24.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool pin[32], output[32];
static unsigned char expected[8192];
static unsigned length, pos, reads, sessions;
static uint64_t clock_us, last_key_clock, mclr_up;
static unsigned clocks;
static uint16_t response[31]={0x0447,0x0042};
static unsigned reply_words=2;
static void bits(uint32_t value,unsigned n,bool msb) {
    for (unsigned i=0;i<n;i++)
        expected[length++]=(unsigned char)((value>>(msb?n-i-1:i))&1u);
}
static void instruction(uint32_t w) { bits(0,4,false); bits(w,24,false); }
static void get_visi(void) {
    bits(1,4,false);
    for (unsigned i=0;i<24;i++) expected[length++]=2; /* host Hi-Z */
    instruction(0);
}
static void read_sequence(void) {
    instruction(0xba0bb6); instruction(0); instruction(0); get_visi();
}
static void branch(void) { instruction(0x040200); instruction(0); }
static void address(uint32_t a) {
    instruction(0x200000u | ((a>>16)<<4)); instruction(0x880190);
    instruction(0x200006u | ((a&0xffffu)<<4)); instruction(0x207847); instruction(0);
}
static void pair(void) {
    instruction(0xba0b96); instruction(0); instruction(0); get_visi();
    instruction(0xbadbb6); instruction(0); instruction(0);
    instruction(0xbad3d6); instruction(0); instruction(0); get_visi();
    read_sequence(); branch();
}
static void make_expected(void) {
    length=0;
    bits(0x4d434851,32,true); bits(0,5,false);
    instruction(0); instruction(0x040200); instruction(0);
    instruction(0x200ff0); instruction(0x880190);
    instruction(0x200006); instruction(0x207847); instruction(0);
    read_sequence(); read_sequence();
    instruction(0x040200); instruction(0);
}
void io_init(unsigned p) { pin[p]=output[p]=false; }
void io_dir(unsigned p,bool o) {
    if (p==ICSP_MCLR) {
        assert(!pin[p]); /* open drain only */
        if (!o && output[p] && clocks==32) {
            assert(clock_us-last_key_clock>=1000);
            mclr_up=clock_us;
        }
    }
    output[p]=o;
}
void io_put(unsigned p,bool v) {
    if (p==ICSP_CLK && v && !pin[p]) {
        assert(output[p] && pos<length);
        assert(expected[pos]==(output[ICSP_DAT]?(unsigned char)pin[ICSP_DAT]:2));
        if (clocks<32) assert(output[ICSP_MCLR]);
        else {
            assert(!output[ICSP_MCLR]);
            assert(clock_us-mclr_up>=25000);
        }
        ++clocks; ++pos;
    }
    if (p==ICSP_CLK && !v && pin[p] && clocks==32) last_key_clock=clock_us;
    pin[p]=v;
}
bool io_get(unsigned p) {
    assert(p==ICSP_DAT && !output[p] && pin[ICSP_CLK]);
    assert(reads<reply_words*16);
    unsigned bit=reads++;
    return ((response[bit/16]>>(bit%16))&1u)!=0;
}
void io_wait_us(uint32_t us) { clock_us+=us; }
static icsp_identity trial(void) {
    memset(pin,0,sizeof pin); memset(output,0,sizeof output);
    clocks=pos=reads=0;
    icsp_identity id=icsp_pic24_probe();
    assert(pos==length && reads==32);
    assert(!output[ICSP_CLK] && !output[ICSP_DAT] && !output[ICSP_MCLR]);
    assert(id.device==response[0] && id.revision==response[1]);
    ++sessions;
    return id;
}
static pic24_snapshot inspect_trial(bool valid) {
    memset(pin,0,sizeof pin); memset(output,0,sizeof output);
    clocks=pos=reads=0;
    pic24_snapshot s;
    assert(icsp_pic24_inspect(&s)==valid);
    assert(pos==length && reads==reply_words*16);
    assert(!output[ICSP_CLK] && !output[ICSP_DAT] && !output[ICSP_MCLR]);
    return s;
}
static void inspection_test(void) {
    make_expected();
    response[0]=0x0447; response[1]=0x3046;
    address(0xabfc); read_sequence(); read_sequence(); branch();
    address(0);
    for (unsigned i=0;i<8;++i) pair();
    address(0xabf8); pair();
    reply_words=31;
    response[2]=0x1234; response[3]=0x5678;
    for (unsigned i=0;i<9;++i) {
        response[4+3*i]=0x1234+i;
        response[5+3*i]=0xabcd+i;
        response[6+3*i]=0x5678+i;
    }
    pic24_snapshot a=inspect_trial(true), b=inspect_trial(true);
    assert(a.id.device==0x0447 && a.id.revision==0x3046);
    assert(a.cw1==0x5678 && a.cw2==0x1234);
    for (unsigned i=0;i<8;++i) {
        assert(a.flash[2*i]==((0xcdu+i)<<16)+(0x1234u+i));
        assert(a.flash[2*i+1]==0xab0000u+0x5678u+i);
    }
    assert(a.last_word==0xab5680);
    assert(icsp_pic24_same_snapshot(&a,&b));
    b.flash[15]^=0x10000; assert(!icsp_pic24_same_snapshot(&a,&b));
    b=a; b.cw1^=1; assert(!icsp_pic24_same_snapshot(&a,&b));
    b=a; b.last_word^=1; assert(!icsp_pic24_same_snapshot(&a,&b));
    b=a; b.id.revision^=1; assert(!icsp_pic24_same_snapshot(&a,&b));
    /* Unrecognized part must exit after ID, before reading flash/config. */
    make_expected(); reply_words=2; response[0]=0x0448;
    b=inspect_trial(false);
    assert(b.id.device==0x0448 && b.cw1==0 && b.last_word==0);
    puts("jpic PIC24: config addresses, 24-bit packing, final code word, mismatch and unknown part gates passed");
}
int main(void) {
    make_expected();
    icsp_identity a=trial(),b=trial();
    assert(icsp_pic24_confirm(a,b));
    response[1]=0; /* valid revision bitfield can be zero */
    icsp_identity c=trial();
    assert(!icsp_pic24_confirm(a,c) && icsp_pic24_confirm(c,c));
    response[0]=0; c=trial(); assert(!icsp_pic24_confirm(c,c));
    response[0]=0xffff; response[1]=0xffff; c=trial(); assert(!icsp_pic24_confirm(c,c));
    response[0]=0x0447; c=trial(); assert(!icsp_pic24_confirm(c,c));
    printf("jpic PIC24: %u read-only sessions, exact bit stream, MCLR timings, direction, ID gates passed\n",sessions);
    inspection_test();
}

/* The mock checks the exact wire stream independently of clock speed. */
void io_wait_pic24_half(void) { io_wait_us(2); }

uint64_t io_pic24_now_us(void) { return 0; }
void io_program_progress(void) { assert(0); }

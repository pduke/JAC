/* JAC - Paul Duke - MIT. Exact expected ICSP command streams for selftest. */
#include "icsp-pic24.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char stream[500000];
static uint16_t data[3000];
static unsigned len,pos,nread,nreply;
static bool pin[32],out[32];
static void bits(uint32_t v,unsigned n,bool msb) {
    for(unsigned i=0;i<n;i++) {
        assert(len<sizeof stream);
        stream[len++]=(unsigned char)((v>>(msb?n-1-i:i))&1u);
    }
}
static void six(uint32_t v) {bits(0,4,false);bits(v,24,false);}
static void nop(void) {six(0);}
static void branch(void) {six(0x040200);nop();}
static void visi(uint16_t reply) {
    bits(1,4,false);
    for(unsigned i=0;i<24;i++) stream[len++]=2;
    assert(nreply<sizeof data/sizeof data[0]);
    data[nreply++]=reply;
    nop();
}
static void low(uint16_t v) {six(0xba0bb6);nop();nop();visi(v);}
static void addr(uint16_t a) {six(0x200000);six(0x880190);six(0x200006u|((uint32_t)a<<4));six(0x207847);nop();}
static void session(void) {bits(0x4d434851,32,true);bits(0,5,false);nop();branch();}
static void id(uint16_t part,uint16_t rev) {
    session();
    six(0x200ff0);six(0x880190);six(0x200006);six(0x207847);nop();
    low(part);low(rev);branch();
}
static void config(uint16_t cw2,uint16_t cw1) {addr(0xabfc);low(cw2);low(cw1);branch();}
static void pair(uint32_t a,uint32_t b) {
    six(0xba0b96);nop();nop();visi((uint16_t)a);
    six(0xbadbb6);nop();nop();six(0xbad3d6);nop();nop();
    visi((uint16_t)((a>>16)|((b>>16)<<8)));
    low((uint16_t)b);branch();
}
static void page(bool pattern,bool fail) {
    addr(0xa400);
    for(unsigned i=0;i<512;i+=2) {
        pair(!i?(fail?0x123456:pattern?0xa55ac3:0xffffff):0xffffff,0xffffff);
        if(fail) break;
    }
}
static void nvm(uint32_t mode) {six(0x20000a|(mode<<4));six(0x883b0a);}
static unsigned busy_then_ready;
static void finish(uint16_t reply) {
    six(0xa8e761);nop();nop();
    unsigned count=(reply&0x8000u)?201:1+busy_then_ready;
    for(unsigned i=0;i<count;i++) {
        branch();six(0x803b02);six(0x883c22);nop();visi(i<busy_then_ready?(reply|0x8000u):reply);
    }
    if(!(reply&0x8000u)) {branch();nvm(0);branch();}
    busy_then_ready=0;
}
static void write_row(uint16_t status) {
    nvm(0x4001);six(0x200000);six(0x880190);six(0x2a4007);
    for(unsigned i=0;i<16;i++) {
        six(i?0x2ffff0:0x25ac30);
        six(i?0x2ffff1:0x2ffa51);
        for(unsigned j=2;j<6;j++) six(0x2ffff0u|j);
        six(0xeb0300);nop();
        for(unsigned j=0;j<2;j++) {
            six(0xbb0bb6);nop();nop();six(0xbbdbb6);nop();nop();
            six(0xbbebb6);nop();nop();six(0xbb1bb6);nop();nop();
        }
    }
    finish(status);
}
static void erase(uint16_t status) {
    nvm(0x4042);six(0x200000);six(0x880190);
    six(0x2a4000);six(0xbb0800);nop();nop();
    finish(status);
}
void io_init(unsigned p) {pin[p]=out[p]=false;}
void io_dir(unsigned p,bool o) {if(p==ICSP_MCLR) assert(!pin[p]);out[p]=o;}
void io_put(unsigned p,bool v) {
    if(p==ICSP_CLK && v && !pin[p]) {
        assert(out[p] && pos<len);
        assert(stream[pos]==(out[ICSP_DAT]?(unsigned char)pin[ICSP_DAT]:2));
        ++pos;
    }
    pin[p]=v;
}
bool io_get(unsigned p) {
    assert(p==ICSP_DAT && !out[p] && nread<nreply*16);
    unsigned b=nread++;
    return ((data[b/16]>>(b%16))&1u)!=0;
}
static unsigned starts,progress;
static uint64_t mock_us;
void io_wait_us(uint32_t us) {
    if(us==1) ++starts;
    if(us!=2) mock_us+=us; /* ignore serial clock waits in deadline fixture */
}
uint64_t io_pic24_now_us(void) { return mock_us; }
void io_program_progress(void) { ++progress; }
static void start(void) {
    memset(pin,0,sizeof pin);memset(out,0,sizeof out);
    len=pos=nread=nreply=starts=progress=0;mock_us=0;
}
static pic24_test_result run(pic24_test_status expected,unsigned writes,unsigned erases) {
    pic24_test_result r=icsp_pic24_flash_selftest();
    assert(r.status==expected && pos==len && nread==nreply*16);
    assert(!out[ICSP_MCLR] && !out[ICSP_DAT] && !out[ICSP_CLK]);
    assert(starts==writes+erases && progress==0);
    return r;
}
static void good_id(void) {id(0x0447,0x3046);}
static void preflight(void) {good_id();good_id();config(0xffff,0x7fff);}
static uint32_t image[PIC24_IMAGE_ROWS*PIC24_ROW_WORDS];
static bool rows[PIC24_IMAGE_ROWS];
static void image_row(unsigned address,bool blank,bool wrong) {
    addr((uint16_t)address);
    for(unsigned i=0;i<64;i+=2)
        pair(i||blank?0xffffff:wrong?0x123455:0x123456,
             i||blank?0xffffff:0x876543);
}
static void program_image_row(unsigned address) {
    nvm(0x4001);six(0x200000);six(0x880190);six(0x200007u|(address<<4));
    for(unsigned i=0;i<16;i++) {
        six(i?0x2ffff0:0x234560);
        six(i?0x2ffff1:0x287121);
        six(i?0x2ffff2:0x265432);
        for(unsigned j=3;j<6;j++) six(0x2ffff0u|j);
        six(0xeb0300);nop();
        for(unsigned j=0;j<2;j++) {
            six(0xbb0bb6);nop();nop();six(0xbbdbb6);nop();nop();
            six(0xbbebb6);nop();nop();six(0xbb1bb6);nop();nop();
        }
    }
    finish(0x4001);
}
static void write_config_word(unsigned address,unsigned value) {
    six(0x200007u|(address<<4));nvm(0x4003);six(0x200000);six(0x880190);
    six(0x200006u|(value<<4));nop();six(0xbb1b86);nop();nop();finish(0x4003);
}
static pic24_image_result image_test_mode(pic24_image_status status,unsigned written,bool erase_image) {
    pic24_image_result r=erase_image?icsp_pic24_replace_image(image,rows):icsp_pic24_write_image(image,rows);
    assert(r.status==status && r.rows_written==written);
    assert(pos==len && nread==nreply*16);
    assert(!out[ICSP_MCLR] && !out[ICSP_DAT] && !out[ICSP_CLK]);
    return r;
}
static pic24_image_result image_test(pic24_image_status status,unsigned written) {
    return image_test_mode(status,written,false);
}
static void bulk(uint16_t status) {
    nvm(0x404f);six(0x200000);six(0x880190);
    six(0x200000);six(0xbb0800);nop();nop();finish(status);
}
static void image_tests(void) {
    for(unsigned i=0;i<PIC24_ROW_WORDS;++i) image[i]=0xffffff;
    image[0]=0x123456;image[1]=0x876543;rows[0]=true;
    start();good_id();config(0xffff,0x7fff);image_row(0,false,true);
    image_test(PIC24_IMAGE_CONFLICT,0);assert(progress==0);
    start();good_id();config(0xffff,0x7fff);image_row(0,true,false);
    program_image_row(0);image_row(0,false,true);image_test(PIC24_IMAGE_VERIFY,0);assert(progress==1);
    start();good_id();config(0xffff,0x7fff);image_row(0,true,false);
    program_image_row(0);image_row(0,false,false);
    write_config_word(0xabfc,0x79ff);write_config_word(0xabfe,0x3f7f);
    config(0x79ff,0x3f7f);
    image_test(PIC24_IMAGE_OK,1);assert(progress==1);
    start();good_id();config(0x79ff,0x3f7f);image_row(0,false,false);
    image_test(PIC24_IMAGE_OK,0);assert(progress==0);
    start();good_id();config(0xffff,0x3f7f);
    image_test(PIC24_IMAGE_CONFIG,0);
    start();id(0x0448,0x3046);
    image_test_mode(PIC24_IMAGE_TARGET,0,true);
    start();good_id();bulk(0x604f);
    image_test_mode(PIC24_IMAGE_ERASE,0,true);
    start();good_id();bulk(0x404f);session();
    program_image_row(0);image_row(0,false,false);
    write_config_word(0xabfc,0x79ff);write_config_word(0xabfe,0x3f7f);
    config(0x79ff,0x3f7e);
    image_test_mode(PIC24_IMAGE_FINAL,1,true);
    start();good_id();busy_then_ready=3;bulk(0x404f);session();
    busy_then_ready=2;program_image_row(0);image_row(0,false,false);
    write_config_word(0xabfc,0x79ff);write_config_word(0xabfe,0x3f7f);
    config(0x79ff,0x3f7f);
    pic24_image_result r=image_test_mode(PIC24_IMAGE_OK,1,true);
    assert(progress==1 && starts==4 && r.erase_us==6001 && r.row_nvm_us==201);
    /* Two rows in one page, one in another: only two activity transitions. */
    for(unsigned p=1;p<=8;p+=7) {
        rows[p]=true;
        memcpy(image+p*PIC24_ROW_WORDS,image,PIC24_ROW_WORDS*sizeof image[0]);
    }
    start();good_id();bulk(0x404f);session();
    program_image_row(0);image_row(0,false,false);
    program_image_row(128);image_row(128,false,false);
    program_image_row(1024);image_row(1024,false,false);
    write_config_word(0xabfc,0x79ff);write_config_word(0xabfe,0x3f7f);
    config(0x79ff,0x3f7f);
    image_test_mode(PIC24_IMAGE_OK,3,true);assert(progress==2);
    puts("jpic PIC24: one ID, one final config read, user-only erase, one row verification, page progress passed");
    puts("jpic PIC24: guarded image preflight, row write/verify, approved config writes, replay and conflict gates passed");
}
int main(void) {
    start();good_id();id(0x0448,0x3046);
    run(PIC24_TEST_TARGET,0,0);
    start();good_id();good_id();config(0xffff,0x7ffe);
    run(PIC24_TEST_CONFIG,0,0);
    start();preflight();page(false,true);
    pic24_test_result r=run(PIC24_TEST_NOT_BLANK,0,0);
    assert(r.address==0xa400 && r.actual==0x123456);
    start();preflight();page(false,false);write_row(0xc001);
    run(PIC24_TEST_WRITE_NVM,1,0);
    start();preflight();page(false,false);write_row(0x6001);
    run(PIC24_TEST_WRITE_NVM,1,0);
    start();preflight();page(false,false);write_row(0x4001);page(true,true);
    run(PIC24_TEST_WRITE_VERIFY,1,0);
    start();preflight();page(false,false);write_row(0x4001);page(true,false);erase(0x6042);
    run(PIC24_TEST_ERASE_NVM,1,1);
    start();preflight();page(false,false);write_row(0x4001);page(true,false);erase(0x4042);page(false,true);
    run(PIC24_TEST_ERASE_VERIFY,1,1);
    start();preflight();page(false,false);write_row(0x4001);page(true,false);erase(0x4042);page(false,false);good_id();config(0xffff,0x7ffe);
    run(PIC24_TEST_FINAL,1,1);
    start();preflight();page(false,false);write_row(0x4001);page(true,false);erase(0x4042);page(false,false);good_id();config(0xffff,0x7fff);
    run(PIC24_TEST_OK,1,1);
    puts("jpic PIC24: row latch stream, fixed page erase, full-page checks, ID/config and failure gates passed");
    image_tests();
}

/* The mock checks the exact wire stream independently of clock speed. */
void io_wait_pic24_half(void) { io_wait_us(2); }

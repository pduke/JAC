/* JAC - Paul Duke - MIT. Read-only PIC16 ID exact wire regression. */
#include "icsp.h"
#include "pic16-profile.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool level[32], direction[32];
static unsigned expected[32+64*800], length, pos, reads;
static uint16_t responses[800];
static unsigned response_count, waits, wait_pos[32], wait_us[32], wait_count;
static unsigned progress, progress_pos[32];
void io_program_progress(void) { assert(progress<32); progress_pos[progress++]=pos; }
static uint16_t device=0x30d4, revision=0x2001;
static void bits(uint32_t w,unsigned n) {
    while(n--) expected[length++]=(w>>n)&1u;
}
static void read_at(uint16_t a,uint16_t value) {
    responses[response_count++]=value;
    bits(0x80,8); bits((uint32_t)a<<1,24); bits(0xfc,8);
    for(unsigned i=0;i<24;i++) expected[length++]=2;
}
void io_init(unsigned p) { level[p]=direction[p]=false; }
void io_dir(unsigned p,bool out) {
    if(p==ICSP_MCLR && out) {
        assert(!level[p]);
        assert(direction[ICSP_CLK] && !level[ICSP_CLK]);
        assert(direction[ICSP_DAT] && !level[ICSP_DAT]);
    }
    direction[p]=out;
}
void io_put(unsigned p,bool v) {
    if(p==ICSP_CLK && v && !level[p]) {
        assert(direction[p] && direction[ICSP_MCLR] && !level[ICSP_MCLR]);
        assert(pos<length);
        assert(expected[pos++]==(direction[ICSP_DAT]?(unsigned)level[ICSP_DAT]:2u));
    }
    level[p]=v;
}
bool io_get(unsigned p) {
    assert(p==ICSP_DAT && !direction[p] && level[ICSP_CLK]);
    assert(reads<24*response_count);
    unsigned i=reads++;
    /* Start and stop can be floating: deliberately set them to one. */
    uint32_t frame=((uint32_t)responses[i/24]<<1)|0x800001u;
    return (frame>>(23-i%24))&1u;
}
void io_wait_us(uint32_t us) {
    if (us==3000 || us==6000 || us==9000) {
        assert(waits<wait_count && pos==wait_pos[waits] && us==wait_us[waits]);
        ++waits;
    }
}
static icsp_identity trial(void) {
    length=pos=reads=response_count=0;
    bits(0x4d434850,32); read_at(0x8006,device); read_at(0x8005,revision);
    icsp_identity id=icsp_pic16_probe();
    assert(pos==length && reads==48);
    assert(!direction[ICSP_CLK] && !direction[ICSP_DAT] && !direction[ICSP_MCLR]);
    assert(id.device==device && id.revision==revision);
    return id;
}
static void inspect_trial(bool valid) {
    length=pos=reads=response_count=0;
    bits(0x4d434850,32); read_at(0x8006,device); read_at(0x8005,revision);
    static const uint16_t dci[]={32,32,512,256,20};
    if (valid) {
        for (unsigned i=0;i<PIC16_CONFIG_COUNT;i++) read_at(0x8007u+i,0x3fffu-i);
        for (unsigned i=0;i<DCI_COUNT;i++) read_at(0x8200u+i,dci[i]);
        for (unsigned i=0;i<SAMPLE_WORDS;i++) read_at(i,0x1234u+i);
        read_at(0x3fff,0x3fff);
    }
    icsp_pic16_snapshot snap;
    assert(icsp_pic16_inspect(&snap)==valid);
    assert(snap.id.device==device && snap.id.revision==revision);
    assert(pos==length && reads==24*response_count);
    assert(!direction[ICSP_CLK] && !direction[ICSP_DAT] && !direction[ICSP_MCLR]);
    if (valid) {
        for (unsigned i=0;i<PIC16_CONFIG_COUNT;i++) assert(snap.config[i]==0x3fffu-i);
        for (unsigned i=0;i<DCI_COUNT;i++) assert(snap.dci[i]==dci[i]);
        for (unsigned i=0;i<SAMPLE_WORDS;i++) assert(snap.flash[i]==0x1234u+i);
        assert(snap.last_word==0x3fff);
    }
}
static void flash_trial(icsp_test_status status) {
    length=pos=reads=response_count=waits=wait_count=progress=0;
    bits(0x4d434850,32); read_at(0x8006,status==ICSP_TEST_TARGET?0:device); read_at(0x8005,revision);
    static const uint16_t dci[]={32,32,512,256,20};
    if (status!=ICSP_TEST_TARGET) {
        for (unsigned i=0;i<5;++i) read_at(0x8007+i,0x3fff);
        for (unsigned i=0;i<5;++i) read_at(0x8200+i,dci[i]);
        for (unsigned i=0;i<32;++i) {
            read_at(0x3fe0u+i,status==ICSP_TEST_NOT_BLANK && i==7?0:0x3fff);
            if (status==ICSP_TEST_NOT_BLANK && i==7) break;
        }
        if (status!=ICSP_TEST_NOT_BLANK) {
            bits(0x80,8); bits(0x3fe0u<<1,24);
            for (unsigned i=0;i<32;++i) {
                bits(i==31?0:2,8); bits((i==0?0x1555u:i==31?0x2aaau:0x3fffu)<<1,24);
            }
            bits(0xe0,8); wait_us[wait_count]=3000; wait_pos[wait_count++]=length;
            for (unsigned i=0;i<32;++i) {
                read_at(0x3fe0u+i,status==ICSP_TEST_WRITE_VERIFY && i==3?0:
                    i==0?0x1555:i==31?0x2aaa:0x3fff);
                if (status==ICSP_TEST_WRITE_VERIFY && i==3) break;
            }
            if (status!=ICSP_TEST_WRITE_VERIFY) {
                bits(0x80,8); bits(0x3fe0u<<1,24);
                bits(0xf0,8); wait_us[wait_count]=3000; wait_pos[wait_count++]=length;
                for (unsigned i=0;i<32;++i) {
                    read_at(0x3fe0u+i,status==ICSP_TEST_ERASE_VERIFY && i==4?0:0x3fff);
                    if (status==ICSP_TEST_ERASE_VERIFY && i==4) break;
                }
                if (status!=ICSP_TEST_ERASE_VERIFY)
                    for (unsigned i=0;i<5;++i) {
                        read_at(0x8007+i,status==ICSP_TEST_CONFIG_CHANGED && i==2?0:0x3fff);
                        if (status==ICSP_TEST_CONFIG_CHANGED && i==2) break;
                    }
            }
        }
    }
    icsp_test_result r=icsp_pic16_flash_selftest();
    assert(r.status==status);
    assert(pos==length && reads==24*response_count && waits==wait_count);
    assert(!direction[ICSP_CLK] && !direction[ICSP_DAT] && !direction[ICSP_MCLR]);
}
static void expect_wait(unsigned us) {
    wait_us[wait_count]=us; wait_pos[wait_count++]=length;
}
static void next_row_at(unsigned base,const uint16_t *data) {
    bits(0x80,8); bits(base<<1,24);
    for (unsigned i=0;i<32;++i) {
        bits(0xfe,8); responses[response_count++]=data[i];
        for (unsigned j=0;j<24;++j) expected[length++]=2;
    }
}
static void next_row(const uint16_t *data) { next_row_at(0,data); }
static void image_trial(bool erase,bool replay,bool conflict,bool failverify) {
    static uint16_t image[PIC16_WORDS];
    static bool rows[PIC16_ROWS];
    uint16_t old[32], blank[32];
    for (unsigned i=0;i<32;++i) image[i]=blank[i]=0x3fff;
    image[0]=0x2801; image[31]=0x1555;
    rows[0]=true;
    for (unsigned i=0;i<32;++i) old[i]=replay?image[i]:blank[i];
    if (conflict) old[0]=0x2802;
    length=pos=reads=response_count=waits=wait_count=progress=0;
    bits(0x4d434850,32); read_at(0x8006,device); read_at(0x8005,revision);
    static const uint16_t dci[]={32,32,512,256,20};
    for (unsigned i=0;i<5;++i) read_at(0x8200+i,dci[i]);
    for (unsigned i=0;i<5;++i) read_at(0x8007+i,replay?pic16_profile[i]:0x3fff);
    if (erase) { bits(0x80,8); bits(0x80feu<<1,24); bits(0x18,8); expect_wait(9000); }
    else next_row(old);
    if ((erase || !replay) && !conflict) {
        bits(0x80,8); bits(0,24);
        for (unsigned i=0;i<32;++i) { bits(i==31?0:2,8); bits((uint32_t)image[i]<<1,24); }
        bits(0xe0,8); expect_wait(3000);
        if (failverify) {
            bits(0x80,8); bits(0,24); bits(0xfe,8); responses[response_count++]=0;
            for (unsigned j=0;j<24;++j) expected[length++]=2;
        } else {
            next_row(image);
            for (unsigned i=0;i<5;++i) if (!replay && pic16_profile[i]!=0x3fff) {
                bits(0x80,8); bits((0x8007u+i)<<1,24);
                bits(0,8); bits((uint32_t)pic16_profile[i]<<1,24);
                bits(0xe0,8); expect_wait(6000);
                read_at(0x8007u+i,pic16_profile[i]);
            }
            if (erase) for (unsigned i=0;i<5;++i) if (replay || pic16_profile[i]==0x3fff)
                read_at(0x8007+i,pic16_profile[i]);
        }
    }
    icsp_image_result r=icsp_pic16_write_image(image,rows,erase);
    assert(progress==((erase || !replay) && !conflict?1u:0u));
    assert(r.status==(conflict?IMAGE_CONFLICT:failverify?IMAGE_VERIFY:IMAGE_OK));
    if (!conflict && !failverify) assert(r.words_written==((replay && !erase)?0:2));
    assert(pos==length && reads==24*response_count && waits==wait_count);
    assert(!direction[ICSP_CLK] && !direction[ICSP_DAT] && !direction[ICSP_MCLR]);
}
/* Nine sparse rows: two progress events, exactly at rows 1 and 9. */
static void progress_trial(void) {
    static uint16_t image[PIC16_WORDS];
    static bool rows[PIC16_ROWS];
    unsigned first=0,ninth=0;
    length=pos=reads=response_count=waits=wait_count=progress=0;
    bits(0x4d434850,32); read_at(0x8006,device); read_at(0x8005,revision);
    static const uint16_t dci[]={32,32,512,256,20};
    for (unsigned i=0;i<5;++i) read_at(0x8200+i,dci[i]);
    for (unsigned i=0;i<5;++i) read_at(0x8007+i,pic16_profile[i]);
    bits(0x80,8); bits(0x80feu<<1,24); bits(0x18,8); expect_wait(9000);
    for (unsigned j=0;j<9;++j) {
        unsigned row=j*2,base=row*32;
        rows[row]=true;
        for (unsigned i=0;i<32;++i) image[base+i]=i==0?0x2801:0x3fff;
        if (j==0) first=length;
        if (j==8) ninth=length;
        bits(0x80,8); bits(base<<1,24);
        for (unsigned i=0;i<32;++i) { bits(i==31?0:2,8); bits((uint32_t)image[base+i]<<1,24); }
        bits(0xe0,8); expect_wait(3000);
        next_row_at(base,image+base);
    }
    for (unsigned i=0;i<5;++i) read_at(0x8007+i,pic16_profile[i]);
    icsp_image_result r=icsp_pic16_write_image(image,rows,true);
    assert(r.status==IMAGE_OK && r.words_written==9);
    assert(progress==2 && progress_pos[0]==first && progress_pos[1]==ninth);
    assert(pos==length && reads==24*response_count && waits==wait_count);
}
int main(void) {
    icsp_init();
    icsp_identity first=trial(),second=trial();
    assert(icsp_pic16_confirm(first,second));
    revision=0x2002; second=trial();
    assert(!icsp_pic16_confirm(first,second));
    revision=0x3fff; first=trial(); second=trial();
    assert(!icsp_pic16_confirm(first,second));
    revision=0x2001; device=0x30d5; first=trial(); second=trial();
    assert(!icsp_pic16_confirm(first,second));
    device=0; revision=0; first=trial(); second=trial();
    assert(!icsp_pic16_confirm(first,second));
    inspect_trial(false);
    device=0x30d4; revision=0x3fff; inspect_trial(false);
    revision=0x2002; inspect_trial(true);
    for (unsigned i=ICSP_TEST_OK;i<=ICSP_TEST_CONFIG_CHANGED;++i)
        flash_trial((icsp_test_status)i);
    image_trial(false,false,false,false);
    image_trial(false,true,false,false);
    image_trial(false,false,true,false);
    image_trial(true,false,false,false);
    image_trial(true,true,false,false); /* existing approved config survives bulk erase */
    image_trial(true,false,false,true);
    progress_trial();
    puts("PIC16 progress: nine sparse programmed rows, two group starts passed");
    puts("PIC16 image: guarded preflight/replay, bulk erase, single row verify and config writes passed");
    puts("PIC16 flash: 32 latch stream, row erase, 3ms waits, readback and failure gates passed");
    puts("PIC16 inspection: exact read-only stream, config/DCI/flash, single identity and invalid target gate passed");
    puts("PIC16 ID: exact LVP read stream, Hi-Z turnaround, reset release and identity gates passed");
}

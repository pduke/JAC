/* JAC - Paul Duke - MIT.
 * Microchip DS39768D sections 3.2, 3.3, 3.8, 3.9, 3.12, 6.1, 7.
 * Read-only inspection and explicitly requested, fixed blank-page selftest.
 */
#include "icsp-pic24.h"
static void pulse(void) {
    io_wait_pic24_half();
    io_put(ICSP_CLK,true);
    io_wait_pic24_half();
    io_put(ICSP_CLK,false);
}
static void send_lsb(uint32_t word,unsigned bits) {
    io_dir(ICSP_DAT,true);
    for (unsigned i=0;i<bits;++i) {
        io_put(ICSP_DAT,(word&1u)!=0);
        pulse();
        word>>=1;
    }
}
static void six(uint32_t instruction) {
    send_lsb(0,4);
    send_lsb(instruction,24);
}
static uint16_t regout(void) {
    send_lsb(1,4);
    io_dir(ICSP_DAT,false);
    for (unsigned i=0;i<8;++i) pulse();
    uint16_t value=0;
    for (unsigned i=0;i<16;++i) {
        io_wait_pic24_half();
        io_put(ICSP_CLK,true);
        io_wait_pic24_half();
        if (io_get(ICSP_DAT)) value|=(uint16_t)(1u<<i);
        io_put(ICSP_CLK,false);
    }
    return value;
}
static void enter(void) {
    /* External pull-up provides MCLR high; never drive it high. */
    io_dir(ICSP_MCLR,false);
    io_wait_us(2000);
    io_put(ICSP_MCLR,false);
    io_dir(ICSP_MCLR,true);
    io_wait_us(2000);
    io_put(ICSP_CLK,false);
    io_dir(ICSP_CLK,true);
    io_put(ICSP_DAT,false);
    io_dir(ICSP_DAT,true);
    /* Unlike SIX and REGOUT, the 32-bit entry key is MSB first. */
    for (int i=31;i>=0;--i) {
        io_put(ICSP_DAT,((UINT32_C(0x4d434851)>>i)&1u)!=0);
        pulse();
    }
    io_wait_us(2000); /* P19 >= 1 ms */
    io_dir(ICSP_MCLR,false);
    io_wait_us(30000); /* P7 >= 25 ms */
    send_lsb(0,5); /* additional clocks for the first SIX */
}
static void leave(void) {
    io_wait_us(2);
    io_put(ICSP_MCLR,false);
    io_dir(ICSP_MCLR,true);
    io_dir(ICSP_DAT,false);
    io_put(ICSP_CLK,false);
    io_dir(ICSP_CLK,false);
    io_wait_us(2000);
    io_dir(ICSP_MCLR,false);
    io_wait_us(2000);
}
static void reset_pc(void) {
    six(0x040200); /* GOTO 0x200 */
    six(0);
}
static void set_read_address(uint32_t address) {
    six(0x200000u | ((address>>16)<<4)); /* MOV #page,W0 */
    six(0x880190); /* MOV W0,TBLPAG */
    six(0x200006u | ((address&0xffffu)<<4)); /* MOV #offset,W6 */
    six(0x207847); /* MOV #0x784,W7 (VISI) */
    six(0);
}
static uint16_t read_visi(void) {
    uint16_t word=regout();
    six(0);
    return word;
}
static uint16_t read_next_low(void) {
    six(0xba0bb6); /* TBLRDL [W6++], [W7] */
    six(0);
    six(0);
    return read_visi();
}
/* DS39768D Table 3-8: read two 24-bit words as three 16-bit values. */
static void read_pair(uint32_t *first,uint32_t *second) {
    six(0xba0b96);
    six(0); six(0);
    uint16_t lo1=read_visi();
    six(0xbadbb6);
    six(0); six(0);
    six(0xbad3d6);
    six(0); six(0);
    uint16_t high=read_visi();
    uint16_t lo2=read_next_low();
    *first=(uint32_t)lo1 | ((uint32_t)(high&0xffu)<<16);
    *second=(uint32_t)lo2 | ((uint32_t)(high>>8)<<16);
    reset_pc();
}
static void begin_session(void) {
    enter();
    six(0);
    reset_pc();
}
static icsp_identity begin_id(void) {
    begin_session();
    set_read_address(0xff0000u);
    icsp_identity id;
    id.device=read_next_low();
    id.revision=read_next_low();
    reset_pc();
    return id;
}
icsp_identity icsp_pic24_probe(void) {
    icsp_identity id=begin_id();
    leave();
    return id;
}
bool icsp_pic24_confirm(icsp_identity a,icsp_identity b) {
    return a.device==PIC24FJ64GA002_ID && b.device==a.device &&
           a.revision==b.revision && a.revision!=0xffffu;
}
bool icsp_pic24_inspect(pic24_snapshot *s) {
    *s=(pic24_snapshot){0};
    s->id=begin_id();
    if (!icsp_pic24_confirm(s->id,s->id)) {
        leave();
        return false;
    }
    set_read_address(PIC24_CW2);
    s->cw2=read_next_low();
    s->cw1=read_next_low();
    reset_pc();
    set_read_address(0);
    for (unsigned i=0;i<PIC24_SAMPLE_WORDS;i+=2)
        read_pair(&s->flash[i],&s->flash[i+1]);
    set_read_address(PIC24_LAST_CODE-2);
    uint32_t previous;
    read_pair(&previous,&s->last_word);
    leave();
    return true;
}
bool icsp_pic24_same_snapshot(const pic24_snapshot *a,const pic24_snapshot *b) {
    if (!icsp_pic24_confirm(a->id,b->id) || a->cw1!=b->cw1 ||
        a->cw2!=b->cw2 || a->last_word!=b->last_word) return false;
    for (unsigned i=0;i<PIC24_SAMPLE_WORDS;++i)
        if (a->flash[i]!=b->flash[i]) return false;
    return true;
}

/* Private NVM helpers, used only by explicit write operations. DS39768D Tables 3-2,
 * 3-4 and 3-5. Table writes load latches; WR starts the NVM operation. */
static void set_nvmcon(uint16_t mode) {
    six(0x20000au | ((uint32_t)mode<<4));
    six(0x883b0a); /* MOV W10,NVMCON */
}
/* DS39768D Table 3-4 polls WR; P10 requires 400 ns low time.
 * Poll spacing controls serial traffic, not a mandatory erase/write sleep.
 * Deadline is elapsed time, not an unbounded spin. */
static uint64_t last_nvm_us;
static bool run_nvm(uint32_t timeout_us,uint16_t *status,uint16_t mode) {
    uint64_t started=io_pic24_now_us();
    uint32_t interval=mode==0x404f?2000u:mode==0x4042?1000u:100u;
    six(0xa8e761); /* BSET NVMCON,#WR */
    six(0); six(0);
    io_wait_us(1);
    for (;;) {
        reset_pc();
        six(0x803b02); /* MOV NVMCON,W2 */
        six(0x883c22); /* MOV W2,VISI */
        six(0);
        *status=read_visi();
        last_nvm_us=io_pic24_now_us()-started;
        if (!(*status&0x8000u)) {
            bool ok= !(*status&0x2000u) && ((*status&0x007fu)==(mode&0x007fu));
            reset_pc();
            set_nvmcon(0);
            reset_pc();
            return ok;
        }
        if (last_nvm_us>=timeout_us) return false;
        io_wait_us(interval);
    }
}
static void latch_four(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    uint16_t packed[6]={
        (uint16_t)a,(uint16_t)((a>>16)|((b>>16)<<8)),(uint16_t)b,
        (uint16_t)c,(uint16_t)((c>>16)|((d>>16)<<8)),(uint16_t)d
    };
    for (unsigned i=0;i<6;++i)
        six(0x200000u | ((uint32_t)packed[i]<<4) | i);
    six(0xeb0300); /* CLR W6 */
    six(0);
    for (unsigned i=0;i<2;++i) {
        static const uint32_t seq[]={0xbb0bb6,0xbbdbb6,0xbbebb6,0xbb1bb6};
        for (unsigned j=0;j<4;++j) {
            six(seq[j]); six(0); six(0);
        }
    }
}
static bool write_row(uint16_t address,const uint32_t *words,uint16_t *nvmcon) {
    set_nvmcon(0x4001);
    six(0x200000); /* TBLPAG=0, W7=fixed page address */
    six(0x880190);
    six(0x200007u | ((uint32_t)address<<4));
    for (unsigned i=0;i<PIC24_ROW_WORDS;i+=4)
        latch_four(words[i],words[i+1],words[i+2],words[i+3]);
    return run_nvm(20000,nvmcon,0x4001);
}
static bool erase_test_page(uint16_t *nvmcon) {
    set_nvmcon(0x4042); /* page erase, not chip erase */
    six(0x200000);
    six(0x880190); /* TBLPAG=0 */
    six(0x200000u | ((uint32_t)PIC24_TEST_PAGE<<4)); /* W0=page address */
    six(0xbb0800); /* TBLWTL W0,[W0]; dummy latch selects exact page */
    six(0); six(0);
    return run_nvm(200000,nvmcon,0x4042);
}
/* Verify the whole page on all three passes, not merely the written word. */
static bool check_test_page(bool pattern,pic24_test_result *r) {
    set_read_address(PIC24_TEST_PAGE);
    for (unsigned i=0;i<PIC24_PAGE_WORDS;i+=2) {
        uint32_t a,b;
        read_pair(&a,&b);
        uint32_t wanted=pattern && !i?PIC24_TEST_PATTERN:0xffffffu;
        if (a!=wanted || b!=0xffffffu) {
            r->address=PIC24_TEST_PAGE+2u*i+(a!=wanted?0u:2u);
            r->actual=a!=wanted?a:b;
            return false;
        }
    }
    return true;
}
static bool factory_config(void) {
    set_read_address(PIC24_CW2);
    uint16_t cw2=read_next_low(),cw1=read_next_low();
    reset_pc();
    return cw1==0x7fffu && cw2==0xffffu;
}
pic24_test_result icsp_pic24_flash_selftest(void) {
    pic24_test_result r={PIC24_TEST_TARGET,PIC24_TEST_PAGE,0,0};
    icsp_identity a=icsp_pic24_probe(),b=begin_id();
    if (!icsp_pic24_confirm(a,b)) goto done;
    r.status=PIC24_TEST_CONFIG;
    if (!factory_config()) goto done;
    r.status=PIC24_TEST_NOT_BLANK;
    if (!check_test_page(false,&r)) goto done;
    r.status=PIC24_TEST_WRITE_NVM;
    uint32_t row[PIC24_ROW_WORDS];
    for (unsigned i=0;i<PIC24_ROW_WORDS;++i) row[i]=i?0xffffffu:PIC24_TEST_PATTERN;
    if (!write_row(PIC24_TEST_PAGE,row,&r.nvmcon)) goto done;
    r.status=PIC24_TEST_WRITE_VERIFY;
    if (!check_test_page(true,&r)) goto done;
    r.status=PIC24_TEST_ERASE_NVM;
    if (!erase_test_page(&r.nvmcon)) goto done;
    r.status=PIC24_TEST_ERASE_VERIFY;
    if (!check_test_page(false,&r)) goto done;
    leave();
    b=begin_id();
    r.status=PIC24_TEST_FINAL;
    if (!icsp_pic24_confirm(a,b) || !factory_config()) goto done;
    r.status=PIC24_TEST_OK;
done:
    leave();
    return r;
}

static void read_config(uint16_t *cw1,uint16_t *cw2) {
    set_read_address(PIC24_CW2);
    *cw2=read_next_low();
    *cw1=read_next_low();
    reset_pc();
}
static bool write_config(uint16_t address,uint16_t value,uint16_t *nvmcon) {
    six(0x200007u | ((uint32_t)address<<4));
    set_nvmcon(0x4003);
    six(0x200000); six(0x880190);
    six(0x200006u | ((uint32_t)value<<4));
    six(0); six(0xbb1b86); six(0); six(0);
    return run_nvm(20000,nvmcon,0x4003);
}
static void compare_row(unsigned row,const uint32_t *words,bool *same,bool *blank,
                        pic24_image_result *r) {
    set_read_address((uint32_t)row*128u);
    *same=*blank=true;
    for (unsigned i=0;i<PIC24_ROW_WORDS;i+=2) {
        uint32_t a,b;
        read_pair(&a,&b);
        if (a!=0xffffffu || b!=0xffffffu) *blank=false;
        if (a!=words[i] || b!=words[i+1]) {
            if (*same) {
                r->address=(uint32_t)row*128u+2u*i+(a!=words[i]?0u:2u);
                r->actual=a!=words[i]?a:b;
            }
            *same=false;
        }
    }
}
/* Normal erase path trusts NVM status and verifies each staged row once.
 * No-erase path needs a preflight to avoid changing occupied rows. */
static pic24_image_result image_operation(const uint32_t *words,const bool *rows,bool erase) {
    pic24_image_result r={.status=PIC24_IMAGE_EMPTY};
    bool pending[PIC24_IMAGE_ROWS]={0};
    if (!rows[0] || words[0]==0xffffffu || words[1]==0xffffffu) return r;
    for (unsigned p=0;p<PIC24_IMAGE_ROWS;++p) if (rows[p])
        for (unsigned i=0;i<PIC24_ROW_WORDS;++i)
            if (words[p*PIC24_ROW_WORDS+i]>0xffffffu) return r;
    icsp_identity id=begin_id();
    r.status=PIC24_IMAGE_TARGET;
    if (!icsp_pic24_confirm(id,id)) goto done;
    uint16_t cw1,cw2;
    bool write_configuration=true;
    if (erase) {
        /* DS39768D Table 3-4: TBLPAG=0 selects user flash only. */
        r.status=PIC24_IMAGE_ERASE;
        set_nvmcon(0x404f);
        six(0x200000); six(0x880190); six(0x200000);
        six(0xbb0800); six(0); six(0);
        bool ok=run_nvm(1200000,&r.nvmcon,0x404f);
        r.erase_us=last_nvm_us;
        if (!ok) goto done;
        /* Reload erased protection bits without rereading the identity. */
        leave();
        begin_session();
        for (unsigned p=0;p<PIC24_IMAGE_ROWS;++p) pending[p]=rows[p];
    } else {
        read_config(&cw1,&cw2);
        bool factory=cw1==0x7fffu && cw2==0xffffu;
        bool configured=cw1==PIC24_IMAGE_CW1 && cw2==PIC24_IMAGE_CW2;
        r.status=PIC24_IMAGE_CONFIG;
        if (!factory && !configured) goto done;
        write_configuration=factory;
        r.status=PIC24_IMAGE_CONFLICT;
        for (unsigned p=0;p<PIC24_IMAGE_ROWS;++p) if (rows[p]) {
            bool same,blank;
            compare_row(p,words+p*PIC24_ROW_WORDS,&same,&blank,&r);
            if (!same && !blank) goto done;
            pending[p]=!same;
        }
    }
    unsigned previous_page=PIC24_IMAGE_ROWS;
    for (unsigned p=0;p<PIC24_IMAGE_ROWS;++p) if (pending[p]) {
        if (p/8u!=previous_page) {
            previous_page=p/8u;
            io_program_progress();
        }
        const uint32_t *row=words+p*PIC24_ROW_WORDS;
        r.address=p*128u;
        r.status=PIC24_IMAGE_NVM;
        bool ok=write_row((uint16_t)r.address,row,&r.nvmcon);
        r.row_nvm_us+=last_nvm_us;
        if (!ok) goto done;
        bool same,blank;
        r.status=PIC24_IMAGE_VERIFY;
        uint64_t t=io_pic24_now_us();
        compare_row(p,row,&same,&blank,&r);
        r.verify_us+=io_pic24_now_us()-t;
        if (!same) goto done;
        ++r.rows_written;

    }
    if (write_configuration) {
        r.status=PIC24_IMAGE_NVM;
        r.address=PIC24_CW2;
        if (!write_config(PIC24_CW2,PIC24_IMAGE_CW2,&r.nvmcon)) goto done;
        r.address=PIC24_CW1;
        if (!write_config(PIC24_CW1,PIC24_IMAGE_CW1,&r.nvmcon)) goto done;
        read_config(&cw1,&cw2);
        r.status=PIC24_IMAGE_FINAL;
        if (cw1!=PIC24_IMAGE_CW1 || cw2!=PIC24_IMAGE_CW2) goto done;
    }
    r.status=PIC24_IMAGE_OK;
done:
    leave();
    return r;
}

pic24_image_result icsp_pic24_write_image(const uint32_t *words,const bool *rows) {
    return image_operation(words,rows,false);
}
pic24_image_result icsp_pic24_replace_image(const uint32_t *words,const bool *rows) {
    return image_operation(words,rows,true);
}

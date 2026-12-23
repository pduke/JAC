/* JAC - Paul Duke - MIT. DS40002079E, sections 3.1.2/3.1.3.
 * General inspection uses only LOAD PC and READ. The explicit self-test
 * additionally writes one word and erases a verified-blank final PFM page.
 */
#include "icsp.h"
#include "pic16-profile.h"
#define ENTRY_KEY UINT32_C(0x4d434850)
#define DEVICE_ADDR UINT32_C(0x3ffffe)
#define REVISION_ADDR UINT32_C(0x3ffffc)
/* DS40002079E: 100 ns minimum high/low/setup/hold, 1 us command gap.
 * Keep whole-microsecond margins; programming/erase waits unchanged. */
#ifndef JPIC_ICSP_HALF_US
#define JPIC_ICSP_HALF_US 1u
#endif
#ifndef JPIC_ICSP_GAP_US
#define JPIC_ICSP_GAP_US 3u
#endif
#if JPIC_ICSP_HALF_US < 1 || JPIC_ICSP_GAP_US < 1
#error ICSP timing below supported limits
#endif
#define HALF_US JPIC_ICSP_HALF_US
#define GAP_US JPIC_ICSP_GAP_US
static void send_bits(uint32_t value, unsigned count) {
    io_dir(ICSP_DAT,true);
    while (count--) {
        io_put(ICSP_DAT,((value>>count)&1u)!=0);
        io_wait_us(HALF_US);
        io_put(ICSP_CLK,true);
        io_wait_us(HALF_US);
        io_put(ICSP_CLK,false); /* receiver latches on falling edge */
        io_wait_us(HALF_US);
    }
}
static uint32_t receive24(void) {
    uint32_t result=0;
    io_dir(ICSP_DAT,false); /* release before PIC drives the response */
    io_wait_us(GAP_US);
    for (unsigned i=0;i<24;++i) {
        io_put(ICSP_CLK,true);
        io_wait_us(HALF_US);
        result=(result<<1)|io_get(ICSP_DAT);
        io_put(ICSP_CLK,false);
        io_wait_us(HALF_US);
    }
    io_wait_us(GAP_US);
    return result;
}
static void enter(void) {
    io_put(ICSP_MCLR,false);
    io_dir(ICSP_MCLR,true);
    io_wait_us(2000);
    io_put(ICSP_CLK,false);
    io_dir(ICSP_CLK,true);
    io_put(ICSP_DAT,false);
    io_dir(ICSP_DAT,true);
    io_wait_us(2000);
    send_bits(ENTRY_KEY,32);
    io_wait_us(2000);
}
static void leave(void) {
    io_dir(ICSP_DAT,false);
    io_put(ICSP_CLK,false);
    io_dir(ICSP_CLK,false);
    io_wait_us(GAP_US);
    io_dir(ICSP_MCLR,false); /* external 10k returns it high */
    io_wait_us(2000);
}
static void load_address(uint32_t address) {
    /* start/stop zero; 22-bit PC address occupies bits 22:1. */
    send_bits(0x80,8);
    io_wait_us(GAP_US);
    send_bits(address<<1,24);
    io_wait_us(GAP_US);
}
static uint16_t read_word(uint32_t address) {
    load_address(address);
    send_bits(0xfc,8); /* read without advancing PC */
    uint32_t raw=receive24();
    return (uint16_t)((raw>>1)&0xffffu);
}
void icsp_init(void) {
    io_init(ICSP_CLK);
    io_init(ICSP_DAT);
    io_init(ICSP_MCLR);
}
icsp_identity icsp_probe(void) {
    enter();
    icsp_identity id;
    id.device=read_word(DEVICE_ADDR);
    id.revision=read_word(REVISION_ADDR);
    leave();
    return id;
}

/* PIC16F184XX uses the same LVP entry key, Load PC and Read NVM
 * commands as the PIC18-Q43 read path, but word addresses and 14-bit
 * payloads. DS40001970A sections 1.3, 2.1.2/2.1.3.
 * No programming, latch loads or erases are issued here. */
/* PIC16-specific powered LVP entry (verified on silicon). Establish a clean
 * reset-high interval and low clock/data before the falling MCLR edge.
 * Only use with a known blank target (or series protection on ICSP).
 * MCLR remains open drain; no programming or erase commands. */
static void enter_pic16(void) {
    io_dir(ICSP_CLK,false);
    io_dir(ICSP_DAT,false);
    io_dir(ICSP_MCLR,false);
    io_wait_us(10000);
    io_put(ICSP_CLK,false);
    io_put(ICSP_DAT,false);
    io_dir(ICSP_CLK,true);
    io_dir(ICSP_DAT,true);
    io_wait_us(10);
    io_put(ICSP_MCLR,false);
    io_dir(ICSP_MCLR,true);
    io_wait_us(1000);
    send_bits(ENTRY_KEY,32);
    io_dir(ICSP_DAT,false);
    io_wait_us(2000);
}
icsp_identity icsp_pic16_probe(void) {
    enter_pic16();
    icsp_identity id;
    id.device=read_word(0x8006u)&0x3fffu;
    id.revision=read_word(0x8005u)&0x3fffu;
    leave();
    return id;
}
bool icsp_pic16_confirm(icsp_identity first,icsp_identity second) {
    return first.device==PIC16F18446_ID && second.device==first.device &&
        first.revision==second.revision && (first.revision&0x3000u)==0x2000u;
}

bool icsp_pic16_inspect(icsp_pic16_snapshot *s) {
    enter_pic16();
    s->id.device=read_word(0x8006u)&0x3fffu;
    s->id.revision=read_word(0x8005u)&0x3fffu;
    bool valid=icsp_pic16_confirm(s->id,s->id);
    if (valid) {
        for (unsigned i=0;i<PIC16_CONFIG_COUNT;++i)
            s->config[i]=read_word(0x8007u+i)&0x3fffu;
        for (unsigned i=0;i<DCI_COUNT;++i)
            s->dci[i]=read_word(0x8200u+i)&0x3fffu;
        for (unsigned i=0;i<SAMPLE_WORDS;++i)
            s->flash[i]=read_word(i)&0x3fffu;
        s->last_word=read_word(0x3fffu)&0x3fffu;
    }
    leave();
    return valid;
}

/* DS40001970A table 2-1, section 2.2 and electrical timing:
 * program/erase row max 2.8ms. Use 3ms. Never cross a row boundary.
 * Test explicitly checks all factory config and geometry before touching PFM. */
icsp_test_result icsp_pic16_flash_selftest(void) {
    static const uint16_t geometry[DCI_COUNT]={32,32,512,256,20};
    const uint16_t base=0x3fe0u, last=0x3fffu;
    icsp_test_result r={ICSP_TEST_TARGET,0,0};
    enter_pic16();
    icsp_identity id;
    id.device=read_word(0x8006u)&0x3fffu;
    id.revision=read_word(0x8005u)&0x3fffu;
    if (!icsp_pic16_confirm(id,id)) goto done16;
    for (unsigned i=0;i<PIC16_CONFIG_COUNT;++i) {
        r.address=0x8007u+i; r.actual=read_word(r.address)&0x3fffu;
        if (r.actual!=0x3fffu) goto done16;
    }
    for (unsigned i=0;i<DCI_COUNT;++i) {
        r.address=0x8200u+i; r.actual=read_word(r.address)&0x3fffu;
        if (r.actual!=geometry[i]) goto done16;
    }
    r.status=ICSP_TEST_NOT_BLANK;
    for (uint16_t a=base;a<=last;++a) {
        r.address=a; r.actual=read_word(a)&0x3fffu;
        if (r.actual!=0x3fffu) goto done16;
    }
    /* Fill a full row; use two distinguishable words and all other blank. */
    load_address(base);
    for (unsigned i=0;i<32;++i) {
        uint16_t value=i==0?0x1555u:i==31?0x2aaau:0x3fffu;
        send_bits(i==31?0x00:0x02,8); io_wait_us(GAP_US);
        send_bits((uint32_t)value<<1,24); io_wait_us(GAP_US);
    }
    send_bits(0xe0,8); io_wait_us(3000);
    r.status=ICSP_TEST_WRITE_VERIFY;
    for (uint16_t a=base;a<=last;++a) {
        uint16_t expected=a==base?0x1555u:a==last?0x2aaau:0x3fffu;
        r.address=a; r.actual=read_word(a)&0x3fffu;
        if (r.actual!=expected) goto done16;
    }
    load_address(base);
    send_bits(0xf0,8); io_wait_us(3000);
    r.status=ICSP_TEST_ERASE_VERIFY;
    for (uint16_t a=base;a<=last;++a) {
        r.address=a; r.actual=read_word(a)&0x3fffu;
        if (r.actual!=0x3fffu) goto done16;
    }
    r.status=ICSP_TEST_CONFIG_CHANGED;
    for (unsigned i=0;i<PIC16_CONFIG_COUNT;++i) {
        r.address=0x8007u+i; r.actual=read_word(r.address)&0x3fffu;
        if (r.actual!=0x3fffu) goto done16;
    }
    r.status=ICSP_TEST_OK;
done16:
    leave();
    return r;
}

static uint16_t pic16_read_next(void) {
    send_bits(0xfe,8);
    return (uint16_t)((receive24()>>1)&0x3fffu);
}
static void pic16_latch(uint16_t value,bool next) {
    send_bits(next?0x02:0x00,8); io_wait_us(GAP_US);
    send_bits((uint32_t)value<<1,24); io_wait_us(GAP_US);
}
icsp_image_result icsp_pic16_write_image(const uint16_t *words,const bool *rows,bool erase) {
    icsp_image_result r={IMAGE_EMPTY,0,0,0,0};
    bool write[PIC16_ROWS]={false};
    uint16_t config_before[5];
    static const uint16_t geometry[]={32,32,512,256,20};
    if (!rows[0] || words[0]==0x3fff) return r;
    for (unsigned row=0;row<PIC16_ROWS;++row) if (rows[row])
        for (unsigned i=0;i<PIC16_ROW_WORDS;++i)
            if (words[row*PIC16_ROW_WORDS+i]>0x3fff) return r;
    enter_pic16();
    icsp_identity id;
    id.device=read_word(0x8006)&0x3fff; id.revision=read_word(0x8005)&0x3fff;
    r.status=IMAGE_TARGET;
    if (!icsp_pic16_confirm(id,id)) goto out16;
    for (unsigned i=0;i<5;++i) {
        r.address=0x8200u+i; r.actual=read_word(r.address)&0x3fff; r.expected=geometry[i];
        if (r.actual!=r.expected) goto out16;
    }
    r.status=IMAGE_CONFIG;
    for (unsigned i=0;i<5;++i) {
        r.address=0x8007u+i; r.actual=config_before[i]=read_word(r.address)&0x3fff;
        r.expected=pic16_profile[i];
        if (r.actual!=r.expected && r.actual!=0x3fff) goto out16;
    }
    if (!erase) {
        /* Preflight all image rows before making any change. */
        r.status=IMAGE_CONFLICT;
        for (unsigned row=0;row<PIC16_ROWS;++row) if (rows[row]) {
            bool blank=true,same=true;
            unsigned base=row*PIC16_ROW_WORDS;
            load_address(base);
            for (unsigned i=0;i<PIC16_ROW_WORDS;++i) {
                uint16_t actual=pic16_read_next();
                if (actual!=0x3fff) blank=false;
                if (actual!=words[base+i]) {
                    same=false; r.address=base+i; r.actual=actual; r.expected=words[base+i];
                }
            }
            if (!same && !blank) goto out16;
            write[row]=!same;
        }
    } else {
        /* CP=OFF was checked above. DS40001970A Table 2-2:
         * PC=0x80FE selects user PFM ONLY. PC=0 also erases config! */
        load_address(0x80feu); send_bits(0x18,8); io_wait_us(9000);
        for (unsigned row=0;row<PIC16_ROWS;++row) write[row]=rows[row];
    }
    r.status=IMAGE_VERIFY;
    unsigned programmed_rows=0;
    for (unsigned row=0;row<PIC16_ROWS;++row) if (write[row]) {
        if ((programmed_rows++ & 7u)==0) io_program_progress();
        unsigned base=row*PIC16_ROW_WORDS;
        load_address(base);
        for (unsigned i=0;i<PIC16_ROW_WORDS;++i)
            pic16_latch(words[base+i],i+1<PIC16_ROW_WORDS);
        send_bits(0xe0,8); io_wait_us(3000);
        load_address(base);
        for (unsigned i=0;i<PIC16_ROW_WORDS;++i) {
            r.address=base+i; r.actual=pic16_read_next(); r.expected=words[base+i];
            if (r.actual!=r.expected) goto out16;
            if (r.expected!=0x3fff) ++r.words_written;
        }
    }
    /* Configuration last; only approved words may change, and only from erased. */
    r.status=IMAGE_CONFIG;
    for (unsigned i=0;i<5;++i) if (config_before[i]!=pic16_profile[i]) {
        r.address=0x8007u+i; r.expected=pic16_profile[i];
        load_address(r.address); pic16_latch(r.expected,false);
        send_bits(0xe0,8); io_wait_us(6000);
        r.actual=read_word(r.address)&0x3fff;
        if (r.actual!=r.expected) goto out16;
    }
    /* In erase mode ensure untouched configuration really was preserved. */
    if (erase) for (unsigned i=0;i<5;++i) if (config_before[i]==pic16_profile[i]) {
        r.address=0x8007u+i; r.expected=pic16_profile[i];
        r.actual=read_word(r.address)&0x3fff;
        if (r.actual!=r.expected) goto out16;
    }
    r.status=IMAGE_OK;
out16:
    leave();
    return r;
}

/* All addresses are fixed; no arbitrary command or address input. */
bool icsp_inspect(icsp_snapshot *snapshot) {
    enter();
    snapshot->id.device=read_word(DEVICE_ADDR);
    snapshot->id.revision=read_word(REVISION_ADDR);
    bool valid=snapshot->id.device==PIC18F27Q43_ID &&
        snapshot->id.revision!=0 && snapshot->id.revision!=0xffffu;
    if (valid) {
        /* Configuration bytes are 8-bit; other regions here are words. */
        for (unsigned i=0;i<CONFIG_COUNT;++i)
            snapshot->config[i]=(uint8_t)read_word(0x300000u+i);
        for (unsigned i=0;i<DCI_COUNT;++i)
            snapshot->dci[i]=read_word(0x3c0000u+2u*i);
        for (unsigned i=0;i<SAMPLE_WORDS;++i)
            snapshot->flash[i]=read_word(2u*i);
        snapshot->last_word=read_word(0x1fffeu);
    }
    leave();
    return valid;
}
bool icsp_same_snapshot(const icsp_snapshot *a,const icsp_snapshot *b) {
    if (a->id.device!=b->id.device || a->id.revision!=b->id.revision ||
        a->last_word!=b->last_word) return false;
    for (unsigned i=0;i<CONFIG_COUNT;++i)
        if (a->config[i]!=b->config[i]) return false;
    for (unsigned i=0;i<DCI_COUNT;++i)
        if (a->dci[i]!=b->dci[i]) return false;
    for (unsigned i=0;i<SAMPLE_WORDS;++i)
        if (a->flash[i]!=b->flash[i]) return false;
    return true;
}
bool icsp_geometry_ok(const icsp_snapshot *s) {
    return s->id.device==PIC18F27Q43_ID &&
        s->dci[0]==128 && s->dci[1]==0 && s->dci[2]==512 &&
        s->dci[3]==1024 && s->dci[4]==28;
}

#define TEST_PAGE UINT32_C(0x1ff00)
#define TEST_WORD UINT32_C(0x1fffe)
#define TEST_PATTERN UINT16_C(0xa55a)
static bool factory_target(void) {
    icsp_snapshot s={0};
    s.id.device=read_word(DEVICE_ADDR);
    s.id.revision=read_word(REVISION_ADDR);
    if (s.id.device!=PIC18F27Q43_ID || s.id.revision==0 || s.id.revision==0xffffu) return false;
    for (unsigned i=0;i<CONFIG_COUNT;++i)
        if ((uint8_t)read_word(0x300000u+i)!=0xffu) return false;
    for (unsigned i=0;i<DCI_COUNT;++i)
        s.dci[i]=read_word(0x3c0000u+2u*i);
    return icsp_geometry_ok(&s);
}
static bool check_page(bool patterned,icsp_test_result *r) {
    for (uint32_t address=TEST_PAGE;address<=TEST_WORD;address+=2u) {
        uint16_t actual=read_word(address);
        uint16_t expected=patterned && address==TEST_WORD?TEST_PATTERN:UINT16_MAX;
        if (actual!=expected) {
            r->address=address;
            r->actual=actual;
            return false;
        }
    }
    return true;
}
icsp_test_result icsp_flash_selftest(void) {
    icsp_test_result r={ICSP_TEST_TARGET,0,0};
    enter();
    /* All identity/geometry/config checks in this same ICSP session. */
    if (!factory_target() || !factory_target()) goto done;
    r.status=ICSP_TEST_NOT_BLANK;
    /* Never erase a page containing pre-existing data. */
    if (!check_page(false,&r) || !check_page(false,&r)) goto done;
    load_address(TEST_WORD);
    send_bits(0xc0,8); /* Program Data, no PC increment */
    io_wait_us(GAP_US);
    send_bits((uint32_t)TEST_PATTERN<<1,24);
    io_wait_us(200); /* DS40002079E max PFM T_PINT = 75 us */
    r.status=ICSP_TEST_WRITE_VERIFY;
    if (!check_page(true,&r)) goto done;
    load_address(TEST_PAGE);
    send_bits(0xf0,8); /* Page Erase, no payload */
    io_wait_us(20000); /* DS40002079E max T_ERAS = 11 ms */
    r.status=ICSP_TEST_ERASE_VERIFY;
    if (!check_page(false,&r)) goto done;
    r.status=ICSP_TEST_CONFIG_CHANGED;
    if (!factory_target()) goto done;
    r.status=ICSP_TEST_OK;
    r.address=TEST_WORD;
    r.actual=UINT16_MAX;
done:
    leave();
    return r;
}

/* The first image uses these exact configuration bytes, from XC8 4.00
 * output. Only CONFIG1 and CONFIG5 change from their erased values.
 * Never erase or write any other configuration, EEPROM or ID location. */
static const uint8_t heartbeat_config[CONFIG_COUNT]={
    0x8c,0xff,0xff,0xff,0x9f,0xff,0xff,0xff,0xff,0xff
};
static bool image_target(bool final,icsp_image_result *r) {
    icsp_snapshot s={0};
    s.id.device=read_word(DEVICE_ADDR);
    s.id.revision=read_word(REVISION_ADDR);
    if (s.id.device!=PIC18F27Q43_ID || !s.id.revision || s.id.revision==0xffff) return false;
    for (unsigned i=0;i<DCI_COUNT;++i) s.dci[i]=read_word(0x3c0000u+2u*i);
    if (!icsp_geometry_ok(&s)) return false;
    for (unsigned i=0;i<CONFIG_COUNT;++i) {
        uint8_t actual=(uint8_t)read_word(0x300000u+i);
        if (actual!=heartbeat_config[i] && (final || actual!=0xff)) {
            r->address=0x300000u+i;
            r->actual=actual;
            r->expected=heartbeat_config[i];
            return false;
        }
    }
    return true;
}
static void program_word(uint32_t address,uint16_t value,uint32_t wait) {
    load_address(address);
    send_bits(0xc0,8);
    io_wait_us(GAP_US);
    send_bits((uint32_t)value<<1,24);
    io_wait_us(wait);
}
static bool image_check_word(uint32_t address,uint16_t expected,bool allow_blank,icsp_image_result *r) {
    uint16_t actual=read_word(address);
    if (actual==expected || (allow_blank && actual==0xffff)) return true;
    r->address=address; r->actual=actual; r->expected=expected;
    return false;
}
icsp_image_result icsp_write_image(const uint16_t *words,const bool *pages) {
    icsp_image_result r={IMAGE_EMPTY,0,0,0,0};
    if (!pages[0] || words[0]==0xffff || words[1]==0xffff) return r;
    enter();
    r.status=IMAGE_TARGET;
    if (!image_target(false,&r) || !image_target(false,&r)) goto done;
    r.status=IMAGE_CONFLICT;
    /* Preflight ALL touched pages before sending any write command.
     * Existing bytes must be erased or match this image exactly.
     * No erase operation or general configuration editor in this update. */
    for (unsigned p=0;p<PIC_PAGES;++p) if (pages[p])
        for (unsigned w=0;w<PAGE_WORDS;++w) {
            unsigned i=p*PAGE_WORDS+w;
            if (!image_check_word(i*2u,words[i],true,&r)) goto done;
        }
    r.status=IMAGE_VERIFY;
    for (unsigned p=0;p<PIC_PAGES;++p) if (pages[p]) {
        bool started=false;
        for (unsigned w=0;w<PAGE_WORDS;++w) {
            unsigned i=p*PAGE_WORDS+w;
            uint16_t expected=words[i];
            if (expected==0xffff) continue;
            uint16_t actual=read_word(i*2u);
            if (actual==expected) continue;
            if (actual!=0xffff) {
                r.address=i*2u; r.actual=actual; r.expected=expected; goto done;
            }
            if (!started) { io_program_progress(); started=true; }
            program_word(i*2u,expected,200);
            ++r.words_written;
            if (!image_check_word(i*2u,expected,false,&r)) goto done;
        }
    }
    for (unsigned p=0;p<PIC_PAGES;++p) if (pages[p])
        for (unsigned w=0;w<PAGE_WORDS;++w) {
            unsigned i=p*PAGE_WORDS+w;
            if (!image_check_word(i*2u,words[i],false,&r)) goto done;
        }
    /* Configure the oscillator and watchdog only after flash verifies.
     * Config byte payload uses the low eight bits, same C0 framing.
     * 20 ms is conservative for byte programming. */
    r.status=IMAGE_CONFIG;
    if (!image_target(false,&r)) goto done;
    for (unsigned i=0;i<CONFIG_COUNT;++i) {
        if (heartbeat_config[i]==0xff) continue;
        uint32_t address=0x300000u+i;
        uint8_t actual=(uint8_t)read_word(address);
        if (actual==heartbeat_config[i]) continue;
        if (actual!=0xff) { r.address=address; r.actual=actual; r.expected=heartbeat_config[i]; goto done; }
        program_word(address,heartbeat_config[i],20000);
        actual=(uint8_t)read_word(address);
        if (actual!=heartbeat_config[i]) { r.address=address; r.actual=actual; r.expected=heartbeat_config[i]; goto done; }
    }
    if (!image_target(true,&r)) goto done;
    r.status=IMAGE_OK;
done:
    leave();
    return r;
}

/* DS40002079E Table 3-1: FE reads a PFM word and increments PC by two.
 * Scan only the selected image pages unless full verification requested.
 * Re-load PC on page boundaries, so sparse gaps are never misaddressed. */
static bool verify_flash(const uint16_t *words,const bool *pages,
                         bool blank,bool full,icsp_image_result *r) {
    for (unsigned p=0;p<PIC_PAGES;++p) {
        if (!full && !pages[p]) continue;
        load_address(p*PAGE_WORDS*2u);
        for (unsigned w=0;w<PAGE_WORDS;++w) {
            unsigned i=p*PAGE_WORDS+w;
            uint16_t expected=blank || !pages[p]?UINT16_MAX:words[i];
            send_bits(0xfe,8);
            uint16_t actual=(uint16_t)(receive24()>>1);
            if (actual!=expected) {
                r->address=i*2u; r->actual=actual; r->expected=expected;
                return false;
            }
        }
    }
    return true;
}

icsp_image_result icsp_replace_image(const uint16_t *words,const bool *pages,bool full) {
    icsp_image_result r={IMAGE_EMPTY,0,0,0,0};
    if (!pages[0] || words[0]==0xffff || words[1]==0xffff) return r;
    enter();
    r.status=IMAGE_TARGET;
    /* Require the previously verified, unprotected LVP configuration
     * before any erase. EEPROM/ID/config are not selected for erase. */
    if (!image_target(true,&r) || !image_target(true,&r)) goto done;
    r.status=IMAGE_ERASE;
    load_address(0);
    send_bits(0x18,8);
    io_wait_us(GAP_US);
    send_bits(0x04,24); /* DS40002079E Fig 3-12: selector 0x02 shifted 1 */
    io_wait_us(20000); /* max T_ERAB 11 ms */
    /* Full diagnostic checks the erase before touching any PFM word.
     * Fast replacement relies on the specified bulk erase delay and
     * checks the finished image pages once, including erased gaps. */
    if (full && !verify_flash(words,pages,true,true,&r)) goto done;
    r.status=IMAGE_CONFIG;
    if (!image_target(true,&r)) goto done;
    r.status=IMAGE_VERIFY;
    for (unsigned p=0;p<PIC_PAGES;++p) if (pages[p]) {
        bool started=false;
        for (unsigned w=0;w<PAGE_WORDS;++w) {
            unsigned i=p*PAGE_WORDS+w;
            uint16_t expected=words[i];
            if (expected==0xffff) continue;
            if (!started) { io_program_progress(); started=true; }
            program_word(i*2u,expected,200);
            ++r.words_written;
            if (full && !image_check_word(i*2u,expected,false,&r)) goto done;
        }
    }
    if (!verify_flash(words,pages,false,full,&r)) goto done;
    r.status=IMAGE_CONFIG;
    if (!image_target(true,&r)) goto done;
    r.status=IMAGE_OK;
done:
    leave();
    return r;
}

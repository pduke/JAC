/* JAC - JSON Automation Console | Paul Duke | MIT */
#include "../consoles/Linux/protocol.h"
#include "../libraries/common/jac-client-keywords.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const char *const codes[]={
#define ENTRY(name) JAC_CODE_##name,
    JAC_KEYWORD_LIST(ENTRY)
#undef ENTRY
};
static void roundtrip(const char *verbose,const char *compact) {
    const char *error=NULL;
    char *wire=jac_translate_json(verbose,true,&error);
    assert(wire && !error && !strcmp(wire,compact));
    char *decoded=jac_translate_json(wire,false,&error);
    assert(decoded && !error && !strcmp(decoded,verbose));
    if(strstr(verbose,"\"REQ\":")) {
        cJSON *parsed=jac_parse_request(decoded,&error);
        assert(parsed && !error); cJSON_Delete(parsed);
    }
    cJSON_free(wire); cJSON_free(decoded);
}
static void bad(const char *s,bool encode) {
    const char *error=NULL;
    char *out=jac_translate_json(s,encode,&error);
    assert(!out && error);
}
int main(void) {
    for(size_t i=0;i<sizeof codes/sizeof codes[0];i++) {
        assert(strlen(codes[i])==2 && codes[i][0]>='A' && codes[i][0]<='Z' && codes[i][1]>='A' && codes[i][1]<='Z');
        for(size_t j=0;j<i;j++)assert(strcmp(codes[i],codes[j]));
        assert(strcmp(codes[i],"AN") && strcmp(codes[i],"AY") && strcmp(codes[i],"BZ") && strcmp(codes[i],"MO"));
    }
    roundtrip("{\"REQ\":\"LOGWRITE\",\"TEXT\":\"LW TX π\\n\"}","{\"RQ\":\"LW\",\"TX\":\"LW TX π\\n\"}");
    roundtrip("{\"REP\":\"CONNECT\"}","{\"RP\":\"CN\"}");
    roundtrip("{\"REP\":\"DISCONNECT\"}","{\"RP\":\"DC\"}");
    roundtrip("{\"REQ\":\"DATETIME\",\"TIMEZONE\":\"America/Chicago\"}","{\"RQ\":\"DT\",\"CW\":\"America/Chicago\"}");
    roundtrip("{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"15\",\"HOUR\":\"10\",\"MINUTE\":\"11\",\"SECOND\":\"5\",\"WEEKDAY\":\"2\"}","{\"RP\":\"DT\",\"DH\":\"2026\",\"CA\":\"12\",\"AW\":\"15\",\"BN\":\"10\",\"BY\":\"11\",\"CG\":\"5\",\"DD\":\"2\"}");
    roundtrip("{\"REQ\":\"ADDBUTTON\",\"ID\":\"12\",\"TEXT\":\"RQ FL π\",\"SIZE\":\"LARGE\",\"VALIGN\":\"FILL\",\"FGCOLOR\":\"FFFFFF\",\"BGCOLOR\":\"101B13\"}","{\"RQ\":\"AB\",\"ID\":\"12\",\"TX\":\"RQ FL π\",\"SZ\":\"LG\",\"VA\":\"FL\",\"FG\":\"FFFFFF\",\"BG\":\"101B13\"}");
    roundtrip("{\"REQ\":\"SETSTYLE\",\"ID\":\"12\",\"BORDERCOLOR\":\"DEFAULT\"}","{\"RQ\":\"SS\",\"ID\":\"12\",\"BC\":\"DF\"}");
    roundtrip("{\"REQ\":\"SETTITLE\",\"TITLE\":\"MO\"}","{\"RQ\":\"TT\",\"TI\":\"MO\"}");
    roundtrip("{\"REQ\":\"SETTITLE\",\"TITLE\":\"BM168\"}","{\"RQ\":\"TT\",\"TI\":\"BM168\"}");
    roundtrip("{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"SMALL\"}","{\"RQ\":\"AS\",\"HT\":\"SM\"}");
    roundtrip("{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"2\"}","{\"RQ\":\"AS\",\"HT\":\"2\"}");
    roundtrip("{\"REP\":\"ACTION\",\"ID\":\"42\",\"STATE\":\"OFF\"}","{\"RP\":\"AC\",\"ID\":\"42\",\"SA\":\"OF\"}");
    roundtrip("{\"REP\":\"ACTION\",\"ID\":\"42\",\"TEXT\":\"OF\"}","{\"RP\":\"AC\",\"ID\":\"42\",\"TX\":\"OF\"}");
    roundtrip("{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"LOG\":\"NO\",\"TEXT\":\"PW\\\"\\\\RQ\"}","{\"RQ\":\"AF\",\"ID\":\"7\",\"CZ\":\"PW\",\"LO\":\"NO\",\"TX\":\"PW\\\"\\\\RQ\"}");
    roundtrip("{\"REP\":\"GETCONSOLE\",\"PLATFORM\":\"LINUX\",\"VERSION\":\"1.0\",\"WIDTH\":\"640\",\"HEIGHT\":\"480\"}","{\"RP\":\"BE\",\"CC\":\"LX\",\"DA\":\"1.0\",\"DE\":\"640\",\"HT\":\"480\"}");
    bad("{\"RQ\":\"MO\",\"TI\":\"Old\"}",false);
    bad("{\"RQ\":\"TT\",\"BZ\":\"AN\",\"TI\":\"Old\"}",false);
    bad("{\"REQ\":\"SETMODE\",\"TITLE\":\"Old\"}",true);
    bad("{\"REQ\":\"SETTITLE\",\"MODE\":\"APPLICATION\",\"TITLE\":\"Old\"}",true);
    bad("{\"RQ\":\"ZZ\"}",false);
    bad("{\"REQ\":\"BLANK\"}",false);
    bad("{\"RQ\":\"AO\",\"ZZ\":\"x\"}",false);
    bad("{\"RQ\":\"AO\",\"RQ\":\"DT\"}",false);
    bad("{\"RQ\":\"AO\",\"ID\":1}",false);
    bad("{\"RQ\":\"AO\",\"TX\":\"\\u0000\"}",false);
    bad("{\"RQ\":\"AO\"}garbage",false);
    bad("{\"REQ\":\"NONEXISTENT\"}",true);
    /* Local test commands remain verbose and ordinary direction checks remain. */
    const char *err=NULL;
    cJSON *o=jac_parse_request("{\"REQ\":\"BLANK\"}",&err);assert(o&&!err);cJSON_Delete(o);
    assert(!jac_parse_request("{\"REP\":\"CONNECT\"}",&err)&&err);
    printf("Compact console round trips, malformed input and %zu unique codes passed\n",sizeof codes/sizeof codes[0]);
    return 0;
}

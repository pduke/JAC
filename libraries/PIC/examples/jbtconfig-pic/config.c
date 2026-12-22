/* JAC - Paul Duke - MIT. HC-06 Linvor and HC-05 AT setup. */
#include "config.h"
#include <string.h>
#include <stdio.h>

static const uint32_t rates[] = {
    9600, 38400, 115200, 19200, 57600, 4800, 2400, 1200, 230400, 460800
};
static char response[BT_RESPONSE_SIZE], command[40];
static bool exact(const char *cmd, const char *expected)
{
    return bt_exchange(cmd,response) && strcmp(response,expected)==0;
}
/* Match whole response lines rather than arbitrary substrings. */
static bool line(const char *s, const char *expected)
{
    size_t n=strlen(expected);
    while (*s) {
        while (*s=='\r' || *s=='\n') ++s;
        if (!*s) break;
        const char *end=s;
        while (*end && *end!='\r' && *end!='\n') ++end;
        if ((size_t)(end-s)==n && strncmp(s,expected,n)==0) return true;
        s=end;
    }
    return false;
}
static bool hc05_query(const char *cmd, const char *expected)
{
    return bt_exchange(cmd,response) && line(response,expected) && line(response,"OK");
}
static bool hc05_ok(const char *cmd)
{
    return bt_exchange(cmd,response) && line(response,"OK");
}
static bool linvor_version(void)
{
    return bt_exchange("AT+VERSION",response) &&
        strncmp(response,"OKlinvorV",9)==0 &&
        response[9]>='0' && response[9]<='9';
}
static bool hc05_version(void)
{
    return hc05_ok("AT+VERSION?\r\n") &&
        strncmp(response,"+VERSION:",9)==0 && response[9]!='\r' &&
        response[9]!='\n' && response[9]!=0;
}
static bool configure_linvor(uint32_t baud)
{
    /* Linvor has no read-back command for its name. Require its
     * documented acknowledgement and verify UART/version afterwards. */
    snprintf(command,sizeof command,"AT+NAME%s",BT_NAME);
    if (!exact(command,"OKsetname")) return false;
    if (baud!=BT_BAUD) {
        const char *code=0;
        switch (BT_BAUD) {
        case 1200: code="1"; break; case 2400: code="2"; break;
        case 4800: code="3"; break; case 9600: code="4"; break;
        case 19200: code="5"; break; case 38400: code="6"; break;
        case 57600: code="7"; break; case 115200: code="8"; break;
        case 230400: code="9"; break; case 460800: code="A"; break;
        default: return false;
        }
        snprintf(command,sizeof command,"AT+BAUD%s",code);
        /* The reply can be sent at either baud; read-back communication
         * at the requested rate is authoritative. Never repeat a write. */
        (void)bt_exchange(command,response);
        bt_set_baud(BT_BAUD);
    }
    return exact("AT","OK") && linvor_version();
}
static bool configure_hc05(void)
{
    if (!hc05_query("AT+ROLE?\r\n","+ROLE:0")) {
        if (!hc05_ok("AT+ROLE=0\r\n") ||
            !hc05_query("AT+ROLE?\r\n","+ROLE:0")) return false;
    }
    snprintf(command,sizeof command,"AT+NAME=%s\r\n",BT_NAME);
    if (!hc05_ok(command)) return false;
    snprintf(command,sizeof command,"+NAME:%s",BT_NAME);
    if (!hc05_query("AT+NAME?\r\n",command)) return false;
    snprintf(command,sizeof command,"+UART:%lu,0,0",(unsigned long)BT_BAUD);
    if (!hc05_query("AT+UART?\r\n",command)) {
        snprintf(command,sizeof command,"AT+UART=%lu,0,0\r\n",(unsigned long)BT_BAUD);
        if (!hc05_ok(command)) return false;
        snprintf(command,sizeof command,"+UART:%lu,0,0",(unsigned long)BT_BAUD);
        if (!hc05_query("AT+UART?\r\n",command)) return false;
    }
    /* Full AT mode remains at its command baud, not the data-mode baud. */
    return hc05_ok("AT\r\n");
}
bool bt_configure(void)
{
    bool ok=false;
    unsigned i;
    bt_status(BT_SEARCH);
    for (i=0;i<sizeof rates/sizeof rates[0];++i) {
        bt_set_baud(rates[i]);
        if (exact("AT","OK") && linvor_version()) {
            bt_status(BT_CONFIGURE);
            ok=configure_linvor(rates[i]);
            break;
        }
        /* Complete any delimiterless AT probe still pending, then probe
         * the HC-05 CR/LF dialect. No write before version identification. */
        (void)bt_exchange("\r\n",response);
        if (hc05_ok("AT\r\n") && hc05_version()) {
            bt_status(BT_CONFIGURE);
            ok=configure_hc05();
            break;
        }
    }
    bt_status(ok?BT_SUCCESS:BT_FAILURE);
    return ok;
}

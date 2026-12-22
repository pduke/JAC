/* JAC - Paul Duke - MIT. Simulated AT modules and guard-path tests. */
#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum Module { LINVOR, HC05, UNKNOWN, ABSENT };
static enum Module module;
static uint32_t module_baud, host_baud;
static unsigned writes, baud_writes, scans, name_writes;
static bool name_ok, baud_ok, role_slave, data_set;
static bool name_fails, baud_fails, verification_fails;
static BtStatus last_status;
static void reset(enum Module kind,uint32_t baud)
{
    module=kind; module_baud=baud; host_baud=0;
    writes=baud_writes=scans=name_writes=0;
    name_ok=baud_ok=role_slave=data_set=false;
    name_fails=baud_fails=verification_fails=false;
    last_status=BT_FAILURE;
}
void bt_set_baud(uint32_t baud) { host_baud=baud; ++scans; }
void bt_status(BtStatus status) { last_status=status; }
bool bt_exchange(const char *cmd,char response[BT_RESPONSE_SIZE])
{
    const char *reply="";
    bool write=(strncmp(cmd,"AT+NAME",7)==0 && strcmp(cmd,"AT+NAME?\r\n")) ||
        strncmp(cmd,"AT+BAUD",7)==0 ||
        strncmp(cmd,"AT+UART=",8)==0 ||
        strncmp(cmd,"AT+ROLE=",8)==0;
    if (write) ++writes;
    response[0]=0;
    if (host_baud!=module_baud || module==ABSENT) return true;
    if (module==LINVOR) {
        if (!strcmp(cmd,"AT")) reply=verification_fails&&name_ok?"":"OK";
        else if (!strcmp(cmd,"AT+VERSION")) reply="OKlinvorV1.5";
        else if (!strcmp(cmd,"AT+NAME" BT_NAME)) {
            ++name_writes;
            if (!name_fails) { name_ok=true; reply="OKsetname"; }
        } else if (!strcmp(cmd,"AT+BAUD8")) {
            ++baud_writes;
            if (!baud_fails) { module_baud=BT_BAUD; baud_ok=true; }
            /* Simulate acknowledgement lost due to rate switch. */
        }
    } else if (module==HC05) {
        if (!strcmp(cmd,"AT\r\n")) reply="OK\r\n";
        else if (!strcmp(cmd,"AT+VERSION?\r\n")) reply="+VERSION:2.0-20100601\r\nOK\r\n";
        else if (!strcmp(cmd,"AT+ROLE?\r\n")) reply=role_slave?"+ROLE:0\r\nOK\r\n":"+ROLE:1\r\nOK\r\n";
        else if (!strcmp(cmd,"AT+ROLE=0\r\n")) { role_slave=true; reply="OK\r\n"; }
        else if (!strcmp(cmd,"AT+NAME=" BT_NAME "\r\n")) { ++name_writes; name_ok=true; reply="OK\r\n"; }
        else if (!strcmp(cmd,"AT+NAME?\r\n")) reply=verification_fails?"+NAME:wrong\r\nOK\r\n":"+NAME:" BT_NAME "\r\nOK\r\n";
        else if (!strcmp(cmd,"AT+UART?\r\n")) reply=data_set?"+UART:115200,0,0\r\nOK\r\n":"+UART:9600,0,0\r\nOK\r\n";
        else if (!strcmp(cmd,"AT+UART=115200,0,0\r\n")) { ++baud_writes; data_set=true; reply="OK\r\n"; }
    } else if (module==UNKNOWN) {
        if (!strcmp(cmd,"AT") || !strcmp(cmd,"AT\r\n")) reply="OK";
        else if (!strcmp(cmd,"AT+VERSION")) reply="OKunknown";
    }
    strcpy(response,reply);
    return true;
}
int main(void)
{
    reset(LINVOR,9600);
    assert(bt_configure() && last_status==BT_SUCCESS);
    assert(writes==2 && name_ok && baud_ok && host_baud==115200 && module_baud==115200);
    reset(LINVOR,57600);
    assert(bt_configure() && scans>2 && baud_writes==1);
    reset(LINVOR,115200);
    assert(bt_configure() && writes==1 && baud_writes==0);
    reset(LINVOR,9600); name_fails=true;
    assert(!bt_configure() && writes==1 && baud_writes==0 && last_status==BT_FAILURE);
    reset(LINVOR,9600); baud_fails=true;
    assert(!bt_configure() && writes==2 && baud_writes==1);
    reset(LINVOR,9600); verification_fails=true;
    assert(!bt_configure() && last_status==BT_FAILURE);
    reset(HC05,38400);
    assert(bt_configure() && role_slave && name_ok && data_set && host_baud==38400);
    assert(writes==3 && baud_writes==1);
    reset(HC05,38400); role_slave=true; data_set=true;
    assert(bt_configure() && writes==1 && baud_writes==0);
    reset(HC05,38400); verification_fails=true;
    assert(!bt_configure() && baud_writes==0 && last_status==BT_FAILURE);
    reset(UNKNOWN,9600);
    assert(!bt_configure() && writes==0 && last_status==BT_FAILURE);
    reset(ABSENT,9600);
    assert(!bt_configure() && writes==0 && last_status==BT_FAILURE);
    puts("jbtconfig-pic: dialect recognition, scan, name/baud setup, read-back, unknown module and failure paths passed");
}

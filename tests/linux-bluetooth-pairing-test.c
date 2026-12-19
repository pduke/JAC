/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
#include "../consoles/Linux/bluetooth-pairing.h"
#include <assert.h>
#include <stdio.h>

static unsigned checks;
#define CHECK(x) do { assert(x); ++checks; } while (0)

int main(void)
{
    CHECK(jac_bt_prompt("RequestPinCode")==JAC_BT_PROMPT_PIN);
    CHECK(jac_bt_prompt("RequestPasskey")==JAC_BT_PROMPT_PASSKEY);
    CHECK(jac_bt_prompt("RequestConfirmation")==JAC_BT_PROMPT_CONFIRM);
    CHECK(jac_bt_prompt("RequestAuthorization")==JAC_BT_PROMPT_AUTHORIZE);
    CHECK(jac_bt_prompt("DisplayPinCode")==JAC_BT_PROMPT_NONE);
    CHECK(jac_bt_prompt("Cancel")==JAC_BT_PROMPT_NONE);
    CHECK(jac_bt_prompt("Release")==JAC_BT_PROMPT_NONE);
    CHECK(jac_bt_prompt("Unexpected")==JAC_BT_PROMPT_NONE);
    CHECK(jac_bt_prompt(NULL)==JAC_BT_PROMPT_NONE);
    CHECK(!strcmp(jac_bt_agent_capability(true),"KeyboardOnly"));
    CHECK(!strcmp(jac_bt_agent_capability(false),"DisplayYesNo"));

    CHECK(jac_bt_pin_valid("1234"));
    CHECK(jac_bt_pin_valid("0000"));
    CHECK(jac_bt_pin_valid("0"));
    CHECK(jac_bt_pin_valid("Abcd1234"));
    CHECK(jac_bt_pin_valid("1234567890123456"));
    CHECK(!jac_bt_pin_valid("12345678901234567"));
    CHECK(!jac_bt_pin_valid(""));
    CHECK(!jac_bt_pin_valid(NULL));

    uint32_t value=789123;
    CHECK(jac_bt_passkey_value("000000",&value)&&value==0);
    CHECK(jac_bt_passkey_value("000123",&value)&&value==123);
    CHECK(jac_bt_passkey_value("123456",&value)&&value==123456);
    CHECK(jac_bt_passkey_value("999999",&value)&&value==999999);
    CHECK(!jac_bt_passkey_value("1234",&value)&&value==999999);
    CHECK(!jac_bt_passkey_value("1234567",&value));
    CHECK(!jac_bt_passkey_value("1a3456",&value));
    CHECK(!jac_bt_passkey_value("-12345",&value));
    CHECK(!jac_bt_passkey_value(" 12345",&value));
    CHECK(!jac_bt_passkey_value("",&value));
    CHECK(!jac_bt_passkey_value(NULL,&value));
    CHECK(!jac_bt_passkey_value("123456",NULL));
    CHECK(jac_bt_pair_state(false,true,true,true)==JAC_BT_PAIR_INVALID);
    CHECK(jac_bt_pair_state(true,false,true,true)==JAC_BT_PAIR_CHECKING);
    CHECK(jac_bt_pair_state(true,true,false,true)==JAC_BT_PAIR_UNAVAILABLE);
    CHECK(jac_bt_pair_state(true,true,true,false)==JAC_BT_PAIR_UNPAIRED);
    CHECK(jac_bt_pair_state(true,true,true,true)==JAC_BT_PAIR_PAIRED);
    CHECK(!jac_bt_connect_allowed(JAC_BT_PAIR_INVALID));
    CHECK(!jac_bt_connect_allowed(JAC_BT_PAIR_CHECKING));
    CHECK(!jac_bt_connect_allowed(JAC_BT_PAIR_UNAVAILABLE));
    CHECK(!jac_bt_connect_allowed(JAC_BT_PAIR_UNPAIRED));
    CHECK(jac_bt_connect_allowed(JAC_BT_PAIR_PAIRED));
    printf("Linux Bluetooth pairing helpers: %u checks passed.\n",checks);
    return 0;
}

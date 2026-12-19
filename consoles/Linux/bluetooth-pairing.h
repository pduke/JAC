/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19
 * Pure helpers for BlueZ pairing prompt selection and input validation.
 */
#ifndef JAC_BLUETOOTH_PAIRING_H
#define JAC_BLUETOOTH_PAIRING_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef enum {
    JAC_BT_PAIR_INVALID, JAC_BT_PAIR_CHECKING, JAC_BT_PAIR_UNAVAILABLE,
    JAC_BT_PAIR_UNPAIRED, JAC_BT_PAIR_PAIRED
} JacBtPairState;

/* Fail closed when the current adapter or bond cannot be established. */
static inline JacBtPairState jac_bt_pair_state(bool valid,bool ready,bool powered,bool paired)
{
    if(!valid)return JAC_BT_PAIR_INVALID;
    if(!ready)return JAC_BT_PAIR_CHECKING;
    if(!powered)return JAC_BT_PAIR_UNAVAILABLE;
    return paired?JAC_BT_PAIR_PAIRED:JAC_BT_PAIR_UNPAIRED;
}
static inline bool jac_bt_connect_allowed(JacBtPairState state)
{
    return state==JAC_BT_PAIR_PAIRED;
}

typedef enum {
    JAC_BT_PROMPT_NONE, JAC_BT_PROMPT_PIN, JAC_BT_PROMPT_PASSKEY,
    JAC_BT_PROMPT_CONFIRM, JAC_BT_PROMPT_AUTHORIZE
} JacBtPrompt;

static inline JacBtPrompt jac_bt_prompt(const char *method)
{
    if (!method) return JAC_BT_PROMPT_NONE;
    if (!strcmp(method,"RequestPinCode")) return JAC_BT_PROMPT_PIN;
    if (!strcmp(method,"RequestPasskey")) return JAC_BT_PROMPT_PASSKEY;
    if (!strcmp(method,"RequestConfirmation")) return JAC_BT_PROMPT_CONFIRM;
    if (!strcmp(method,"RequestAuthorization")) return JAC_BT_PROMPT_AUTHORIZE;
    return JAC_BT_PROMPT_NONE;
}

/* Use the same proven agent capability as before for modern peers, and
 * the KeyboardOnly capability for devices indicating legacy pairing.
 * The received Agent1 method, not this hint, determines the actual UI.
 */
static inline const char *jac_bt_agent_capability(bool legacy)
{
    return legacy ? "KeyboardOnly" : "DisplayYesNo";
}

/* Legacy PIN is a string (leading zeros significant), at most 16 bytes.
 * GTK supplies valid UTF-8. Do not trim, parse as a number or auto-fill.
 */
static inline bool jac_bt_pin_valid(const char *pin)
{
    return pin && *pin && strlen(pin)<=16;
}

/* SSP passkey is a uint32 in BlueZ, represented to an operator by six digits. */
static inline bool jac_bt_passkey_value(const char *text, uint32_t *value)
{
    if (!text || strlen(text)!=6 || !value) return false;
    uint32_t n=0;
    for (size_t i=0;i<6;i++) {
        if (text[i]<'0' || text[i]>'9') return false;
        n=n*10u+(uint32_t)(text[i]-'0');
    }
    *value=n;
    return true;
}
#endif

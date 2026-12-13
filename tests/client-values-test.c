/* JAC - JSON Automation Console
 * Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include <assert.h>
#include <stdio.h>

#define CHECK(name) assert(jac_value_is(#name, JAC_##name))
int main(void) {
    CHECK(LEFT); CHECK(CENTER); CHECK(RIGHT);
    CHECK(TOP); CHECK(BOTTOM); CHECK(FILL);
    CHECK(SMALL); CHECK(MEDIUM); CHECK(LARGE);
    CHECK(ON); CHECK(OFF); CHECK(YES); CHECK(NO);
    CHECK(TEXT_NORMAL); CHECK(TEXT_UPPER); CHECK(INTEGER);
    CHECK(SIGNED_INTEGER); CHECK(DECIMAL); CHECK(SIGNED_DECIMAL);
    CHECK(PASSWORD); CHECK(CIRCLE); CHECK(BOX);
    CHECK(HORIZONTAL); CHECK(VERTICAL);
    CHECK(APPLICATION); CHECK(DEVELOPMENT); CHECK(DEFAULT);
    assert(!jac_value_is("on", JAC_ON));
    assert(!jac_value_is("ONx", JAC_ON));
    assert(!jac_value_is("", JAC_ON));
    assert(!jac_value_is(NULL, JAC_ON));
    assert(!jac_value_is("ON", NULL));
    puts("All 27 shared protocol values and comparison checks passed.");
    return 0;
}

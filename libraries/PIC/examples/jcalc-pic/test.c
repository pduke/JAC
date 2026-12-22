/* JAC - JSON Automation Console
 * File: test.c
 * Description: Host regression tests for calculator engine.
 * Author: Paul Duke
 * Created: 2026-12-13
 * SPDX-License-Identifier: MIT
 */
#include "calculator.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#include "benchmark-pi.h"
int main(void) {
    Calculator c = {0};
    calc_key(&c,2); calc_key(&c,K_ADD); calc_key(&c,3); calc_key(&c,K_MUL); calc_key(&c,4); calc_key(&c,K_EQ);
    assert(c.value==20);
    calc_key(&c,K_CLEAR); calc_key(&c,3); calc_key(&c,0); calc_key(&c,K_SIN); assert(fabs(c.value-0.5)<1e-6);
    calc_key(&c,K_CLEAR); calc_key(&c,8); calc_key(&c,K_DIV); calc_key(&c,0); calc_key(&c,K_EQ); assert(c.error);
    calc_key(&c,2); assert(!c.error && c.value==2);
    calc_key(&c,K_DOT); calc_key(&c,5); calc_key(&c,K_SIGN); assert(c.value==-2.5);
    calc_key(&c,K_DEL); assert(c.value==-2);
    calc_key(&c,K_CLEAR); calc_key(&c,2); calc_key(&c,K_POWER); calc_key(&c,3); calc_key(&c,K_EQ); assert(c.value==8);
    calc_key(&c,K_CLEAR); calc_key(&c,2); calc_key(&c,K_ADD); calc_key(&c,K_SUB); calc_key(&c,1); calc_key(&c,K_EQ); assert(c.value==1);
    calc_key(&c,K_MODE); calc_key(&c,K_CLEAR); assert(c.radians); calc_key(&c,K_PI); calc_key(&c,K_COS); assert(fabs(c.value+1)<1e-6);
    calc_key(&c,K_MODE); calc_key(&c,K_CLEAR);
    assert(!calc_key(&c,1)); assert(calc_key(&c,K_ASIN)); assert(fabs(c.value-90)<1e-6);
    calc_key(&c,K_CLEAR); calc_key(&c,8); calc_key(&c,K_SIGN); assert(calc_key(&c,K_CBRT)); assert(fabs(c.value+2)<1e-6);
    assert(calc_key(&c,K_ABS)); assert(fabs(c.value-2)<1e-6);
    assert(calc_key(&c,K_MPLUS)); assert(!calc_key(&c,K_CLEAR)); assert(!calc_key(&c,K_MR)); assert(fabs(c.value-2)<1e-6);
    assert(calc_key(&c,K_EXP10)); assert(fabs(c.value-100)<1e-5);
    calc_key(&c,K_CLEAR); calc_key(&c,2); assert(!calc_key(&c,K_ADD)); calc_key(&c,3); assert(calc_key(&c,K_EQ)); assert(c.value==5);
    assert(!calc_key(&c,K_EQ));
    calc_key(&c,K_CLEAR); calc_key(&c,2); calc_key(&c,K_DOT); calc_key(&c,5);
    calc_key(&c,K_EE); calc_key(&c,3); assert(c.value==2500);
    calc_key(&c,K_SIGN); assert(fabs(c.value-0.0025)<1e-9);
    calc_key(&c,K_DOT); assert(fabs(c.value-0.0025)<1e-9);
    calc_key(&c,K_SIGN); assert(c.value==2500);
    calc_key(&c,K_DEL); assert(c.value==2.5);
    calc_key(&c,2); calc_key(&c,K_MUL); calc_key(&c,2); calc_key(&c,K_EQ); assert(c.value==500);
    calc_key(&c,K_CLEAR); calc_key(&c,1); calc_key(&c,K_SIGN); calc_key(&c,K_SQRT); assert(c.error);
    calc_key(&c,K_CLEAR); calc_key(&c,K_LN); assert(c.error);
    calc_key(&c,K_CLEAR); calc_key(&c,K_RECIP); assert(c.error);
    calc_key(&c,K_CLEAR); calc_key(&c,2); calc_key(&c,K_ACOS); assert(c.error);
    const char *known="3.14159265358979323846264338327950288419716939937510";
    uint16_t work[PI_WORK]; char result[PI_MAX+3];
    const uint8_t lengths[]={10,25,50};
    for (unsigned i=0;i<sizeof lengths;++i) {
        uint8_t n=lengths[i]; memset(result,0x55,sizeof result);
        pi_compute(n,work,result);
        assert(strlen(result)==n+2U);
        assert(!strncmp(result,known,n+2U));
    }
    return 0;
}

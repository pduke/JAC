/* JAC - JSON Automation Console
 * File: benchmark-pi.h
 * Description: Fixed-width decimal pi spigot, shared by calculator targets.
 * Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#ifndef BENCHMARK_PI_H
#define BENCHMARK_PI_H
#include <stdint.h>
#define PI_MAX 50
#define PI_WORK ((PI_MAX+7)*10/3+1)
/* Only the three tested lengths are exposed by the UI. Five extra
 * decimal iterations protect against deferred carry at the cutoff.
 * out has PI_MAX+3 bytes; work has PI_WORK uint16_t elements.
 */
static void pi_emit(char *out, uint8_t digits, uint8_t *pos, uint8_t digit) {
    uint8_t p = (*pos)++;
    if (p == 1) { out[0] = '0'+digit; out[1]='.'; }
    else if (p > 1 && p <= digits+1) out[p]='0'+digit;
}
static void pi_compute(uint8_t digits, uint16_t *work, char *out) {
    uint8_t pos=0, pred=0, nines=0;
    uint16_t len=(uint16_t)(digits+7)*10/3+1;
    for (uint16_t i=0;i<len;++i) work[i]=2;
    for (uint8_t j=0;j<digits+6;++j) {
        uint16_t q=0;
        for (uint16_t i=len;i>0;--i) {
            uint16_t x=10U*work[i-1]+q*i, d=2U*i-1;
            q=x/d; work[i-1]=x-q*d;
        }
        work[0]=q%10; q/=10;
        if (q==9) ++nines;
        else {
            pi_emit(out,digits,&pos,pred+(q==10));
            while (nines) { pi_emit(out,digits,&pos,q==10?0:9); --nines; }
            pred=q==10?0:q;
        }
    }
    out[digits+2]=0;
}
#endif

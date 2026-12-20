/* JAC - JSON Automation Console
 * File: platform.h | Description: Runtime Linux hardware and timer information.
 * Author: Paul Duke | SPDX-License-Identifier: MIT
 */
#ifndef CALC_PLATFORM_H
#define CALC_PLATFORM_H
#include <stdint.h>
typedef struct {
    char model[160], cpu[160], arch[64], os[160], title[80];
    char clock[80], maximum[80], ram[64], cores[32], resolution[64], fp[64];
} Platform;
void platform_read(Platform *p);
uint64_t timer_ns(void);
#endif

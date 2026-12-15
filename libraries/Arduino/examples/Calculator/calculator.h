/* JAC - JSON Automation Console
 * File: calculator.h
 * Description: Portable immediate-execution calculator state and keys.
 * Author: Paul Duke
 * Created: 2026-12-13
 * SPDX-License-Identifier: MIT
 */
#ifndef CALCULATOR_H
#define CALCULATOR_H
#include <stdbool.h>
#include <stdint.h>
enum { K_DOT=10, K_SIGN, K_DEL, K_CLEAR, K_ADD, K_SUB, K_MUL, K_DIV,
       K_EQ, K_SIN, K_COS, K_TAN, K_SQRT, K_SQUARE, K_LN, K_LOG,
       K_PI, K_MODE, K_RECIP, K_POWER, K_ASIN, K_ACOS, K_ATAN, K_EXP, K_EXP10,
       K_CBRT, K_ABS, K_MC, K_MR, K_MPLUS, K_MMINUS, K_EE, K_INFO };
typedef struct {
    double value, lhs, memory;
    char entry[16];
    uint8_t op, len;
    bool entering, have_rhs, error, radians;
} Calculator;
bool calc_key(Calculator *c, uint8_t key);
#endif

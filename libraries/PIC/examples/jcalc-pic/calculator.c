/* JAC - JSON Automation Console
 * File: calculator.c
 * Description: Portable immediate-execution calculator engine.
 * Author: Paul Duke
 * Created: 2026-12-13
 * SPDX-License-Identifier: MIT
 */
#include "calculator.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265358979323846
static void clear(Calculator *c) {
    bool radians = c->radians;
    double memory = c->memory;
    memset(c, 0, sizeof *c);
    c->radians = radians;
    c->memory = memory;
}
static void finish(Calculator *c, double n) {
    c->value = n;
    c->entering = false;
    c->have_rhs = true;
    c->len = 0;
    c->error = !isfinite(n);
}
static void binary(Calculator *c) {
    double a = c->lhs, b = c->value, n = b;
    switch (c->op) {
    case K_ADD: n = a+b; break;
    case K_SUB: n = a-b; break;
    case K_MUL: n = a*b; break;
    case K_DIV: if (b == 0) { c->error = true; return; } n = a/b; break;
    case K_POWER: if ((a < 0 && floor(b) != b) || (a == 0 && b < 0)) { c->error = true; return; } n = pow(a,b); break;
    }
    finish(c,n);
}
static void entry_value(Calculator *c) {
    c->entry[c->len] = 0;
    char *e = strchr(c->entry,'e');
    if (e && (!e[1] || (e[1]=='-' && !e[2]))) {
        *e = 0; c->value = strtod(c->entry, NULL); *e = 'e';
    } else c->value = strtod(c->entry, NULL);
    c->have_rhs = true;
}
bool calc_key(Calculator *c, uint8_t k) {
    if (k == K_CLEAR) { clear(c); return false; }
    if (k == K_MODE) { c->radians = !c->radians; return false; }
    if (c->error) {
        if (k <= K_DOT) clear(c); else return false;
    }
    if (k == K_EE) {
        if (c->entering && !strchr(c->entry,'e') && c->len < sizeof c->entry-2) {
            c->entry[c->len++] = 'e'; entry_value(c);
        }
        return false;
    }
    if (k <= K_DOT) {
        if (!c->entering) { c->len = 0; c->entry[0] = 0; c->entering = true; }
        if (k == K_DOT) {
            if (strchr(c->entry,'.') || strchr(c->entry,'e')) return false;
            if (!c->len) c->entry[c->len++] = '0';
        } else if (c->len == 1 && c->entry[0] == '0') c->len = 0;
        if (c->len < sizeof c->entry-1) c->entry[c->len++] = k == K_DOT ? '.' : (char)('0'+k);
        entry_value(c); return false;
    }
    if (k == K_DEL) {
        if (c->entering && c->len) {
            --c->len;
            if (c->len == 1 && c->entry[0] == '-') c->len = 0;
            if (!c->len) c->entry[c->len++] = '0';
            entry_value(c);
        }
        return false;
    }
    if (k == K_SIGN && c->entering) {
        char *e = strchr(c->entry,'e');
        if (e) {
            ++e;
            if (*e == '-') { memmove(e,e+1,strlen(e)); --c->len; }
            else if (c->len < sizeof c->entry-1) { memmove(e+1,e,strlen(e)+1); *e='-'; ++c->len; }
            entry_value(c); return false;
        }
        if (c->entry[0] == '-') { memmove(c->entry,c->entry+1,c->len); --c->len; }
        else if (c->len < sizeof c->entry-1) { memmove(c->entry+1,c->entry,c->len+1); c->entry[0]='-'; ++c->len; }
        entry_value(c); return false;
    }
    if (!isfinite(c->value)) { c->error = true; return false; }
    if ((k >= K_ADD && k <= K_DIV) || k == K_POWER || k == K_EQ) {
        bool calculated = c->op && c->have_rhs;
        if (calculated) binary(c);
        if (c->error) return calculated;
        c->lhs = c->value; c->op = k == K_EQ ? 0 : k;
        c->entering = false; c->have_rhs = false; return calculated;
    }
    double n = c->value;
    double angle;
    if (k == K_MC) { c->memory = 0; return false; }
    if (k == K_MR) { finish(c,c->memory); return false; }
    if (k == K_MPLUS) { c->memory += n; return true; }
    if (k == K_MMINUS) { c->memory -= n; return true; }
    angle = n;
    if (k == K_SIN || k == K_COS || k == K_TAN)
        angle = c->radians ? n : n*(PI/180.0);
    switch (k) {
    case K_SIGN: n = -n; break;
    case K_SIN: n = sin(angle); break;
    case K_COS: n = cos(angle); break;
    case K_TAN: n = tan(angle); break;
    case K_SQRT: if (n < 0) { c->error = true; return true; } n = sqrt(n); break;
    case K_SQUARE: n *= n; break;
    case K_LN: if (n <= 0) { c->error = true; return true; } n = log(n); break;
    case K_LOG: if (n <= 0) { c->error = true; return true; } n = log10(n); break;
    case K_PI: finish(c,PI); return false;
    case K_ASIN: if (fabs(n) > 1) { c->error = true; return true; } n = asin(n); if (!c->radians) n *= 180.0/PI; break;
    case K_ACOS: if (fabs(n) > 1) { c->error = true; return true; } n = acos(n); if (!c->radians) n *= 180.0/PI; break;
    case K_ATAN: n = atan(n); if (!c->radians) n *= 180.0/PI; break;
    case K_EXP: n = exp(n); break;
    case K_EXP10: n = pow(10.0,n); break;
    case K_CBRT: n = n < 0 ? -pow(-n,1.0/3.0) : pow(n,1.0/3.0); break;
    case K_ABS: n = fabs(n); break;
    case K_RECIP: if (n == 0) { c->error = true; return true; } n = 1/n; break;
    default: return false;
    }
    finish(c,n);
    return k != K_SIGN;
}

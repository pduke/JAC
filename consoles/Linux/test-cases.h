/*
 * JAC - JSON Automation Console
 *
 * File:        test-cases.h
 * Description: Built-in manual protocol test requests.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef JAC_TEST_CASES_H
#define JAC_TEST_CASES_H
typedef struct {
    const char *name;
    const char *const *paint;
    const char *const *requests;
} JacTestSuite;

static const char *const suite_0_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"JAC display test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDLINE\",\"HEIGHT\":\"2\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Temperature: \"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"10\",\"TEXT\":\"72 F\"}",
    "{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"SMALL\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Ready\",\"SIZE\":\"SMALL\"}",
    NULL
};
static const char *const suite_0_requests[] = {
    "{\"REQ\":\"SETTEXT\",\"ID\":\"10\",\"TEXT\":\"73 F\"}",
    "{\"REQ\":\"SETTEXT\",\"ID\":\"99\",\"TEXT\":\"missing\"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"10\",\"TEXT\":\"duplicate\"}",
    "{\"REQ\":\"ADDTEXT\",\"SIZE\":\"HUGE\"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":10}",
    "{\"REQ\":\"BLANK\",\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"JAC display test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDLINE\",\"HEIGHT\":\"2\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Temperature: \"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"10\",\"TEXT\":\"72 F\"}",
    "{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"SMALL\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Ready\",\"SIZE\":\"SMALL\"}",
    NULL
};
static const char *const suite_1_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Switch and Checkbox Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"2\",\"TEXT\":\"Red\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"3\",\"TEXT\":\"Green\",\"STATE\":\"ON\"}",
    NULL
};
static const char *const suite_1_requests[] = {
    "{\"REQ\":\"SETSWITCH\",\"ID\":\"1\",\"STATE\":\"OFF\"}",
    "{\"REQ\":\"SETCHECK\",\"ID\":\"2\",\"STATE\":\"OFF\"}",
    "{\"REQ\":\"GETSWITCH\",\"ID\":\"1\"}",
    "{\"REQ\":\"GETCHECK\",\"ID\":\"2\"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"1\",\"TEXT\":\"Duplicate\"}",
    "{\"REQ\":\"GETCHECK\",\"ID\":\"99\"}",
    "{\"REQ\":\"SETTEXT\",\"ID\":\"1\",\"TEXT\":\"Wrong type\"}",
    "{\"REQ\":\"SETSWITCH\",\"ID\":\"1\",\"STATE\":\"YES\"}",
    "{\"REQ\":\"ADDCHECK\",\"TEXT\":\"Missing ID\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Switch and Checkbox Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"2\",\"TEXT\":\"Red\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"3\",\"TEXT\":\"Green\",\"STATE\":\"ON\"}",
    NULL
};
static const char *const suite_2_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Button Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"6\",\"TEXT\":\"Restore\"}",
    NULL
};
static const char *const suite_2_requests[] = {
    "{\"REQ\":\"SETBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save Settings\"}",
    "{\"REQ\":\"GETBUTTON\",\"ID\":\"5\"}",
    "{\"REQ\":\"SETBUTTON\",\"ID\":\"5\"}",
    "{\"REQ\":\"GETBUTTON\",\"ID\":\"6\"}",
    "{\"REQ\":\"GETBUTTON\",\"ID\":\"999\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Button Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"6\",\"TEXT\":\"Restore\"}",
    NULL
};
static const char *const suite_3_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Edit Field Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Normal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"1\",\"TEXT\":\"hello\",\"LENGTH\":\"12\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Uppercase: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"2\",\"TYPE\":\"TEXT_UPPER\",\"LENGTH\":\"8\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Integer: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"3\",\"TYPE\":\"INTEGER\",\"TEXT\":\"500\",\"LENGTH\":\"4\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Signed integer: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"4\",\"TYPE\":\"SIGNED_INTEGER\",\"TEXT\":\"-12\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Decimal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"5\",\"TYPE\":\"DECIMAL\",\"TEXT\":\"1.25\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Signed decimal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"6\",\"TYPE\":\"SIGNED_DECIMAL\",\"TEXT\":\"-1.25\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Password (private): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\",\"LENGTH\":\"16\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Integer (private): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"8\",\"TYPE\":\"INTEGER\",\"TEXT\":\"1234\",\"LOG\":\"NO\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Password (logged): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"9\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-visible\",\"LOG\":\"YES\"}",
    NULL
};
static const char *const suite_3_requests[] = {
    "{\"REQ\":\"SETEDIT\",\"ID\":\"3\",\"TEXT\":\"600\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"3\"}",
    "{\"REQ\":\"SETEDIT\",\"ID\":\"7\",\"TEXT\":\"dummy-new\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"7\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"8\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"9\"}",
    "{\"REQ\":\"SETEDIT\",\"ID\":\"3\",\"TEXT\":\"abcd\"}",
    "{\"REQ\":\"SETEDIT\",\"ID\":\"3\",\"TEXT\":\"12345\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TEXT\":\"dummy-rejected\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"LOG\":\"MAYBE\",\"TEXT\":\"dummy-rejected\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"TYPE\":\"BAD\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"LENGTH\":\"0\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"99\"}",
    "{\"REQ\":\"GETSWITCH\",\"ID\":\"7\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TEXT\":\"public-test\"}",
    "{\"REQ\":\"ADDTEXT\"",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Edit Field Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Normal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"1\",\"TEXT\":\"hello\",\"LENGTH\":\"12\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Uppercase: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"2\",\"TYPE\":\"TEXT_UPPER\",\"LENGTH\":\"8\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Integer: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"3\",\"TYPE\":\"INTEGER\",\"TEXT\":\"500\",\"LENGTH\":\"4\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Signed integer: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"4\",\"TYPE\":\"SIGNED_INTEGER\",\"TEXT\":\"-12\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Decimal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"5\",\"TYPE\":\"DECIMAL\",\"TEXT\":\"1.25\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Signed decimal: \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"6\",\"TYPE\":\"SIGNED_DECIMAL\",\"TEXT\":\"-1.25\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Password (private): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\",\"LENGTH\":\"16\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Integer (private): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"8\",\"TYPE\":\"INTEGER\",\"TEXT\":\"1234\",\"LOG\":\"NO\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Password (logged): \"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"9\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-visible\",\"LOG\":\"YES\"}",
    NULL
};
static const char *const suite_4_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Slider Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE ON \\u2014 ID 21\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"21\",\"MIN\":\"-100\",\"MAX\":\"100\",\"LEVEL\":\"0\",\"LIVE\":\"ON\",\"RATE\":\"10\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE OFF \\u2014 ID 22\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"22\",\"MIN\":\"0\",\"MAX\":\"255\",\"LEVEL\":\"100\",\"LIVE\":\"OFF\",\"WEIGHT\":\"1.0\"}",
    NULL
};
static const char *const suite_4_requests[] = {
    "{\"REQ\":\"SETSEEK\",\"ID\":\"21\",\"LEVEL\":\"-50\"}",
    "{\"REQ\":\"GETSEEK\",\"ID\":\"21\"}",
    "{\"REQ\":\"GETSEEK\",\"ID\":\"22\"}",
    "{\"REQ\":\"SETSEEK\",\"ID\":\"21\",\"LEVEL\":\"101\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"23\",\"MIN\":\"100\",\"MAX\":\"0\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"23\",\"RATE\":\"0\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"23\",\"LIVE\":\"MAYBE\"}",
    "{\"REQ\":\"GETSEEK\",\"ID\":\"999\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Slider Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE ON \\u2014 ID 21\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"21\",\"MIN\":\"-100\",\"MAX\":\"100\",\"LEVEL\":\"0\",\"LIVE\":\"ON\",\"RATE\":\"10\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE OFF \\u2014 ID 22\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"22\",\"MIN\":\"0\",\"MAX\":\"255\",\"LEVEL\":\"100\",\"LIVE\":\"OFF\",\"WEIGHT\":\"1.0\"}",
    NULL
};
static const char *const suite_5_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Error Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\",\"LENGTH\":\"16\"}",
    NULL
};
static const char *const suite_5_requests[] = {
    "{\"REQ\":\"SETTEXT\",\"ID\":\"99\",\"TEXT\":\"missing\"}",
    "{\"REQ\":\"ADDTEXT\",\"SIZE\":\"HUGE\"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":10}",
    "{\"REQ\":\"BLANK\",\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"secret-test-value\",\"LENGTH\":\"1\"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"1\",\"TEXT\":\"Duplicate\"}",
    "{\"REQ\":\"GETCHECK\",\"ID\":\"99\"}",
    "{\"REQ\":\"GETBUTTON\",\"ID\":\"1\"}",
    "{\"REQ\":\"SETSWITCH\",\"ID\":\"1\",\"STATE\":\"YES\"}",
    "{\"REQ\":\"ADDCHECK\",\"TEXT\":\"Missing ID\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"LOG\":\"MAYBE\",\"TEXT\":\"dummy-rejected\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"TYPE\":\"BAD\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"10\",\"LENGTH\":\"0\"}",
    "{\"REQ\":\"ADDTEXT\"",
    "{\"REQ\":\"SETEDIT\",\"ID\":\"7\",\"TEXT\":\"dummy-rejected\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"LENGTH\":\"2\"}",
    "{\"REQ\":\"BLANK\"}xyz",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Error Test\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\",\"LENGTH\":\"16\"}",
    NULL
};
static const char *const suite_6_paint[] = {
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"All Controls\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Temperature: \"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"10\",\"TEXT\":\"72 F\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"2\",\"TEXT\":\"Red\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"3\",\"TEXT\":\"Green\",\"STATE\":\"ON\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE ON \\u2014 ID 21\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"21\",\"MIN\":\"-100\",\"MAX\":\"100\",\"LEVEL\":\"0\",\"LIVE\":\"ON\",\"RATE\":\"10\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE OFF \\u2014 ID 22\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"22\",\"MIN\":\"0\",\"MAX\":\"255\",\"LEVEL\":\"100\",\"LIVE\":\"OFF\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"41\",\"TEXT\":\"hello\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"47\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\"}",
    NULL
};
static const char *const suite_6_requests[] = {
    "{\"REQ\":\"SETTEXT\",\"ID\":\"10\",\"TEXT\":\"73 F\"}",
    "{\"REQ\":\"SETSWITCH\",\"ID\":\"1\",\"STATE\":\"OFF\"}",
    "{\"REQ\":\"SETCHECK\",\"ID\":\"2\",\"STATE\":\"OFF\"}",
    "{\"REQ\":\"SETBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save Settings\"}",
    "{\"REQ\":\"GETSWITCH\",\"ID\":\"1\"}",
    "{\"REQ\":\"GETCHECK\",\"ID\":\"2\"}",
    "{\"REQ\":\"GETBUTTON\",\"ID\":\"5\"}",
    "{\"REQ\":\"SETSEEK\",\"ID\":\"21\",\"LEVEL\":\"-50\"}",
    "{\"REQ\":\"GETSEEK\",\"ID\":\"21\"}",
    "{\"REQ\":\"GETSEEK\",\"ID\":\"22\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"41\"}",
    "{\"REQ\":\"GETEDIT\",\"ID\":\"47\"}",
    "{\"REQ\":\"BLANK\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"All Controls\",\"SIZE\":\"LARGE\",\"GRAVITY\":\"CENTER\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"NEWLINE\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Temperature: \"}",
    "{\"REQ\":\"ADDTEXT\",\"ID\":\"10\",\"TEXT\":\"72 F\"}",
    "{\"REQ\":\"ADDSWITCH\",\"ID\":\"1\",\"TEXT\":\"Power\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"2\",\"TEXT\":\"Red\"}",
    "{\"REQ\":\"ADDCHECK\",\"ID\":\"3\",\"TEXT\":\"Green\",\"STATE\":\"ON\"}",
    "{\"REQ\":\"ADDBUTTON\",\"ID\":\"5\",\"TEXT\":\"Save\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE ON \\u2014 ID 21\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"21\",\"MIN\":\"-100\",\"MAX\":\"100\",\"LEVEL\":\"0\",\"LIVE\":\"ON\",\"RATE\":\"10\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"LIVE OFF \\u2014 ID 22\"}",
    "{\"REQ\":\"ADDSEEK\",\"ID\":\"22\",\"MIN\":\"0\",\"MAX\":\"255\",\"LEVEL\":\"100\",\"LIVE\":\"OFF\",\"WEIGHT\":\"1.0\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"41\",\"TEXT\":\"hello\"}",
    "{\"REQ\":\"ADDEDIT\",\"ID\":\"47\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"dummy-secret\"}",
    NULL
};
static const JacTestSuite jac_test_suites[] = {
    {"Display elements", suite_0_paint, suite_0_requests},
    {"Switches and checkboxes", suite_1_paint, suite_1_requests},
    {"Buttons", suite_2_paint, suite_2_requests},
    {"Edit fields", suite_3_paint, suite_3_requests},
    {"Sliders", suite_4_paint, suite_4_requests},
    {"Error handling", suite_5_paint, suite_5_requests},
    {"All controls", suite_6_paint, suite_6_requests},
};
#define JAC_DEFAULT_SUITE 4
#endif

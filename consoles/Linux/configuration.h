/*
 * JAC - JSON Automation Console
 * File:        configuration.h
 * Description: Serial configuration and connection status interface.
 * Author:      Paul Duke
 * Created:     2026-12-02
 * Project:     https://github.com/pduke/JAC
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_CONFIGURATION_H
#define JAC_CONFIGURATION_H
#include <gtk/gtk.h>
#include "application.h"
typedef struct JacConfiguration JacConfiguration;
JacConfiguration *jac_configuration_new(void);
GtkWidget *jac_configuration_page(JacConfiguration *c);
GtkWidget *jac_configuration_led(JacConfiguration *c);
gboolean jac_configuration_compact_toolbar(JacConfiguration *c);
void jac_configuration_set_compact_toolbar(JacConfiguration *c, gboolean compact);
void jac_configuration_restore_window(JacConfiguration *c, GtkWindow *window);
void jac_configuration_start(JacConfiguration *c, JacApplication *a, JacDiagnostics *d, GtkWidget *status, GtkStack *stack);
void jac_configuration_free(JacConfiguration *c);
#endif

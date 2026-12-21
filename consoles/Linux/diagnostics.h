/*
 * JAC - JSON Automation Console
 *
 * File:        diagnostics.h
 * Description: Public interface for console diagnostics and logging.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef JAC_DIAGNOSTICS_H
#define JAC_DIAGNOSTICS_H
#include <gtk/gtk.h>
typedef struct JacDiagnostics JacDiagnostics;
typedef enum { JAC_RX, JAC_TX, JAC_INFO, JAC_ERROR } JacLogKind;
JacDiagnostics *jac_diagnostics_new(GtkWindow *window);
GtkWidget *jac_diagnostics_page(JacDiagnostics *d);
GtkWidget *jac_application_log_page(JacDiagnostics *d);
/* Append an entire request, or reject without changing retained text. */
gboolean jac_application_log_append(JacDiagnostics *d, const char *text);
GtkWidget *jac_diagnostics_counter(JacDiagnostics *d);
GtkWidget *jac_diagnostics_connection_button(JacDiagnostics *d);
GtkWidget *jac_diagnostics_logging_button(JacDiagnostics *d);
GtkWidget *jac_diagnostics_ignore_errors_button(JacDiagnostics *d);
/* RX/TX and INFO must contain only safe diagnostic text. ERROR may contain the complete raw rejected request, including sensitive values.
 * RX/TX honor the communications toggle; INFO always logs; ERROR honors Ignore errors but always counts. */
void jac_diagnostics_log_safe(JacDiagnostics *d, JacLogKind kind, const char *text);
typedef void (*JacReceive)(gpointer data, const char *line);
void jac_diagnostics_set_receiver(JacDiagnostics *d, JacReceive receive, gpointer data);
void jac_diagnostics_remember(JacDiagnostics *d, const char *line);
void jac_diagnostics_set_connected(JacDiagnostics *d, gboolean connected);
void jac_diagnostics_free(JacDiagnostics *d);
#endif

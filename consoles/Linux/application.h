/*
 * JAC - JSON Automation Console
 *
 * File:        application.h
 * Description: Public interface for the dynamic application page.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef JAC_APPLICATION_H
#define JAC_APPLICATION_H
#include "diagnostics.h"
#include "application-theme.h"
typedef struct JacApplication JacApplication;
JacApplication *jac_application_new(JacDiagnostics *diagnostics, GtkOverlay *overlay);
typedef void (*JacTitleHandler)(gpointer data, const char *title);
void jac_application_set_host(JacApplication *a, GtkWidget *display, JacTitleHandler handler, gpointer data);
GtkWidget *jac_application_page(JacApplication *a);
void jac_application_set_theme(JacApplication *a, JacTheme theme);
typedef enum { JAC_RECEIVE_OK, JAC_RECEIVE_ERROR, JAC_RECEIVE_UNKNOWN_ID, JAC_RECEIVE_DATETIME, JAC_RECEIVE_WAITING } JacReceiveResult;
JacReceiveResult jac_application_receive(JacApplication *a, const char *line);
/* While waiting for DATETIME, do not dispatch stale application requests. */
JacReceiveResult jac_application_receive_live(JacApplication *a, const char *line, gboolean waiting);
typedef gboolean (*JacSend)(gpointer data, const char *line);
/* Attaching a sender parks the local test screen and creates a blank live
 * screen; detaching discards the live screen and restores local testing. */
void jac_application_set_sender(JacApplication *a, JacSend send, gpointer data);
void jac_application_free(JacApplication *a);
#endif

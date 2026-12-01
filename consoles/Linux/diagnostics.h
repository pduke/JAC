#ifndef JAC_DIAGNOSTICS_H
#define JAC_DIAGNOSTICS_H
#include <gtk/gtk.h>
typedef struct JacDiagnostics JacDiagnostics;
typedef enum { JAC_RX, JAC_TX, JAC_INFO, JAC_ERROR } JacLogKind;
JacDiagnostics *jac_diagnostics_new(GtkWindow *window);
GtkWidget *jac_diagnostics_page(JacDiagnostics *d);
GtkWidget *jac_diagnostics_counter(JacDiagnostics *d);
/* Only pass already-redacted diagnostic text, never raw wire messages.
 * RX/TX honor the communications toggle; INFO/ERROR are always logged. */
void jac_diagnostics_log_safe(JacDiagnostics *d, JacLogKind kind, const char *text);
typedef void (*JacReceive)(gpointer data, const char *line);
void jac_diagnostics_set_receiver(JacDiagnostics *d, JacReceive receive, gpointer data);
void jac_diagnostics_free(JacDiagnostics *d);
#endif

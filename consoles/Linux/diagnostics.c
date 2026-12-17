/*
 * JAC - JSON Automation Console
 *
 * File:        diagnostics.c
 * Description: Communications log, diagnostic controls, and error counter.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#include "diagnostics.h"
#include <string.h>
#include "test-cases.h"
#define MAX_LINES 1000
#define MAX_CHARS 2048
struct JacDiagnostics {
    GtkWindow *window;
    GtkWidget *page, *view, *counter, *enabled, *ignore_errors, *notice;
    GtkTextBuffer *buffer;
    GtkTextMark *log_end; /* Owned by the text buffer; follows appended text. */
    guint64 errors;
    GtkFileChooserNative *chooser;
    GtkWidget *entry, *combo, *suite;
    guint predefined_count;
    gboolean painting, connected;
    GtkWidget *test_row, *entry_row, *simulate_row, *connect;
    GHashTable *history;
    GQueue manual_history;
    JacReceive receive;
    gpointer receive_data;
};
static void update_counter(JacDiagnostics *d)
{
    char *s = g_strdup_printf("Errors: %" G_GUINT64_FORMAT, d->errors);
    gtk_label_set_text(GTK_LABEL(d->counter), s);
    g_free(s);
    gtk_widget_remove_css_class(d->counter, "error-zero");
    gtk_widget_remove_css_class(d->counter, "error-nonzero");
    gtk_widget_add_css_class(d->counter, d->errors ? "error-nonzero" : "error-zero");
}
void jac_diagnostics_log_safe(JacDiagnostics *d, JacLogKind kind, const char *text)
{
    static const char *prefix[] = {"RX", "TX", "INFO", "ERROR"};
    if (kind == JAC_ERROR) {
        if (d->errors < G_MAXUINT64) ++d->errors;
        update_counter(d);
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(d->ignore_errors))) return;
    }
    /* Only routine AVR/JAC traffic is subject to the logging toggle. */
    if ((kind == JAC_RX || kind == JAC_TX) &&
        !gtk_check_button_get_active(GTK_CHECK_BUTTON(d->enabled))) return;
    /* Errors retain the complete request. GTK requires valid UTF-8;
     * represent invalid input bytes explicitly rather than dropping them. */
    GString *escaped = g_string_new(NULL);
    if (kind == JAC_ERROR) {
        for (const char *p = text; *p;) {
            gunichar ch = g_utf8_get_char_validated(p, -1);
            if (ch == (gunichar)-1 || ch == (gunichar)-2) {
                g_string_append_printf(escaped, "\\x%02X", (unsigned)(unsigned char)*p++);
            } else {
                const char *next = g_utf8_next_char(p);
                g_string_append_len(escaped, p, next - p);
                p = next;
            }
        }
    } else {
        char *valid = g_utf8_make_valid(text, -1);
        char *short_text = g_utf8_substring(valid, 0, MIN((glong)MAX_CHARS, g_utf8_strlen(valid, -1)));
        for (char *p = short_text; *p; ++p) if (*p == '\n' || *p == '\r') *p = ' ';
        g_string_append(escaped, short_text);
        if (g_utf8_strlen(valid, -1) > MAX_CHARS) g_string_append(escaped, " [truncated]");
        g_free(short_text); g_free(valid);
    }
    GDateTime *now = g_date_time_new_now_local();
    char *stamp = g_date_time_format(now, "%H:%M:%S");
    char *line = g_strdup_printf("%s %s: %s", stamp, prefix[kind], escaped->str);
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(d->buffer, &end);
    /* Separate entries without leaving a trailing empty display line. */
    if (gtk_text_buffer_get_char_count(d->buffer) > 0)
        gtk_text_buffer_insert(d->buffer, &end, "\n", 1);
    if (kind == JAC_ERROR)
        gtk_text_buffer_insert_with_tags_by_name(d->buffer, &end, line, -1, "error", NULL);
    else gtk_text_buffer_insert(d->buffer, &end, line, -1);
    int excess = gtk_text_buffer_get_line_count(d->buffer) - MAX_LINES;
    if (excess > 0) {
        GtkTextIter start, cut;
        gtk_text_buffer_get_start_iter(d->buffer, &start);
        gtk_text_buffer_get_iter_at_line(d->buffer, &cut, excess);
        gtk_text_buffer_delete(d->buffer, &start, &cut);
    }
    /* Scroll after GTK validates the new (possibly wrapped) lines. */
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(d->view), d->log_end,
                                 0.0, TRUE, 0.0, 1.0);
    g_free(line); g_free(stamp); g_date_time_unref(now); g_string_free(escaped, TRUE);
}
static void reset_counter(GtkGestureClick *gesture, int n, double x, double y, gpointer data)
{
    (void)gesture; (void)x; (void)y;
    JacDiagnostics *d = data;
    if (n == 2) { d->errors = 0; update_counter(d); }
}
static void clear_log(GtkButton *button, gpointer data)
{
    (void)button; JacDiagnostics *d = data;
    gtk_text_buffer_set_text(d->buffer, "", -1);
    gtk_label_set_text(GTK_LABEL(d->notice), "Log cleared.");
}
static void save_response(GtkNativeDialog *dialog, int response, gpointer data)
{
    JacDiagnostics *d = data;
    if (response == GTK_RESPONSE_ACCEPT) {
        GFile *file = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
        if (file) {
            GtkTextIter start, end;
            gtk_text_buffer_get_bounds(d->buffer, &start, &end);
            char *contents = gtk_text_buffer_get_text(d->buffer, &start, &end, FALSE);
            GError *error = NULL;
            gboolean ok = g_file_replace_contents(file, contents, strlen(contents), NULL, FALSE,
                G_FILE_CREATE_PRIVATE, NULL, NULL, &error);
            gtk_label_set_text(GTK_LABEL(d->notice), ok ? "Log saved." : "Unable to save log.");
            if (!ok) jac_diagnostics_log_safe(d, JAC_ERROR, "Unable to save log.");
            g_clear_error(&error); g_free(contents); g_object_unref(file);
        }
    }
    d->chooser = NULL;
    g_object_unref(dialog);
}
static void save_log(GtkButton *button, gpointer data)
{
    (void)button; JacDiagnostics *d = data;
    if (d->chooser) return;
    d->chooser = gtk_file_chooser_native_new("Save communications log", d->window,
        GTK_FILE_CHOOSER_ACTION_SAVE, "Save", "Cancel");
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d->chooser), "jac-log.txt");
    g_signal_connect(d->chooser, "response", G_CALLBACK(save_response), d);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(d->chooser));
}
static void submit_line(GtkWidget *widget, gpointer data)
{
    (void)widget;
    JacDiagnostics *d = data;
    if (d->connected) return;
    char *line = g_strdup(gtk_editable_get_text(GTK_EDITABLE(d->entry)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(d->combo), -1);
    gtk_editable_set_text(GTK_EDITABLE(d->entry), "");
    if (d->receive && *line) d->receive(d->receive_data, line);
    g_free(line);
}
/* Called only with validated, non-sensitive requests from manual mode. */
void jac_diagnostics_remember(JacDiagnostics *d, const char *line)
{
    if (d->connected || d->painting || g_hash_table_contains(d->history, line)) return;
    if (g_queue_get_length(&d->manual_history) >= 100) {
        char *old = g_queue_pop_head(&d->manual_history);
        gtk_combo_box_text_remove(GTK_COMBO_BOX_TEXT(d->combo), (int)d->predefined_count);
        g_hash_table_remove(d->history, old);
        g_free(old);
    }
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(d->combo), line);
    g_hash_table_add(d->history, g_strdup(line));
    g_queue_push_tail(&d->manual_history, g_strdup(line));
}
/* Changing suites only changes the manual test menu, not the application. */
static void select_suite(GtkComboBox *combo, gpointer data)
{
    JacDiagnostics *d = data;
    int index = gtk_combo_box_get_active(combo);
    if (index < 0 || (guint)index >= G_N_ELEMENTS(jac_test_suites)) return;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(d->combo));
    g_hash_table_remove_all(d->history);
    g_queue_clear_full(&d->manual_history, g_free);
    d->predefined_count = 0;
    const char *const *requests = jac_test_suites[index].requests;
    for (; *requests; ++requests) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(d->combo), *requests);
        g_hash_table_add(d->history, g_strdup(*requests));
        ++d->predefined_count;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(d->combo), -1);
    gtk_editable_set_text(GTK_EDITABLE(d->entry), "");
}

static void paint_screen(GtkButton *button, gpointer data)
{
    (void)button;
    JacDiagnostics *d = data;
    int index = gtk_combo_box_get_active(GTK_COMBO_BOX(d->suite));
    if (d->connected || !d->receive || d->painting || index < 0 ||
        (guint)index >= G_N_ELEMENTS(jac_test_suites)) return;
    d->painting = TRUE;
    const JacTestSuite *suite = &jac_test_suites[index];
    guint64 before = d->errors;
    for (const char *const *line = suite->paint; *line; ++line)
        d->receive(d->receive_data, *line);
    d->painting = FALSE;
    char *notice = g_strdup_printf("%s: %s. Open Application to test.", suite->name,
        d->errors == before ? "screen painted" : "paint completed with errors");
    gtk_label_set_text(GTK_LABEL(d->notice), notice);
    g_free(notice);
}

void jac_diagnostics_set_receiver(JacDiagnostics *d, JacReceive receive, gpointer data)
{
    d->receive = receive;
    d->receive_data = data;
}
static void test_info(GtkButton *button, gpointer data)
{
    (void)button;
    jac_diagnostics_log_safe(data, JAC_INFO, "TEST: Connected (simulated)");
    jac_diagnostics_log_safe(data, JAC_INFO, "TEST: Disconnected (simulated)");
}
static void test_error(GtkButton *button, gpointer data)
{
    (void)button;
    jac_diagnostics_log_safe(data, JAC_ERROR, "TEST: UNKNOWNID (simulated protocol error) | Request: {\"REQ\":\"GETSWITCH\",\"ID\":\"999\"}");
}
static GtkWidget *add_button(GtkWidget *row, const char *name, GCallback callback, JacDiagnostics *d)
{
    GtkWidget *b = gtk_button_new_with_label(name);
    gtk_box_append(GTK_BOX(row), b);
    g_signal_connect(b, "clicked", callback, d);
    return b;
}
JacDiagnostics *jac_diagnostics_new(GtkWindow *window)
{
    JacDiagnostics *d = g_new0(JacDiagnostics, 1);
    d->window = window;
    d->page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(d->page, 8); gtk_widget_set_margin_end(d->page, 8);
    gtk_widget_set_margin_top(d->page, 8); gtk_widget_set_margin_bottom(d->page, 8);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(d->page), row);
    d->enabled = gtk_check_button_new_with_label("Log communications");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(d->enabled), FALSE);
    gtk_widget_set_tooltip_text(d->enabled, "Toggle RX/TX messages (saved between sessions). Connection events are always logged.");
    gtk_box_append(GTK_BOX(row), d->enabled);
    d->ignore_errors = gtk_check_button_new_with_label("Ignore errors");
    gtk_widget_set_tooltip_text(d->ignore_errors, "Hide error entries, which may contain sensitive values (saved between sessions); the error counter still increments.");
    gtk_box_append(GTK_BOX(row), d->ignore_errors);
    add_button(row, "Clear", G_CALLBACK(clear_log), d);
    add_button(row, "Save…", G_CALLBACK(save_log), d);
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_box_append(GTK_BOX(d->page), scroll);
    d->view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(d->view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(d->view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(d->view), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(d->view), GTK_WRAP_CHAR);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), d->view);
    d->buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(d->view));
    GtkTextIter log_end;
    gtk_text_buffer_get_end_iter(d->buffer, &log_end);
    /* Right gravity keeps the mark at the end when text is appended. */
    d->log_end = gtk_text_buffer_create_mark(d->buffer, NULL, &log_end, FALSE);
    gtk_text_buffer_create_tag(d->buffer, "error", "foreground", "#c01c28", "weight", PANGO_WEIGHT_BOLD, NULL);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(d->page), row);
    d->test_row = row;
    gtk_box_append(GTK_BOX(row), gtk_label_new("Test suite:"));
    d->suite = gtk_combo_box_text_new();
    gtk_widget_set_hexpand(d->suite, TRUE);
    for (guint i = 0; i < G_N_ELEMENTS(jac_test_suites); ++i)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(d->suite), jac_test_suites[i].name);
    gtk_box_append(GTK_BOX(row), d->suite);
    add_button(row, "Paint screen", G_CALLBACK(paint_screen), d);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(d->page), row);
    d->entry_row = row;
    d->history = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    g_queue_init(&d->manual_history);
    d->combo = gtk_combo_box_text_new_with_entry();
    d->entry = gtk_combo_box_get_child(GTK_COMBO_BOX(d->combo));
    gtk_editable_set_enable_undo(GTK_EDITABLE(d->entry), FALSE);
    gtk_editable_set_width_chars(GTK_EDITABLE(d->entry), 20);
    gtk_editable_set_max_width_chars(GTK_EDITABLE(d->entry), 60);
    gtk_widget_set_hexpand(d->combo, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(d->entry), "Enter one REQ JSON object");
    gtk_widget_set_hexpand(d->entry, TRUE);
    gtk_box_append(GTK_BOX(row), d->combo);
    g_signal_connect(d->entry, "activate", G_CALLBACK(submit_line), d);
    add_button(row, "Send REQ", G_CALLBACK(submit_line), d);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(d->page), row);
    d->simulate_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(row), d->simulate_row);
    add_button(d->simulate_row, "Test error", G_CALLBACK(test_error), d);
    add_button(d->simulate_row, "Test info", G_CALLBACK(test_info), d);
    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(row), spacer);
    d->connect = gtk_button_new_with_label("Connect");
    gtk_widget_set_sensitive(d->connect, FALSE);
    gtk_box_append(GTK_BOX(row), d->connect);
    d->notice = gtk_label_new("Manual test mode — commands are processed locally; no AVR connection.");
    gtk_label_set_wrap(GTK_LABEL(d->notice), TRUE);
    gtk_label_set_xalign(GTK_LABEL(d->notice), 0);
    gtk_box_append(GTK_BOX(d->page), d->notice);
    g_signal_connect(d->suite, "changed", G_CALLBACK(select_suite), d);
    gtk_combo_box_set_active(GTK_COMBO_BOX(d->suite), JAC_DEFAULT_SUITE);
    d->counter = gtk_label_new(NULL);
    gtk_widget_set_tooltip_text(d->counter, "Double-click to reset error count");
    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), GDK_BUTTON_PRIMARY);
    g_signal_connect(click, "pressed", G_CALLBACK(reset_counter), d);
    gtk_widget_add_controller(d->counter, GTK_EVENT_CONTROLLER(click));
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, ".error-zero { color: #26a269; font-weight: bold; } .error-nonzero { color: #c01c28; font-weight: bold; }", -1);
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(GTK_WIDGET(window)), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    update_counter(d);
    return d;
}
GtkWidget *jac_diagnostics_page(JacDiagnostics *d) { return d->page; }
GtkWidget *jac_diagnostics_counter(JacDiagnostics *d) { return d->counter; }
GtkWidget *jac_diagnostics_connection_button(JacDiagnostics *d) { return d->connect; }
GtkWidget *jac_diagnostics_logging_button(JacDiagnostics *d) { return d->enabled; }
GtkWidget *jac_diagnostics_ignore_errors_button(JacDiagnostics *d) { return d->ignore_errors; }
void jac_diagnostics_free(JacDiagnostics *d)
{
    if (d->chooser) {
        g_signal_handlers_disconnect_by_data(d->chooser, d);
        gtk_native_dialog_hide(GTK_NATIVE_DIALOG(d->chooser));
        g_object_unref(d->chooser);
    }
    g_hash_table_destroy(d->history);
    g_queue_clear_full(&d->manual_history, g_free);
    g_free(d);
}

void jac_diagnostics_set_connected(JacDiagnostics *d, gboolean connected) {
    d->connected=connected;
    gtk_widget_set_sensitive(d->test_row,!connected);
    gtk_widget_set_sensitive(d->entry_row,!connected);
    gtk_widget_set_sensitive(d->simulate_row,!connected);
    gtk_label_set_text(GTK_LABEL(d->notice),connected?"Live communications — manual testing disabled.":"Manual test mode — commands are processed locally; no AVR connection.");
}

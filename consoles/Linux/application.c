/*
 * JAC - JSON Automation Console
 *
 * File:        application.c
 * Description: Application page, dynamic layout, and request dispatch.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#include "application.h"
#include "protocol.h"
#include <string.h>
#include <math.h>
#include <errno.h>

struct JacApplication {
    JacDiagnostics *diagnostics;
    GtkWidget *page, *content, *row;
    GHashTable *controls;
    gboolean receiving;
    char *pending_reply;
};
static void new_row(JacApplication *a)
{
    a->row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(a->content), a->row);
}
static void cancel_all_seek(JacApplication *a);
static void blank(JacApplication *a)
{
    cancel_all_seek(a);
    g_hash_table_remove_all(a->controls);
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(a->content)))
        gtk_box_remove(GTK_BOX(a->content), child);
    new_row(a);
}
JacApplication *jac_application_new(JacDiagnostics *d)
{
    JacApplication *a = g_new0(JacApplication, 1);
    a->diagnostics = d;
    a->controls = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
    a->page = gtk_scrolled_window_new();
    a->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(a->content, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(a->page), a->content);
    new_row(a);
    return a;
}
GtkWidget *jac_application_page(JacApplication *a) { return a->page; }
void jac_application_free(JacApplication *a) { cancel_all_seek(a); g_hash_table_destroy(a->controls); g_free(a->pending_reply); g_free(a); }
static const char *value(const cJSON *o, const char *key, const char *fallback)
{
    const char *s = jac_field(o, key);
    return s ? s : fallback;
}
static int size_percent(const char *s)
{
    if (!strcmp(s, "SMALL")) return 80;
    if (!strcmp(s, "MEDIUM")) return 100;
    if (!strcmp(s, "LARGE")) return 130;
    return 0;
}
static void label_size(GtkWidget *w, int percent)
{
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_scale_new(percent / 100.0));
    gtk_label_set_attributes(GTK_LABEL(w), attrs);
    pango_attr_list_unref(attrs);
}
static int height(JacApplication *a, const char *s)
{
    int scale = size_percent(s);
    if (scale) {
        PangoLayout *layout = gtk_widget_create_pango_layout(a->content, "Mg");
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_scale_new(scale / 100.0));
        pango_layout_set_attributes(layout, attrs);
        int h; pango_layout_get_pixel_size(layout, NULL, &h);
        pango_attr_list_unref(attrs); g_object_unref(layout);
        return h;
    }
    if (!*s || strspn(s, "0123456789") != strlen(s)) return -1;
    guint64 n = g_ascii_strtoull(s, NULL, 10);
    return n <= 4096 ? (int)n : -1;
}
static gboolean valid_id(const char *s)
{
    return s && *s >= '1' && *s <= '9' && strspn(s, "0123456789") == strlen(s);
}
static gboolean allowed(const cJSON *o, const char *const *keys)
{
    for (const cJSON *item = o->child; item; item = item->next) {
        if (!strcmp(item->string, "REQ")) continue;
        int i = 0;
        while (keys[i] && strcmp(keys[i], item->string)) ++i;
        if (!keys[i]) return FALSE;
    }
    return TRUE;
}
/* All registered widgets share one ID namespace.  A switch stores its
 * label and switch in a container; the other controls are direct widgets. */
/* Only diagnostic copies are redacted; the actual reply remains intact. */
static char *diagnostic_json(JacApplication *a, const cJSON *o)
{
    const char *id = jac_field(o, "ID");
    GtkWidget *w = id ? g_hash_table_lookup(a->controls, id) : NULL;
    if (w && g_object_get_data(G_OBJECT(w), "jac-redact") && jac_field(o, "TEXT")) {
        cJSON *copy = cJSON_Duplicate(o, 1);
        if (!copy) return NULL;
        cJSON *replacement = cJSON_CreateString("[REDACTED]");
        if (!replacement || !cJSON_ReplaceItemInObjectCaseSensitive(copy, "TEXT", replacement)) {
            cJSON_Delete(replacement); cJSON_Delete(copy); return NULL;
        }
        char *safe = cJSON_PrintUnformatted(copy);
        cJSON_Delete(copy);
        return safe;
    }
    return cJSON_PrintUnformatted(o);
}
static void send_action(JacApplication *a, const char *id,
                        const char *key, const char *val)
{
    cJSON *o = cJSON_CreateObject();
    char *wire = NULL;
    if (o && cJSON_AddStringToObject(o, "REP", "ACTION") &&
        cJSON_AddStringToObject(o, "ID", id) &&
        (!key || cJSON_AddStringToObject(o, key, val)))
        wire = cJSON_PrintUnformatted(o);
    /* Transport is not connected yet. This is the outgoing-message boundary. */
    if (wire) {
        /* Future transport must send wire, never the diagnostic copy. */
        char *safe = diagnostic_json(a, o);
        if (!safe) {
            jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR, "INTERNAL: unable to prepare safe reply log");
        } else if (a->receiving) {
            g_free(a->pending_reply);
            a->pending_reply = g_strdup(safe);
        } else jac_diagnostics_log_safe(a->diagnostics, JAC_TX, safe);
        if (safe) cJSON_free(safe);
        cJSON_free(wire);
    } else jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR,
                                    "INTERNAL: unable to construct ACTION");
    cJSON_Delete(o);
}
static void switch_changed(GObject *widget, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    send_action(data, g_object_get_data(widget, "jac-id"), "STATE",
                gtk_switch_get_active(GTK_SWITCH(widget)) ? "ON" : "OFF");
}
static void check_changed(GtkCheckButton *widget, gpointer data)
{
    send_action(data, g_object_get_data(G_OBJECT(widget), "jac-id"), "STATE",
                gtk_check_button_get_active(widget) ? "ON" : "OFF");
}
static void button_clicked(GtkButton *widget, gpointer data)
{
    send_action(data, g_object_get_data(G_OBJECT(widget), "jac-id"), NULL, NULL);
}
static void bind_control(GtkWidget *widget, const char *id,
                         const char *signal, GCallback callback, JacApplication *a)
{
    g_object_set_data_full(G_OBJECT(widget), "jac-id", g_strdup(id), g_free);
    gulong *handler = g_new(gulong, 1);
    *handler = g_signal_connect(widget, signal, callback, a);
    g_object_set_data_full(G_OBJECT(widget), "jac-handler", handler, g_free);
}
static gboolean valid_state(const char *state)
{
    return state && (!strcmp(state, "ON") || !strcmp(state, "OFF"));
}
static const char *interactive(JacApplication *a, const cJSON *o,
                               const char *cmd)
{
    const char *id = jac_field(o, "ID");
    const char *text = value(o, "TEXT", "");
    gboolean creating = g_str_has_prefix(cmd, "ADD");
    gboolean setting = g_str_has_prefix(cmd, "SET");
    gboolean sw = g_str_has_suffix(cmd, "SWITCH");
    gboolean check = g_str_has_suffix(cmd, "CHECK");
    const char *add_state[] = {"ID", "TEXT", "STATE", "GRAVITY", "WEIGHT", "SIZE", NULL};
    const char *add_button[] = {"ID", "TEXT", "GRAVITY", "WEIGHT", "SIZE", NULL};
    const char *set_state[] = {"ID", "STATE", NULL};
    const char *set_text[] = {"ID", "TEXT", NULL};
    const char *get[] = {"ID", NULL};
    if (!allowed(o, creating ? (sw || check ? add_state : add_button) :
                    setting ? (sw || check ? set_state : set_text) : get))
        return "INVALIDPARAM: unexpected field";
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *widget = g_hash_table_lookup(a->controls, id);
    if (creating) {
        if (widget) return "DUPLICATEID: ID already exists";
        int percent = size_percent(value(o, "SIZE", "MEDIUM"));
        if (!percent) return "INVALIDPARAM: invalid SIZE";
        const char *gravity = value(o, "GRAVITY", "LEFT");
        GtkAlign align;
        if (!strcmp(gravity, "LEFT")) align = GTK_ALIGN_START;
        else if (!strcmp(gravity, "CENTER")) align = GTK_ALIGN_CENTER;
        else if (!strcmp(gravity, "RIGHT")) align = GTK_ALIGN_END;
        else return "INVALIDPARAM: invalid GRAVITY";
        const char *weight = jac_field(o, "WEIGHT");
        double w = 0;
        if (weight) {
            char *end; errno = 0; w = g_ascii_strtod(weight, &end);
            if (errno || end == weight || *end || !isfinite(w) || w < 0 || w > 1)
                return "INVALIDPARAM: invalid WEIGHT";
        }
        const char *state = value(o, "STATE", "OFF");
        if ((sw || check) && !valid_state(state)) return "INVALIDPARAM: invalid STATE";
        GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_hexpand(outer, w > 0);
        gtk_widget_set_hexpand(inner, TRUE);
        gtk_widget_set_halign(inner, align);
        gtk_widget_set_valign(inner, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(outer), inner);
        if (sw) {
            if (*text) {
                GtkWidget *label = gtk_label_new(text);
                label_size(label, percent);
                gtk_box_append(GTK_BOX(inner), label);
            }
            widget = gtk_switch_new();
            gtk_switch_set_active(GTK_SWITCH(widget), !strcmp(state, "ON"));
            bind_control(widget, id, "notify::active", G_CALLBACK(switch_changed), a);
        } else if (check) {
            widget = gtk_check_button_new();
            GtkWidget *label = gtk_label_new(text);
            label_size(label, percent);
            gtk_check_button_set_child(GTK_CHECK_BUTTON(widget), label);
            gtk_check_button_set_active(GTK_CHECK_BUTTON(widget), !strcmp(state, "ON"));
            bind_control(widget, id, "toggled", G_CALLBACK(check_changed), a);
        } else {
            widget = gtk_button_new();
            GtkWidget *label = gtk_label_new(text);
            label_size(label, percent);
            gtk_button_set_child(GTK_BUTTON(widget), label);
            bind_control(widget, id, "clicked", G_CALLBACK(button_clicked), a);
        }
        gtk_widget_set_valign(widget, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(inner), widget);
        gtk_box_append(GTK_BOX(a->row), outer);
        g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(widget));
        return NULL;
    }
    if (!widget) return "UNKNOWNID: control not found";
    if ((sw && !GTK_IS_SWITCH(widget)) || (check && !GTK_IS_CHECK_BUTTON(widget)) ||
        (!sw && !check && !GTK_IS_BUTTON(widget)))
        return "INVALIDCONTROL: incompatible control type";
    if (setting) {
        if (!sw && !check) {
            if (!jac_field(o, "TEXT")) return "MISSINGPARAM: TEXT required";
            gtk_label_set_text(GTK_LABEL(gtk_button_get_child(GTK_BUTTON(widget))), text);
        } else {
            const char *state = jac_field(o, "STATE");
            if (!state) return "MISSINGPARAM: STATE required";
            if (!valid_state(state)) return "INVALIDPARAM: invalid STATE";
            gulong handler = *(gulong *)g_object_get_data(G_OBJECT(widget), "jac-handler");
            g_signal_handler_block(widget, handler);
            if (sw) gtk_switch_set_active(GTK_SWITCH(widget), !strcmp(state, "ON"));
            else gtk_check_button_set_active(GTK_CHECK_BUTTON(widget), !strcmp(state, "ON"));
            g_signal_handler_unblock(widget, handler);
        }
    } else {
        if (sw || check) {
            gboolean active = sw ? gtk_switch_get_active(GTK_SWITCH(widget)) :
                gtk_check_button_get_active(GTK_CHECK_BUTTON(widget));
            send_action(a, id, "STATE", active ? "ON" : "OFF");
        } else send_action(a, id, "TEXT",
                   gtk_label_get_text(GTK_LABEL(gtk_button_get_child(GTK_BUTTON(widget)))));
    }
    return NULL;
}
static gboolean is_interactive(const char *cmd)
{
    const char *commands[] = {"ADDSWITCH", "SETSWITCH", "GETSWITCH",
        "ADDCHECK", "SETCHECK", "GETCHECK", "ADDBUTTON", "SETBUTTON", "GETBUTTON", NULL};
    for (int i = 0; commands[i]; ++i) if (!strcmp(cmd, commands[i])) return TRUE;
    return FALSE;
}
/* Entry state belongs to the widget, not the embedded application. */
typedef enum { EDIT_NORMAL, EDIT_UPPER, EDIT_INTEGER, EDIT_SIGNED_INTEGER,
               EDIT_DECIMAL, EDIT_SIGNED_DECIMAL, EDIT_PASSWORD } EditType;
typedef struct {
    EditType type;
    guint limit;
    gboolean updating;
    char *accepted, *committed;
} EditState;
static void edit_free(gpointer data)
{
    EditState *e = data;
    g_free(e->accepted); g_free(e->committed); g_free(e);
}
static gboolean edit_valid(EditType type, const char *text, gboolean partial)
{
    if (!g_utf8_validate(text, -1, NULL) || strpbrk(text, "\r\n")) return FALSE;
    if (type == EDIT_NORMAL || type == EDIT_UPPER || type == EDIT_PASSWORD) return TRUE;
    if (!*text) return TRUE;
    const char *p = text;
    if ((type == EDIT_SIGNED_INTEGER || type == EDIT_SIGNED_DECIMAL) && (*p == '-' || *p == '+')) ++p;
    gboolean dot = FALSE, digit = FALSE;
    for (; *p; ++p) {
        if (*p >= '0' && *p <= '9') digit = TRUE;
        else if (*p == '.' && !dot && (type == EDIT_DECIMAL || type == EDIT_SIGNED_DECIMAL)) dot = TRUE;
        else return FALSE;
    }
    return partial || digit;
}
static char *edit_normalize(EditType type, const char *text)
{
    return type == EDIT_UPPER ? g_utf8_strup(text, -1) : g_strdup(text);
}
static void edit_replace(GtkEditable *w, EditState *e, const char *text, gboolean commit)
{
    char *copy = g_strdup(text);
    e->updating = TRUE;
    gtk_editable_set_text(w, copy);
    e->updating = FALSE;
    g_free(e->accepted); e->accepted = g_strdup(copy);
    if (commit) { g_free(e->committed); e->committed = g_strdup(copy); }
    g_free(copy);
}
static void edit_changed(GtkEditable *w, gpointer data)
{
    EditState *e = data;
    if (e->updating) return;
    const char *raw = gtk_editable_get_text(w);
    char *normalized = edit_normalize(e->type, raw);
    if (!edit_valid(e->type, normalized, TRUE) || g_utf8_strlen(normalized, -1) > (glong)e->limit) {
        int position = gtk_editable_get_position(w);
        edit_replace(w, e, e->accepted, FALSE);
        gtk_editable_set_position(w, position);
    } else if (strcmp(raw, normalized)) {
        int position = gtk_editable_get_position(w);
        edit_replace(w, e, normalized, FALSE);
        gtk_editable_set_position(w, position);
    } else {
        g_free(e->accepted); e->accepted = g_strdup(normalized);
    }
    g_free(normalized);
}
static void edit_complete(GtkWidget *w, JacApplication *a)
{
    if (a->receiving || !gtk_widget_get_root(w) ||
        g_hash_table_lookup(a->controls, g_object_get_data(G_OBJECT(w), "jac-id")) != w) return;
    EditState *e = g_object_get_data(G_OBJECT(w), "jac-edit");
    const char *text = gtk_editable_get_text(GTK_EDITABLE(w));
    if (!edit_valid(e->type, text, FALSE)) {
        edit_replace(GTK_EDITABLE(w), e, e->committed, FALSE);
        return;
    }
    if (strcmp(text, e->committed)) {
        g_free(e->committed); e->committed = g_strdup(text);
        send_action(a, g_object_get_data(G_OBJECT(w), "jac-id"), "TEXT", text);
    }
}
static void edit_activate(GtkEntry *w, gpointer data)
{
    edit_complete(GTK_WIDGET(w), data);
}
static void edit_leave(GtkEventControllerFocus *focus, gpointer data)
{
    GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(focus));
    if (w) edit_complete(w, data);
}
static const char *edit_command(JacApplication *a, const cJSON *o, const char *cmd)
{
    gboolean add = !strcmp(cmd, "ADDEDIT"), set = !strcmp(cmd, "SETEDIT");
    const char *add_keys[] = {"ID", "TEXT", "TYPE", "LENGTH", "GRAVITY", "WEIGHT", "SIZE", "LOG", NULL};
    const char *set_keys[] = {"ID", "TEXT", NULL};
    const char *get_keys[] = {"ID", NULL};
    if (!allowed(o, add ? add_keys : set ? set_keys : get_keys)) return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    if (!add) {
        if (!w) return "UNKNOWNID: control not found";
        EditState *e = g_object_get_data(G_OBJECT(w), "jac-edit");
        if (!e) return "INVALIDCONTROL: incompatible control type";
        if (!set) { send_action(a, id, "TEXT", gtk_editable_get_text(GTK_EDITABLE(w))); return NULL; }
        const char *text = jac_field(o, "TEXT");
        if (!text) return "MISSINGPARAM: TEXT required";
        char *normalized = edit_normalize(e->type, text);
        if (!edit_valid(e->type, normalized, FALSE) || g_utf8_strlen(normalized, -1) > (glong)e->limit) {
            g_free(normalized); return "INVALIDPARAM: invalid edit value or length";
        }
        edit_replace(GTK_EDITABLE(w), e, normalized, TRUE);
        g_free(normalized); return NULL;
    }
    if (w) return "DUPLICATEID: ID already exists";
    const char *types[] = {"TEXT_NORMAL", "TEXT_UPPER", "INTEGER", "SIGNED_INTEGER", "DECIMAL", "SIGNED_DECIMAL", "PASSWORD", NULL};
    const char *type_name = value(o, "TYPE", "TEXT_NORMAL");
    int type = 0;
    while (types[type] && strcmp(types[type], type_name)) ++type;
    if (!types[type]) return "INVALIDPARAM: invalid TYPE";
    const char *log = value(o, "LOG", type == EDIT_PASSWORD ? "NO" : "YES");
    if (strcmp(log, "YES") && strcmp(log, "NO")) return "INVALIDPARAM: invalid LOG";
    guint limit = 8192;
    const char *length = jac_field(o, "LENGTH");
    if (length) {
        if (!*length || strspn(length, "0123456789") != strlen(length)) return "INVALIDPARAM: invalid LENGTH";
        guint64 n = g_ascii_strtoull(length, NULL, 10);
        if (!n || n > 8192) return "INVALIDPARAM: LENGTH outside 1..8192";
        limit = (guint)n;
    }
    int percent = size_percent(value(o, "SIZE", "MEDIUM"));
    if (!percent) return "INVALIDPARAM: invalid SIZE";
    const char *gravity = value(o, "GRAVITY", "LEFT");
    float align;
    if (!strcmp(gravity, "LEFT")) align = 0;
    else if (!strcmp(gravity, "CENTER")) align = 0.5;
    else if (!strcmp(gravity, "RIGHT")) align = 1;
    else return "INVALIDPARAM: invalid GRAVITY";
    const char *weight = jac_field(o, "WEIGHT");
    double weight_value = 0;
    if (weight) {
        char *end; errno = 0; weight_value = g_ascii_strtod(weight, &end);
        if (errno || end == weight || *end || !isfinite(weight_value) || weight_value < 0 || weight_value > 1)
            return "INVALIDPARAM: invalid WEIGHT";
    }
    char *initial = edit_normalize(type, value(o, "TEXT", ""));
    if (!edit_valid(type, initial, FALSE) || g_utf8_strlen(initial, -1) > (glong)limit) {
        g_free(initial); return "INVALIDPARAM: invalid edit value or length";
    }
    w = gtk_entry_new();
    gtk_entry_set_visibility(GTK_ENTRY(w), type != EDIT_PASSWORD);
    if (type == EDIT_PASSWORD) gtk_entry_set_input_purpose(GTK_ENTRY(w), GTK_INPUT_PURPOSE_PASSWORD);
    else if (type == EDIT_INTEGER) gtk_entry_set_input_purpose(GTK_ENTRY(w), GTK_INPUT_PURPOSE_DIGITS);
    else if (type >= EDIT_SIGNED_INTEGER && type <= EDIT_SIGNED_DECIMAL)
        gtk_entry_set_input_purpose(GTK_ENTRY(w), GTK_INPUT_PURPOSE_NUMBER);
    gtk_entry_set_alignment(GTK_ENTRY(w), align);
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_scale_new(percent / 100.0));
    gtk_entry_set_attributes(GTK_ENTRY(w), attrs);
    pango_attr_list_unref(attrs);
    gtk_widget_set_hexpand(w, weight_value > 0);
    gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    gtk_editable_set_width_chars(GTK_EDITABLE(w), MIN(limit, 12));
    EditState *e = g_new0(EditState, 1);
    e->type = type; e->limit = limit;
    g_object_set_data_full(G_OBJECT(w), "jac-edit", e, edit_free);
    g_object_set_data_full(G_OBJECT(w), "jac-id", g_strdup(id), g_free);
    if (!strcmp(log, "NO")) g_object_set_data(G_OBJECT(w), "jac-redact", GINT_TO_POINTER(1));
    edit_replace(GTK_EDITABLE(w), e, initial, TRUE);
    g_free(initial);
    g_signal_connect(w, "changed", G_CALLBACK(edit_changed), e);
    g_signal_connect(w, "activate", G_CALLBACK(edit_activate), a);
    GtkEventController *focus = gtk_event_controller_focus_new();
    g_signal_connect(focus, "leave", G_CALLBACK(edit_leave), a);
    gtk_widget_add_controller(w, focus);
    gtk_box_append(GTK_BOX(a->row), w);
    g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
    return NULL;
}
/* The console owns the current position and coalesces live events. */
typedef struct {
    JacApplication *a;
    GtkWidget *widget;
    gboolean live, dragging, updating;
    guint timer, rate;
    gint64 last_time;
    int sent;
} SeekState;
static int seek_level(SeekState *s)
{
    return (int)gtk_range_get_value(GTK_RANGE(s->widget));
}
static void seek_cancel_timer(SeekState *s)
{
    if (s->timer) { g_source_remove(s->timer); s->timer = 0; }
}
static void cancel_all_seek(JacApplication *a)
{
    GHashTableIter iter; gpointer widget;
    g_hash_table_iter_init(&iter, a->controls);
    while (g_hash_table_iter_next(&iter, NULL, &widget)) {
        SeekState *s = g_object_get_data(G_OBJECT(widget), "jac-seek");
        if (s) seek_cancel_timer(s);
    }
}
static void seek_free(gpointer data)
{
    SeekState *s = data;
    seek_cancel_timer(s);
    g_free(s);
}
static void seek_emit(SeekState *s)
{
    int n = seek_level(s);
    if (n == s->sent || !gtk_widget_get_root(s->widget)) return;
    char text[32];
    g_snprintf(text, sizeof text, "%d", n);
    s->sent = n;
    s->last_time = g_get_monotonic_time();
    send_action(s->a, g_object_get_data(G_OBJECT(s->widget), "jac-id"), "LEVEL", text);
}
static gboolean seek_timeout(gpointer data)
{
    SeekState *s = data;
    s->timer = 0;
    seek_emit(s);
    return G_SOURCE_REMOVE;
}
static void seek_unrealize(GtkWidget *widget, gpointer data)
{
    (void)widget; SeekState *s = data; seek_cancel_timer(s); s->dragging = FALSE;
}
static void seek_changed(GtkRange *range, gpointer data)
{
    SeekState *s = data;
    if (s->updating) return;
    double v = gtk_range_get_value(range);
    int n = (int)(v < 0 ? v - 0.5 : v + 0.5);
    if (v != n) {
        s->updating = TRUE;
        gtk_range_set_value(range, n);
        s->updating = FALSE;
    }
    if (!s->live && s->dragging) return;
    if (!s->live) { seek_emit(s); return; }
    gint64 remaining = (1000000 + s->rate - 1) / s->rate - (g_get_monotonic_time() - s->last_time);
    if (remaining <= 0) { seek_cancel_timer(s); seek_emit(s); }
    else if (!s->timer) s->timer = g_timeout_add((guint)((remaining + 999) / 1000), seek_timeout, s);
}
/* Capture pointer/touch boundaries without claiming GTK's own slider gesture. */
static gboolean seek_event(GtkEventControllerLegacy *controller, GdkEvent *event, gpointer data)
{
    (void)controller;
    SeekState *s = data;
    GdkEventType type = gdk_event_get_event_type(event);
    if ((type == GDK_BUTTON_PRESS && gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY) || type == GDK_TOUCH_BEGIN)
        s->dragging = TRUE;
    else if ((type == GDK_BUTTON_RELEASE && gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY) || type == GDK_TOUCH_END || type == GDK_TOUCH_CANCEL || type == GDK_GRAB_BROKEN) {
        s->dragging = FALSE;
        seek_cancel_timer(s);
        /* Run after GTK finishes processing the release. */
        s->timer = g_idle_add(seek_timeout, s);
    }
    return FALSE;
}
static gboolean seek_integer(const char *text, int *out)
{
    if (!text || !*text) return FALSE;
    const char *digits = text + (*text == '-' || *text == '+');
    if (!*digits || strspn(digits, "0123456789") != strlen(digits)) return FALSE;
    errno = 0;
    gint64 n = g_ascii_strtoll(text, NULL, 10);
    if (errno || n < -2147483647LL || n > 2147483647LL) return FALSE;
    *out = (int)n;
    return TRUE;
}
static const char *seek_command(JacApplication *a, const cJSON *o, const char *cmd)
{
    gboolean add = !strcmp(cmd, "ADDSEEK"), set = !strcmp(cmd, "SETSEEK");
    const char *add_keys[] = {"ID", "MIN", "MAX", "LEVEL", "LIVE", "RATE", "GRAVITY", "WEIGHT", NULL};
    const char *set_keys[] = {"ID", "LEVEL", NULL};
    const char *get_keys[] = {"ID", NULL};
    if (!allowed(o, add ? add_keys : set ? set_keys : get_keys)) return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    int n;
    if (!add) {
        if (!w) return "UNKNOWNID: control not found";
        SeekState *s = g_object_get_data(G_OBJECT(w), "jac-seek");
        if (!s) return "INVALIDCONTROL: incompatible control type";
        if (!set) {
            char text[32]; g_snprintf(text, sizeof text, "%d", seek_level(s));
            send_action(a, id, "LEVEL", text); return NULL;
        }
        if (!jac_field(o, "LEVEL")) return "MISSINGPARAM: LEVEL required";
        GtkAdjustment *adj = gtk_range_get_adjustment(GTK_RANGE(w));
        if (!seek_integer(jac_field(o, "LEVEL"), &n) || n < gtk_adjustment_get_lower(adj) || n > gtk_adjustment_get_upper(adj))
            return "INVALIDPARAM: LEVEL outside slider range";
        seek_cancel_timer(s);
        s->updating = TRUE;
        gtk_range_set_value(GTK_RANGE(w), n);
        s->updating = FALSE;
        s->sent = n;
        return NULL;
    }
    if (w) return "DUPLICATEID: ID already exists";
    int min, max, rate;
    if (!seek_integer(value(o, "MIN", "0"), &min) || !seek_integer(value(o, "MAX", "100"), &max) || min >= max)
        return "INVALIDPARAM: MIN must be less than MAX";
    n = min;
    if ((jac_field(o, "LEVEL") && !seek_integer(jac_field(o, "LEVEL"), &n)) || n < min || n > max)
        return "INVALIDPARAM: LEVEL outside slider range";
    if (!seek_integer(value(o, "RATE", "10"), &rate) || rate < 1 || rate > 1000)
        return "INVALIDPARAM: RATE outside 1..1000";
    const char *live = value(o, "LIVE", "ON");
    if (!valid_state(live)) return "INVALIDPARAM: invalid LIVE";
    const char *gravity = value(o, "GRAVITY", "LEFT");
    GtkAlign align;
    if (!strcmp(gravity, "LEFT")) align = GTK_ALIGN_START;
    else if (!strcmp(gravity, "CENTER")) align = GTK_ALIGN_CENTER;
    else if (!strcmp(gravity, "RIGHT")) align = GTK_ALIGN_END;
    else return "INVALIDPARAM: invalid GRAVITY";
    double weight = 0;
    const char *ws = jac_field(o, "WEIGHT");
    if (ws) {
        char *end; errno = 0; weight = g_ascii_strtod(ws, &end);
        if (errno || end == ws || *end || !isfinite(weight) || weight < 0 || weight > 1)
            return "INVALIDPARAM: invalid WEIGHT";
    }
    w = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, min, max, 1);
    gtk_scale_set_digits(GTK_SCALE(w), 0);
    gtk_scale_set_draw_value(GTK_SCALE(w), FALSE);
    gtk_range_set_value(GTK_RANGE(w), n);
    gtk_widget_set_size_request(w, 120, -1);
    gtk_widget_set_hexpand(w, weight > 0);
    gtk_widget_set_halign(w, weight > 0 ? GTK_ALIGN_FILL : align);
    SeekState *s = g_new0(SeekState, 1);
    s->a = a; s->widget = w; s->live = !strcmp(live, "ON"); s->rate = rate; s->sent = n;
    g_object_set_data_full(G_OBJECT(w), "jac-id", g_strdup(id), g_free);
    g_object_set_data_full(G_OBJECT(w), "jac-seek", s, seek_free);
    g_signal_connect(w, "value-changed", G_CALLBACK(seek_changed), s);
    g_signal_connect(w, "unrealize", G_CALLBACK(seek_unrealize), s);
    GtkEventController *events = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(events, GTK_PHASE_CAPTURE);
    g_signal_connect(events, "event", G_CALLBACK(seek_event), s);
    gtk_widget_add_controller(w, events);
    gtk_box_append(GTK_BOX(a->row), w);
    g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
    return NULL;
}

static const char *dispatch(JacApplication *a, const cJSON *o)
{
    const char *cmd = jac_field(o, "REQ");
    const char *id = jac_field(o, "ID");
    const char *text = value(o, "TEXT", "");
    const char *none[] = {NULL};
    const char *spacer[] = {"HEIGHT", NULL};
    const char *add[] = {"ID", "TEXT", "GRAVITY", "WEIGHT", "SIZE", NULL};
    const char *set[] = {"ID", "TEXT", NULL};
    if (!strcmp(cmd, "BLANK") || !strcmp(cmd, "NEWLINE")) {
        if (!allowed(o, none)) return "INVALIDPARAM: unexpected field";
        if (!strcmp(cmd, "BLANK")) blank(a); else new_row(a);
    } else if (!strcmp(cmd, "ADDSPACE") || !strcmp(cmd, "ADDLINE")) {
        if (!allowed(o, spacer)) return "INVALIDPARAM: unexpected field";
        gboolean line = !strcmp(cmd, "ADDLINE");
        const char *hs = value(o, "HEIGHT", line ? "1" : "MEDIUM");
        int h = height(a, hs);
        if (h < 0) return "INVALIDPARAM: invalid HEIGHT";
        GtkWidget *area = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_set_size_request(area, -1, h);
        if (line && h) {
            GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_widget_add_css_class(bar, "jac-divider");
            gtk_widget_set_size_request(bar, -1, size_percent(hs) ? 1 : h);
            gtk_widget_set_valign(bar, GTK_ALIGN_CENTER);
            gtk_widget_set_vexpand(bar, TRUE);
            gtk_box_append(GTK_BOX(area), bar);
        }
        gtk_box_append(GTK_BOX(a->content), area);
        new_row(a);
    } else if (!strcmp(cmd, "ADDTEXT")) {
        if (!allowed(o, add)) return "INVALIDPARAM: unexpected field";
        if (id && !valid_id(id)) return "INVALIDPARAM: invalid ID";
        if (id && g_hash_table_contains(a->controls, id)) return "DUPLICATEID: ID already exists";
        int percent = size_percent(value(o, "SIZE", "MEDIUM"));
        if (!percent) return "INVALIDPARAM: invalid SIZE";
        const char *gravity = value(o, "GRAVITY", "LEFT");
        float align;
        if (!strcmp(gravity, "LEFT")) align = 0;
        else if (!strcmp(gravity, "CENTER")) align = 0.5;
        else if (!strcmp(gravity, "RIGHT")) align = 1;
        else return "INVALIDPARAM: invalid GRAVITY";
        const char *weight = jac_field(o, "WEIGHT");
        double w = 0;
        if (weight) {
            char *end; errno = 0; w = g_ascii_strtod(weight, &end);
            if (errno || end == weight || *end || !isfinite(w) || w < 0 || w > 1)
                return "INVALIDPARAM: invalid WEIGHT";
        }
        GtkWidget *label = gtk_label_new(text);
        label_size(label, percent);
        gtk_label_set_xalign(GTK_LABEL(label), align);
        /* Initial GtkBox implementation: nonzero weights share extra width equally. */
        gtk_widget_set_hexpand(label, w > 0);
        gtk_box_append(GTK_BOX(a->row), label);
        if (id) g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(label));
    } else if (!strcmp(cmd, "SETTEXT")) {
        if (!allowed(o, set)) return "INVALIDPARAM: unexpected field";
        if (!id || !jac_field(o, "TEXT")) return "MISSINGPARAM: ID and TEXT required";
        if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
        GtkWidget *label = g_hash_table_lookup(a->controls, id);
        if (!label) return "UNKNOWNID: text control not found";
        if (!GTK_IS_LABEL(label)) return "INVALIDCONTROL: incompatible control type";
        gtk_label_set_text(GTK_LABEL(label), text);
    } else if (!strcmp(cmd, "ADDEDIT") || !strcmp(cmd, "SETEDIT") || !strcmp(cmd, "GETEDIT")) return edit_command(a, o, cmd);
    else if (!strcmp(cmd, "ADDSEEK") || !strcmp(cmd, "SETSEEK") || !strcmp(cmd, "GETSEEK")) return seek_command(a, o, cmd);
    else if (is_interactive(cmd)) return interactive(a, o, cmd);
    else return "UNKNOWNREQ: command not implemented or unrecognized";
    return NULL;
}
/* Error diagnostics intentionally preserve the original request, even when
 * it contains sensitive values. Ignore errors suppresses the entire entry. */
static void report_request_error(JacApplication *a, const char *error, const char *line)
{
    char *msg = g_strdup_printf("%s | Request: %s", error, line);
    jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR, msg);
    g_free(msg);
}
void jac_application_receive(JacApplication *a, const char *line)
{
    const char *error;
    if (!g_utf8_validate(line, -1, NULL)) {
        report_request_error(a, "INVALIDJSON: invalid UTF-8", line); return;
    }
    cJSON *o = jac_parse_request(line, &error);
    if (!o) {
        report_request_error(a, error, line);
        return;
    }
    a->receiving = TRUE;
    error = dispatch(a, o);
    a->receiving = FALSE;
    if (!error) {
        char *safe = diagnostic_json(a, o);
        if (safe) {
            jac_diagnostics_log_safe(a->diagnostics, JAC_RX, safe);
            /* Never retain manually entered edit contents in command history. */
            const char *cmd = jac_field(o, "REQ");
            if (!jac_field(o, "TEXT") || (strcmp(cmd, "ADDEDIT") && strcmp(cmd, "SETEDIT")))
                jac_diagnostics_remember(a->diagnostics, line);
            cJSON_free(safe);
        }
        if (a->pending_reply) jac_diagnostics_log_safe(a->diagnostics, JAC_TX, a->pending_reply);
    } else {
        report_request_error(a, error, line);
    }
    g_clear_pointer(&a->pending_reply, g_free);
    cJSON_Delete(o);
}

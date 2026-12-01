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
static void blank(JacApplication *a)
{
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
    a->controls = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    a->page = gtk_scrolled_window_new();
    a->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(a->content, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(a->page), a->content);
    new_row(a);
    return a;
}
GtkWidget *jac_application_page(JacApplication *a) { return a->page; }
void jac_application_free(JacApplication *a) { g_hash_table_destroy(a->controls); g_free(a->pending_reply); g_free(a); }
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
        if (a->receiving) {
            g_free(a->pending_reply);
            a->pending_reply = g_strdup(wire);
        } else jac_diagnostics_log_safe(a->diagnostics, JAC_TX, wire);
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
        g_hash_table_insert(a->controls, g_strdup(id), widget);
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
        if (id) g_hash_table_insert(a->controls, g_strdup(id), label);
    } else if (!strcmp(cmd, "SETTEXT")) {
        if (!allowed(o, set)) return "INVALIDPARAM: unexpected field";
        if (!id || !jac_field(o, "TEXT")) return "MISSINGPARAM: ID and TEXT required";
        if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
        GtkWidget *label = g_hash_table_lookup(a->controls, id);
        if (!label) return "UNKNOWNID: text control not found";
        if (!GTK_IS_LABEL(label)) return "INVALIDCONTROL: incompatible control type";
        gtk_label_set_text(GTK_LABEL(label), text);
    } else if (is_interactive(cmd)) return interactive(a, o, cmd);
    else return "UNKNOWNREQ: command not implemented or unrecognized";
    return NULL;
}
void jac_application_receive(JacApplication *a, const char *line)
{
    const char *error;
    if (!g_utf8_validate(line, -1, NULL)) {
        jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR, "INVALIDJSON: invalid UTF-8"); return;
    }
    cJSON *o = jac_parse_request(line, &error);
    if (o) {
        a->receiving = TRUE;
        error = dispatch(a, o);
        a->receiving = FALSE;
        /* Only successful, implemented commands are logged as RX.
         * Invalid and unsupported messages may contain secrets: never log them raw. */
        if (!error) {
            char *safe = cJSON_PrintUnformatted(o);
            if (safe) { jac_diagnostics_log_safe(a->diagnostics, JAC_RX, safe); cJSON_free(safe); }
        }
        if (!error && a->pending_reply)
            jac_diagnostics_log_safe(a->diagnostics, JAC_TX, a->pending_reply);
        g_clear_pointer(&a->pending_reply, g_free);
        cJSON_Delete(o);
    }
    if (error) jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR, error);
}

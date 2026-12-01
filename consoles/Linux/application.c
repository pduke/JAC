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
    GHashTable *labels;
};
static void new_row(JacApplication *a)
{
    a->row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(a->content), a->row);
}
static void blank(JacApplication *a)
{
    g_hash_table_remove_all(a->labels);
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(a->content)))
        gtk_box_remove(GTK_BOX(a->content), child);
    new_row(a);
}
JacApplication *jac_application_new(JacDiagnostics *d)
{
    JacApplication *a = g_new0(JacApplication, 1);
    a->diagnostics = d;
    a->labels = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    a->page = gtk_scrolled_window_new();
    a->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(a->content, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(a->page), a->content);
    new_row(a);
    return a;
}
GtkWidget *jac_application_page(JacApplication *a) { return a->page; }
void jac_application_free(JacApplication *a) { g_hash_table_destroy(a->labels); g_free(a); }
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
        if (id && g_hash_table_contains(a->labels, id)) return "DUPLICATEID: ID already exists";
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
        if (id) g_hash_table_insert(a->labels, g_strdup(id), label);
    } else if (!strcmp(cmd, "SETTEXT")) {
        if (!allowed(o, set)) return "INVALIDPARAM: unexpected field";
        if (!id || !jac_field(o, "TEXT")) return "MISSINGPARAM: ID and TEXT required";
        if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
        GtkWidget *label = g_hash_table_lookup(a->labels, id);
        if (!label) return "UNKNOWNID: text control not found";
        gtk_label_set_text(GTK_LABEL(label), text);
    } else return "UNKNOWNREQ: command not implemented or unrecognized";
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
        error = dispatch(a, o);
        /* Only successful, implemented display commands are logged as RX.
         * Invalid and unsupported messages may contain secrets: never log them raw. */
        if (!error) {
            char *safe = cJSON_PrintUnformatted(o);
            if (safe) { jac_diagnostics_log_safe(a->diagnostics, JAC_RX, safe); cJSON_free(safe); }
        }
        cJSON_Delete(o);
    }
    if (error) jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR, error);
}

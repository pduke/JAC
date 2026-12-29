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
#include "jac-version.h"
#include "protocol.h"
#include <string.h>
#include <math.h>
#include <errno.h>

/* A small console-side proportional container. No layout state is sent back
 * to the embedded application. Each child owns its relative weight. */
typedef struct { GtkWidget parent; GtkOrientation orientation; } JacLayout;
typedef GtkWidgetClass JacLayoutClass;
G_DEFINE_TYPE(JacLayout, jac_layout, GTK_TYPE_WIDGET)

static double layout_weight(GtkWidget *child)
{
    const double *w = g_object_get_data(G_OBJECT(child), "jac-layout-weight");
    return w ? *w : 0;
}
static void layout_set_weight(GtkWidget *child, double w)
{
    double *p = g_new(double, 1);
    *p = w;
    g_object_set_data_full(G_OBJECT(child), "jac-layout-weight", p, g_free);
    gtk_widget_queue_resize(child);
}
static gboolean parse_weight(const char *s, double *w)
{
    *w = 0;
    if (!s) return TRUE;
    char *end;
    errno = 0;
    *w = g_ascii_strtod(s, &end);
    return !errno && end != s && !*end && isfinite(*w) && *w >= 0;
}
static GtkAlign layout_valign(const cJSON *o)
{
    const char *s = jac_field(o, "VALIGN");
    if (!s || !strcmp(s, "CENTER")) return GTK_ALIGN_CENTER;
    if (!strcmp(s, "TOP")) return GTK_ALIGN_START;
    if (!strcmp(s, "BOTTOM")) return GTK_ALIGN_END;
    if (!strcmp(s, "FILL")) return GTK_ALIGN_FILL;
    return (GtkAlign)-1;
}
static void layout_measure(GtkWidget *widget, GtkOrientation orientation,
                           int for_size, int *minimum, int *natural,
                           int *min_baseline, int *nat_baseline)
{
    JacLayout *self = (JacLayout *)widget;
    (void)for_size;
    *minimum = *natural = 0;
    if (min_baseline) *min_baseline = -1;
    if (nat_baseline) *nat_baseline = -1;
    for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
         c = gtk_widget_get_next_sibling(c)) {
        if (!gtk_widget_should_layout(c)) continue;
        int mn, nt;
        gtk_widget_measure(c, orientation, -1, &mn, &nt, NULL, NULL);
        if (orientation == self->orientation) {
            *minimum += layout_weight(c) > 0 ? mn : nt;
            *natural += nt;
        } else {
            /* No automatic wrapping: preserve the natural cross-axis size. */
            *minimum = MAX(*minimum, self->orientation == GTK_ORIENTATION_VERTICAL ? mn : nt);
            *natural = MAX(*natural, nt);
        }
    }
}
typedef struct { GtkWidget *widget; int minimum, size; double weight; } JacSlot;
static void layout_allocate(GtkWidget *widget, int width, int height, int baseline)
{
    JacLayout *self = (JacLayout *)widget;
    gboolean horizontal = self->orientation == GTK_ORIENTATION_HORIZONTAL;
    int available = horizontal ? width : height;
    GArray *slots = g_array_new(FALSE, FALSE, sizeof(JacSlot));
    double largest = 0;
    (void)baseline;
    for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
         c = gtk_widget_get_next_sibling(c)) {
        if (!gtk_widget_should_layout(c)) continue;
        int mn, nt;
        gtk_widget_measure(c, self->orientation, -1, &mn, &nt, NULL, NULL);
        JacSlot s = {c, mn, nt, layout_weight(c)};
        if (s.weight == 0) available -= nt;
        else { largest = MAX(largest, s.weight); s.size = -1; }
        g_array_append_val(slots, s);
    }
    /* Freeze any weighted item whose proportional share is below its minimum.
     * Normalize weights to avoid overflow when summing large finite doubles. */
    double total = 0;
    for (guint i = 0; i < slots->len; ++i) {
        JacSlot *s = &g_array_index(slots, JacSlot, i);
        if (s->size < 0) { s->weight /= largest; total += s->weight; }
    }
    gboolean changed;
    do {
        changed = FALSE;
        for (guint i = 0; i < slots->len; ++i) {
            JacSlot *s = &g_array_index(slots, JacSlot, i);
            if (s->size >= 0) continue;
            if (total <= 0 || available <= 0 ||
                (double)available * s->weight / total < s->minimum) {
                s->size = s->minimum;
                available -= s->size;
                total -= s->weight;
                changed = TRUE;
            }
        }
    } while (changed);
    int position = 0;
    for (guint i = 0; i < slots->len; ++i) {
        JacSlot *s = &g_array_index(slots, JacSlot, i);
        if (s->size < 0) {
            s->size = total > 0 ? MAX(s->minimum, (int)(MAX(0, available) * (s->weight / total) + 0.5)) : s->minimum;
            available -= s->size;
            total -= s->weight;
        }
        GtkAllocation allocation = horizontal ? (GtkAllocation){position, 0, s->size, height}
                                               : (GtkAllocation){0, position, width, s->size};
        gtk_widget_size_allocate(s->widget, &allocation, -1);
        position += s->size;
    }
    g_array_free(slots, TRUE);
}
static void layout_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
    for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
         c = gtk_widget_get_next_sibling(c))
        if (gtk_widget_should_layout(c)) gtk_widget_snapshot_child(widget, c, snapshot);
}
static void layout_dispose(GObject *object)
{
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(object))))
        gtk_widget_unparent(child);
    G_OBJECT_CLASS(jac_layout_parent_class)->dispose(object);
}
static void jac_layout_class_init(JacLayoutClass *klass)
{
    G_OBJECT_CLASS(klass)->dispose = layout_dispose;
    klass->measure = layout_measure;
    klass->size_allocate = layout_allocate;
    klass->snapshot = layout_snapshot;
}
static void jac_layout_init(JacLayout *self) { (void)self; }
static GtkWidget *layout_new(GtkOrientation orientation)
{
    JacLayout *self = g_object_new(jac_layout_get_type(), NULL);
    self->orientation = orientation;
    return GTK_WIDGET(self);
}
static void layout_append(GtkWidget *parent, GtkWidget *child, double weight, GtkAlign align)
{
    layout_set_weight(child, weight);
    gtk_widget_set_valign(child, align);
    gtk_widget_set_parent(child, parent);
    gtk_widget_queue_resize(parent);
}

struct JacApplication {
    JacDiagnostics *diagnostics;
    GtkWidget *page, *viewport, *content, *row, *radio_group;
    GtkCssProvider *theme_css;
    GdkDisplay *theme_display;
    JacTheme theme;
    GtkWidget *test_content, *test_row, *test_radio_group;
    GHashTable *test_controls;
    char *test_title;
    gboolean switching;
    GHashTable *controls;
    gboolean receiving;
    char *pending_reply;
    GtkWidget *toast;
    guint toast_timer;
    GtkWidget *host_display;
    JacTitleHandler title_handler;
    gpointer host_data;
    JacSend send;
    gpointer send_data;
};
static void new_row(JacApplication *a)
{
    a->row = layout_new(GTK_ORIENTATION_HORIZONTAL);
    layout_append(a->content, a->row, 0, GTK_ALIGN_FILL);
}
static void cancel_all_seek(JacApplication *a);
static void cancel_all_color(JacApplication *a);
static void blank(JacApplication *a)
{
    a->radio_group = NULL;
    cancel_all_seek(a);
    cancel_all_color(a);
    g_hash_table_remove_all(a->controls);
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(a->content)))
        gtk_widget_unparent(child);
    new_row(a);
}
static GtkWidget *new_content(void)
{
    GtkWidget *content = layout_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_valign(content, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(content, TRUE);
    gtk_widget_set_vexpand(content, TRUE);
    gtk_widget_set_margin_start(content, 8);
    gtk_widget_set_margin_end(content, 8);
    gtk_widget_set_margin_top(content, 8);
    gtk_widget_set_margin_bottom(content, 8);
    return content;
}
JacApplication *jac_application_new(JacDiagnostics *d, GtkOverlay *overlay)
{
    JacApplication *a = g_new0(JacApplication, 1);
    a->diagnostics = d;
    a->controls = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
    a->page = gtk_scrolled_window_new();
    a->theme_display = g_object_ref(gtk_widget_get_display(a->page));
    a->theme_css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(a->theme_css, jac_theme_css(), -1);
    gtk_style_context_add_provider_for_display(a->theme_display,
        GTK_STYLE_PROVIDER(a->theme_css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION - 1);
    a->content = new_content();
    GtkScrolledWindow *scroll = GTK_SCROLLED_WINDOW(a->page);
    gtk_scrolled_window_set_policy(scroll, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    /* Keep conventional scrollbars visible whenever content overflows. */
    gtk_scrolled_window_set_overlay_scrolling(scroll, FALSE);
    /* The viewport may shrink independently of the application content. */
    gtk_scrolled_window_set_min_content_width(scroll, 0);
    gtk_scrolled_window_set_min_content_height(scroll, 0);
    gtk_scrolled_window_set_propagate_natural_width(scroll, FALSE);
    gtk_scrolled_window_set_propagate_natural_height(scroll, FALSE);
    GtkWidget *viewport = a->viewport = gtk_viewport_new(NULL, NULL);
    gtk_scrollable_set_hscroll_policy(GTK_SCROLLABLE(viewport), GTK_SCROLL_MINIMUM);
    gtk_scrollable_set_vscroll_policy(GTK_SCROLLABLE(viewport), GTK_SCROLL_MINIMUM);
    gtk_viewport_set_child(GTK_VIEWPORT(viewport), a->content);
    gtk_scrolled_window_set_child(scroll, viewport);
    new_row(a);
    a->toast = gtk_label_new(NULL);
    gtk_widget_add_css_class(a->toast, "jac-toast");
    gtk_widget_set_halign(a->toast, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(a->toast, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(a->toast, 42);
    gtk_widget_set_margin_start(a->toast, 12);
    gtk_widget_set_margin_end(a->toast, 12);
    gtk_label_set_wrap(GTK_LABEL(a->toast), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(a->toast), 60);
    gtk_widget_set_can_target(a->toast, FALSE);
    gtk_widget_set_visible(a->toast, FALSE);
    gtk_overlay_add_overlay(overlay, a->toast);
    g_object_ref(a->toast);
    return a;
}
GtkWidget *jac_application_page(JacApplication *a) { return a->page; }
void jac_application_set_theme(JacApplication *a, JacTheme theme)
{
    if (!a) return;
    if ((unsigned)theme >= JAC_THEME_COUNT) theme=JAC_THEME_NORMAL;
    if (a->theme == theme) return;
    const char *old=jac_theme_class(a->theme), *next=jac_theme_class(theme);
    if (old) gtk_widget_remove_css_class(a->page,old);
    if (next) gtk_widget_add_css_class(a->page,next);
    a->theme=theme;
}
void jac_application_free(JacApplication *a)
{
    a->switching = TRUE;
    gtk_style_context_remove_provider_for_display(a->theme_display,GTK_STYLE_PROVIDER(a->theme_css));
    g_object_unref(a->theme_css);
    g_object_unref(a->theme_display);
    if (a->toast_timer) g_source_remove(a->toast_timer);
    g_object_unref(a->toast);
    cancel_all_seek(a); cancel_all_color(a);
    g_hash_table_remove_all(a->controls);
    g_hash_table_destroy(a->controls);
    /* The parked test screen has no active timers or dialogs. */
    if (a->test_controls) {
        g_hash_table_remove_all(a->test_controls);
        g_hash_table_destroy(a->test_controls);
        g_object_unref(a->test_content);
    }
    g_free(a->test_title);
    g_free(a->pending_reply);
    g_free(a);
}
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
    if ((!strcmp(value(o,"REQ",""),"LOGWRITE") || (w && g_object_get_data(G_OBJECT(w), "jac-redact"))) && jac_field(o, "TEXT")) {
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
/* Common outgoing-message boundary; owns no reference to the object. */
static gboolean send_reply(JacApplication *a, const cJSON *o)
{
    char *wire = cJSON_PrintUnformatted(o);
    if (!wire) return FALSE;
    /* Send the unredacted wire representation, log only the safe copy. */
    if (a->send && !a->send(a->send_data, wire)) {cJSON_free(wire);return FALSE;}
    char *safe = diagnostic_json(a, o);
    cJSON_free(wire);
    if (!safe) return FALSE;
    if (a->receiving) {
        g_free(a->pending_reply);
        a->pending_reply = g_strdup(safe);
    } else jac_diagnostics_log_safe(a->diagnostics, JAC_TX, safe);
    cJSON_free(safe);
    return TRUE;
}
static void send_action(JacApplication *a, const char *id,
                        const char *key, const char *val)
{
    cJSON *o = cJSON_CreateObject();
    if (!(o && cJSON_AddStringToObject(o, "REP", "ACTION") &&
        cJSON_AddStringToObject(o, "ID", id) &&
        (!key || cJSON_AddStringToObject(o, key, val)) && send_reply(a, o)))
        jac_diagnostics_log_safe(a->diagnostics, JAC_ERROR,
                                    "INTERNAL: unable to construct ACTION");
    cJSON_Delete(o);
}
static gboolean active_control(JacApplication *a, GtkWidget *widget)
{
    if (a->switching) return FALSE;
    const char *id = g_object_get_data(G_OBJECT(widget), "jac-id");
    return id && g_hash_table_lookup(a->controls, id) == widget;
}
static void switch_changed(GObject *widget, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    if (!active_control(data, GTK_WIDGET(widget))) return;
    send_action(data, g_object_get_data(widget, "jac-id"), "STATE",
                gtk_switch_get_active(GTK_SWITCH(widget)) ? "ON" : "OFF");
}
static void check_changed(GtkCheckButton *widget, gpointer data)
{
    if (!active_control(data, GTK_WIDGET(widget))) return;
    send_action(data, g_object_get_data(G_OBJECT(widget), "jac-id"), "STATE",
                gtk_check_button_get_active(widget) ? "ON" : "OFF");
}
static void button_clicked(GtkButton *widget, gpointer data)
{
    if (!active_control(data, GTK_WIDGET(widget))) return;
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
/* Style overrides belong to the individual widget, including on retained test
 * screens. Only validated RGB digits reach CSS; DEFAULT removes an override. */
static gboolean parse_color(const char *text, guint32 *rgb);
typedef struct {
    char fg[7], bg[7], border[7];
    GtkCssProvider *provider;
} ControlStyle;
static void style_free(gpointer data)
{
    ControlStyle *s = data;
    g_object_unref(s->provider);
    g_free(s);
}
static gboolean style_valid(const cJSON *o)
{
    const char *keys[] = {"FGCOLOR", "BGCOLOR", "BORDERCOLOR", NULL};
    guint32 rgb;
    for (int i = 0; keys[i]; ++i) {
        const char *v = jac_field(o, keys[i]);
        if (v && strcmp(v, "DEFAULT") && !parse_color(v, &rgb)) return FALSE;
    }
    return TRUE;
}
static void style_apply(GtkWidget *widget, const cJSON *o)
{
    const char *fg = jac_field(o, "FGCOLOR"), *bg = jac_field(o, "BGCOLOR");
    const char *border = jac_field(o, "BORDERCOLOR");
    if (!fg && !bg && !border) return;
    ControlStyle *s = g_object_get_data(G_OBJECT(widget), "jac-style");
    if (!s) {
        s = g_new0(ControlStyle, 1);
        s->provider = gtk_css_provider_new();
        gtk_style_context_add_provider(gtk_widget_get_style_context(widget),
            GTK_STYLE_PROVIDER(s->provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        if (GTK_IS_BUTTON(widget)) {
            GtkWidget *label = gtk_button_get_child(GTK_BUTTON(widget));
            gtk_style_context_add_provider(gtk_widget_get_style_context(label),
                GTK_STYLE_PROVIDER(s->provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        }
        g_object_set_data_full(G_OBJECT(widget), "jac-style", s, style_free);
    }
    if (fg) g_strlcpy(s->fg, !strcmp(fg, "DEFAULT") ? "" : fg, sizeof s->fg);
    if (bg) g_strlcpy(s->bg, !strcmp(bg, "DEFAULT") ? "" : bg, sizeof s->bg);
    if (border) g_strlcpy(s->border, !strcmp(border, "DEFAULT") ? "" : border, sizeof s->border);
    GString *css = g_string_new("");
    if (*s->fg) g_string_append_printf(css, "* { color: #%s; } ", s->fg);
    if (*s->border) {
        if (GTK_IS_BUTTON(widget))
            g_string_append_printf(css, "button { border-style: solid; border-width: 1px; border-color: #%s; } ", s->border);
        else
            g_string_append_printf(css, "label { border-style: solid; border-width: 1px; border-color: #%s; } ", s->border);
    }
    if (*s->bg) {
        g_string_append_printf(css, "%s { background-color: #%s; background-image: none; } ",
            GTK_IS_BUTTON(widget) ? "button" : "label", s->bg);
        if (GTK_IS_BUTTON(widget)) {
            guint32 rgb;
            if (parse_color(s->bg, &rgb)) {
                unsigned int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
                unsigned int luminance = (299 * r + 587 * g + 114 * b) / 1000;
                /* At the ends of the RGB range, use the opposite direction
                 * so hover and active still differ from the base color. */
                const char *hover = luminance >= 220 ? "black" : "white";
                const char *active = luminance <= 35 ? "white" : "black";
                const char *focus = luminance >= 128 ? "black" : "white";
                g_string_append_printf(css,
                    "button:hover:not(:disabled) { background-color: mix(#%s, %s, 0.16); } "
                    "button:active:not(:disabled) { background-color: mix(#%s, %s, 0.30); } "
                    "button:focus-visible { outline-style: solid; outline-width: 2px; "
                    "outline-color: %s; outline-offset: -3px; } ",
                    s->bg, hover, s->bg, active, focus);
            }
        }
    }
    if (GTK_IS_BUTTON(widget) && (*s->fg || *s->bg || *s->border))
        g_string_append(css, "button:disabled { opacity: 0.55; } ");
    gtk_css_provider_load_from_data(s->provider, css->str, -1);
    g_string_free(css, TRUE);
}
static const char *style_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {"ID", "FGCOLOR", "BGCOLOR", "BORDERCOLOR", NULL};
    const char *id = jac_field(o, "ID");
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    if (!jac_field(o, "FGCOLOR") && !jac_field(o, "BGCOLOR") && !jac_field(o, "BORDERCOLOR"))
        return "MISSINGPARAM: at least one style field required";
    if (!style_valid(o)) return "INVALIDPARAM: style color must be six hexadecimal digits or DEFAULT";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    if (!w) return "UNKNOWNID: control not found";
    if (!GTK_IS_LABEL(w) && (!GTK_IS_BUTTON(w) || g_object_get_data(G_OBJECT(w), "jac-color")))
        return "INVALIDCONTROL: incompatible control type";
    style_apply(w, o);
    return NULL;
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
    const char *add_state[] = {"ID", "TEXT", "STATE", "GRAVITY", "WEIGHT", "VALIGN", "SIZE", NULL};
    const char *add_button[] = {"ID", "TEXT", "GRAVITY", "WEIGHT", "VALIGN", "SIZE", "FGCOLOR", "BGCOLOR", "BORDERCOLOR", NULL};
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
        if (!style_valid(o)) return "INVALIDPARAM: style color must be six hexadecimal digits or DEFAULT";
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
            if (errno || end == weight || *end || !isfinite(w) || w < 0)
                return "INVALIDPARAM: invalid WEIGHT";
        }
        const char *state = value(o, "STATE", "OFF");
        if ((sw || check) && !valid_state(state)) return "INVALIDPARAM: invalid STATE";
        GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_hexpand(outer, w > 0);
        gtk_widget_set_hexpand(inner, TRUE);
        gtk_widget_set_halign(inner, w > 0 && !sw && !check && !jac_field(o, "GRAVITY") ? GTK_ALIGN_FILL : align);
        gtk_widget_set_valign(inner, layout_valign(o));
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
            gtk_widget_add_css_class(widget, JAC_APP_BUTTON_CLASS);
            gtk_widget_set_margin_start(widget, JAC_APP_BUTTON_GAP);
            gtk_widget_set_margin_end(widget, JAC_APP_BUTTON_GAP);
            gtk_widget_set_margin_top(widget, JAC_APP_BUTTON_GAP);
            gtk_widget_set_margin_bottom(widget, JAC_APP_BUTTON_GAP);
            GtkWidget *label = gtk_label_new(text);
            label_size(label, percent);
            gtk_button_set_child(GTK_BUTTON(widget), label);
            bind_control(widget, id, "clicked", G_CALLBACK(button_clicked), a);
            style_apply(widget, o);
        }
        gtk_widget_set_valign(widget, layout_valign(o));
        if (!sw && !check && w > 0 && !jac_field(o, "GRAVITY")) gtk_widget_set_hexpand(widget, TRUE);
        gtk_box_append(GTK_BOX(inner), widget);
        layout_append(a->row, outer, w, layout_valign(o));
        g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(widget));
        return NULL;
    }
    if (!widget) return "UNKNOWNID: control not found";
    if ((sw && !GTK_IS_SWITCH(widget)) || (check && (!GTK_IS_CHECK_BUTTON(widget) || g_object_get_data(G_OBJECT(widget), "jac-radio-group"))) ||
        (!sw && !check && (!GTK_IS_BUTTON(widget) || g_object_get_data(G_OBJECT(widget), "jac-color"))))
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
    if (a->receiving || !active_control(a, w) || !gtk_widget_get_root(w)) return;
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
    const char *add_keys[] = {"ID", "TEXT", "TYPE", "LENGTH", "GRAVITY", "WEIGHT", "VALIGN", "SIZE", "LOG", NULL};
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
        if (errno || end == weight || *end || !isfinite(weight_value) || weight_value < 0)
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
    gtk_widget_set_valign(w, layout_valign(o));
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
    layout_append(a->row, w, weight_value, layout_valign(o));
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
    if (n == s->sent || !active_control(s->a, s->widget) || !gtk_widget_get_root(s->widget)) return;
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
    if (s->updating || !active_control(s->a, s->widget)) return;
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
    if (!active_control(s->a, s->widget)) return FALSE;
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
    const char *add_keys[] = {"ID", "MIN", "MAX", "LEVEL", "LIVE", "RATE", "GRAVITY", "WEIGHT", "VALIGN", NULL};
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
        if (errno || end == ws || *end || !isfinite(weight) || weight < 0)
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
    layout_append(a->row, w, weight, layout_valign(o));
    g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
    return NULL;
}

/* Color controls use GTK's chooser dialog and console-side RGB rendering. */
typedef struct {
    JacApplication *a;
    GtkWidget *widget, *swatch, *dialog;
    gboolean picker, circle, live;
    guint rate, timer;
    guint32 color, original, sent, preview;
    gint64 last_time;
} ColorState;

static gboolean parse_color(const char *text, guint32 *rgb)
{
    if (!text || strlen(text) != 6 || strspn(text, "0123456789ABCDEFabcdef") != 6)
        return FALSE;
    *rgb = (guint32)g_ascii_strtoull(text, NULL, 16);
    return TRUE;
}
static void color_text(guint32 rgb, char text[7])
{
    g_snprintf(text, 7, "%06X", (unsigned int)rgb);
}
static GdkRGBA color_rgba(guint32 rgb)
{
    GdkRGBA rgba = {((rgb >> 16) & 255) / 255.0f,
                    ((rgb >> 8) & 255) / 255.0f,
                    (rgb & 255) / 255.0f, 1.0f};
    return rgba;
}
static guint32 color_from_chooser(GtkWidget *dialog)
{
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(dialog), &rgba);
    return ((guint32)(CLAMP(rgba.red, 0.0f, 1.0f) * 255 + .5f) << 16) |
           ((guint32)(CLAMP(rgba.green, 0.0f, 1.0f) * 255 + .5f) << 8) |
           (guint32)(CLAMP(rgba.blue, 0.0f, 1.0f) * 255 + .5f);
}
static void color_draw(GtkDrawingArea *area, cairo_t *cr, int width, int h, gpointer data)
{
    (void)area;
    ColorState *s = data;
    GdkRGBA rgba = color_rgba(s->color);
    double d = MIN(width, h) - 2.0;
    if (d <= 0) return;
    if (s->circle) cairo_arc(cr, width / 2.0, h / 2.0, d / 2.0, 0, 2 * G_PI);
    else cairo_rectangle(cr, (width - d) / 2, (h - d) / 2, d, d);
    cairo_set_source_rgb(cr, rgba.red, rgba.green, rgba.blue);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, .5, .5, .5, .8);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}
static void color_cancel_timer(ColorState *s)
{
    if (s->timer) { g_source_remove(s->timer); s->timer = 0; }
}
static void color_emit(ColorState *s, guint32 rgb)
{
    if (rgb == s->sent || !active_control(s->a, s->widget)) return;
    char text[7]; color_text(rgb, text);
    s->sent = rgb;
    s->last_time = g_get_monotonic_time();
    send_action(s->a, g_object_get_data(G_OBJECT(s->widget), "jac-id"), "COLOR", text);
}
static void color_update(ColorState *s, guint32 rgb)
{
    s->color = rgb;
    gtk_widget_queue_draw(s->swatch);
}
static gboolean color_timeout(gpointer data)
{
    ColorState *s = data;
    s->timer = 0;
    if (s->dialog && s->live) color_emit(s, s->preview);
    return G_SOURCE_REMOVE;
}
static void color_changed(GObject *dialog, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    ColorState *s = data;
    s->preview = color_from_chooser(GTK_WIDGET(dialog));
    if (!s->live) return;
    color_update(s, s->preview);
    gint64 remaining = (1000000 + s->rate - 1) / s->rate - (g_get_monotonic_time() - s->last_time);
    if (remaining <= 0) { color_cancel_timer(s); color_emit(s, s->preview); }
    else if (!s->timer) s->timer = g_timeout_add((guint)((remaining + 999) / 1000), color_timeout, s);
}
/* Disconnect before destroying the dialog; no callbacks survive BLANK/SET. */
static void color_close(ColorState *s)
{
    color_cancel_timer(s);
    if (s->dialog) {
        GtkWidget *dialog = s->dialog;
        s->dialog = NULL;
        g_signal_handlers_disconnect_by_data(dialog, s);
        gtk_window_destroy(GTK_WINDOW(dialog));
        g_object_unref(dialog);
    }
}
static void color_finish(ColorState *s, gboolean accept)
{
    guint32 rgb = accept ? color_from_chooser(s->dialog) : s->original;
    color_close(s);
    color_update(s, rgb);
    color_emit(s, rgb); /* cancel restores the last transmitted preview, if needed */
}
static void color_response(GtkDialog *dialog, int response, gpointer data)
{
    (void)dialog;
    color_finish(data, response == GTK_RESPONSE_OK || response == GTK_RESPONSE_ACCEPT);
}
static gboolean color_close_request(GtkWindow *dialog, gpointer data)
{
    (void)dialog;
    color_finish(data, FALSE);
    return TRUE;
}
static void color_clicked(GtkButton *button, gpointer data)
{
    ColorState *s = data;
    if (!active_control(s->a, s->widget)) return;
    if (s->dialog) { gtk_window_present(GTK_WINDOW(s->dialog)); return; }
    GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(button));
    if (!GTK_IS_WINDOW(root)) return;
    s->original = s->preview = s->sent = s->color;
    s->last_time = 0;
    s->dialog = gtk_color_chooser_dialog_new("Select color", GTK_WINDOW(root));
    g_object_ref_sink(s->dialog);
    gtk_window_set_modal(GTK_WINDOW(s->dialog), TRUE);
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(s->dialog), FALSE);
    GdkRGBA rgba = color_rgba(s->color);
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(s->dialog), &rgba);
    g_signal_connect(s->dialog, "notify::rgba", G_CALLBACK(color_changed), s);
    g_signal_connect(s->dialog, "response", G_CALLBACK(color_response), s);
    g_signal_connect(s->dialog, "close-request", G_CALLBACK(color_close_request), s);
    gtk_window_present(GTK_WINDOW(s->dialog));
}
static void color_free(gpointer data)
{
    ColorState *s = data;
    color_close(s);
    g_free(s);
}
static void cancel_all_color(JacApplication *a)
{
    GHashTableIter iter; gpointer widget;
    g_hash_table_iter_init(&iter, a->controls);
    while (g_hash_table_iter_next(&iter, NULL, &widget)) {
        ColorState *s = g_object_get_data(G_OBJECT(widget), "jac-color");
        if (s) color_close(s);
    }
}
static const char *color_command(JacApplication *a, const cJSON *o, const char *cmd)
{
    gboolean add = g_str_has_prefix(cmd, "ADD"), set = g_str_has_prefix(cmd, "SET");
    gboolean picker = !g_str_has_suffix(cmd, "DISPLAY");
    const char *pick_keys[] = {"ID", "COLOR", "LIVE", "RATE", "SIZE", "GRAVITY", "WEIGHT", "VALIGN", NULL};
    const char *display_keys[] = {"ID", "COLOR", "SHAPE", "SIZE", "GRAVITY", "WEIGHT", "VALIGN", NULL};
    const char *set_keys[] = {"ID", "COLOR", NULL};
    const char *get_keys[] = {"ID", NULL};
    if (!allowed(o, add ? (picker ? pick_keys : display_keys) : set ? set_keys : get_keys))
        return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id && (!add || picker)) return "MISSINGPARAM: ID required";
    if (id && !valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = id ? g_hash_table_lookup(a->controls, id) : NULL;
    guint32 rgb;
    if (!add) {
        if (!w) return "UNKNOWNID: control not found";
        ColorState *s = g_object_get_data(G_OBJECT(w), "jac-color");
        if (!s || s->picker != picker) return "INVALIDCONTROL: incompatible control type";
        if (!set) {
            char text[7]; color_text(s->color, text); send_action(a, id, "COLOR", text); return NULL;
        }
        if (!jac_field(o, "COLOR")) return "MISSINGPARAM: COLOR required";
        if (!parse_color(jac_field(o, "COLOR"), &rgb)) return "INVALIDPARAM: COLOR must be six hexadecimal digits";
        /* SET supersedes any open selection without emitting ACTION. */
        color_close(s); color_update(s, rgb); s->sent = rgb;
        return NULL;
    }
    if (w) return "DUPLICATEID: ID already exists";
    if (!parse_color(value(o, "COLOR", "000000"), &rgb)) return "INVALIDPARAM: COLOR must be six hexadecimal digits";
    const char *shape = value(o, "SHAPE", "CIRCLE");
    if (strcmp(shape, "CIRCLE") && strcmp(shape, "BOX")) return "INVALIDPARAM: invalid SHAPE";
    const char *live = value(o, "LIVE", "OFF");
    if (!valid_state(live)) return "INVALIDPARAM: invalid LIVE";
    int rate;
    if (!seek_integer(value(o, "RATE", "10"), &rate) || rate < 1 || rate > 1000)
        return "INVALIDPARAM: RATE outside 1..1000";
    const char *size = value(o, "SIZE", "MEDIUM");
    int percent = size_percent(size);
    if (!percent) return "INVALIDPARAM: invalid SIZE";
    int d = height(a, size);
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
        if (errno || end == ws || *end || !isfinite(weight) || weight < 0)
            return "INVALIDPARAM: invalid WEIGHT";
    }
    ColorState *s = g_new0(ColorState, 1);
    s->a = a; s->picker = picker; s->circle = !picker && !strcmp(shape, "CIRCLE");
    s->live = !strcmp(live, "ON"); s->rate = rate; s->color = s->sent = rgb;
    s->swatch = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(s->swatch), picker ? d * 2 : d);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(s->swatch), d);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(s->swatch), color_draw, s, NULL);
    w = picker ? gtk_button_new() : s->swatch;
    s->widget = w;
    if (picker) {
        gtk_button_set_child(GTK_BUTTON(w), s->swatch);
        gtk_widget_set_tooltip_text(w, "Select color");
        g_signal_connect(w, "clicked", G_CALLBACK(color_clicked), s);
    }
    g_object_set_data_full(G_OBJECT(w), "jac-color", s, color_free);
    if (id) g_object_set_data_full(G_OBJECT(w), "jac-id", g_strdup(id), g_free);
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(outer, weight > 0);
    gtk_widget_set_hexpand(inner, TRUE);
    gtk_widget_set_halign(inner, align);
    gtk_widget_set_valign(w, layout_valign(o));
    gtk_box_append(GTK_BOX(inner), w);
    gtk_box_append(GTK_BOX(outer), inner);
    layout_append(a->row, outer, weight, layout_valign(o));
    if (id) g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
    return NULL;
}

/* Radio groups own their members through the GTK widget tree. */
static void radio_changed(GtkCheckButton *button, gpointer data)
{
    JacApplication *a = data;
    if (a->receiving || !active_control(a, GTK_WIDGET(button)) || !gtk_check_button_get_active(button)) return;
    GtkWidget *group = g_object_get_data(G_OBJECT(button), "jac-radio-group");
    send_action(a, g_object_get_data(G_OBJECT(group), "jac-radio-id"),
                "SELECTED", g_object_get_data(G_OBJECT(button), "jac-id"));
}
static const char *radio_command(JacApplication *a, const cJSON *o, const char *cmd)
{
    const char *group_keys[] = {"ID", "ORIENTATION", "WEIGHT", "VALIGN", NULL};
    const char *button_keys[] = {"ID", "TEXT", "STATE", "SIZE", NULL};
    const char *set_keys[] = {"ID", "SELECTED", NULL};
    const char *get_keys[] = {"ID", NULL};
    gboolean group = !strcmp(cmd, "RADIOGROUP");
    gboolean add = !strcmp(cmd, "ADDRADIOBUTTON");
    gboolean set = !strcmp(cmd, "SETRADIOGROUP");
    if (!allowed(o, group ? group_keys : add ? button_keys : set ? set_keys : get_keys))
        return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    if (group || add) {
        if (w) return "DUPLICATEID: ID already exists";
        if (group) {
            const char *orientation = value(o, "ORIENTATION", "HORIZONTAL");
            if (strcmp(orientation, "HORIZONTAL") && strcmp(orientation, "VERTICAL"))
                return "INVALIDPARAM: invalid ORIENTATION";
            double weight;
            if (!parse_weight(jac_field(o, "WEIGHT"), &weight)) return "INVALIDPARAM: invalid WEIGHT";
            w = gtk_box_new(!strcmp(orientation, "VERTICAL") ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 6);
            g_object_set_data_full(G_OBJECT(w), "jac-radio-id", g_strdup(id), g_free);
            layout_append(a->row, w, weight, layout_valign(o));
            a->radio_group = w;
        } else {
            if (!a->radio_group) return "INVALIDCONTROL: no open radio group";
            const char *state = value(o, "STATE", "OFF");
            int percent = size_percent(value(o, "SIZE", "MEDIUM"));
            if (!valid_state(state)) return "INVALIDPARAM: invalid STATE";
            if (!percent) return "INVALIDPARAM: invalid SIZE";
            w = gtk_check_button_new();
            GtkWidget *label = gtk_label_new(value(o, "TEXT", ""));
            label_size(label, percent);
            gtk_check_button_set_child(GTK_CHECK_BUTTON(w), label);
            GtkWidget *first = gtk_widget_get_first_child(a->radio_group);
            if (first) gtk_check_button_set_group(GTK_CHECK_BUTTON(w), GTK_CHECK_BUTTON(first));
            g_object_set_data(G_OBJECT(w), "jac-radio-group", a->radio_group);
            g_object_set_data_full(G_OBJECT(w), "jac-id", g_strdup(id), g_free);
            gtk_box_append(GTK_BOX(a->radio_group), w);
            if (!strcmp(state, "ON")) gtk_check_button_set_active(GTK_CHECK_BUTTON(w), TRUE);
            g_signal_connect(w, "toggled", G_CALLBACK(radio_changed), a);
        }
        g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
        return NULL;
    }
    if (!w) return "UNKNOWNID: radio group not found";
    if (!g_object_get_data(G_OBJECT(w), "jac-radio-id")) return "INVALIDCONTROL: incompatible control type";
    if (set) {
        const char *selected = jac_field(o, "SELECTED");
        if (!selected) return "MISSINGPARAM: SELECTED required";
        if (!*selected) {
            for (GtkWidget *b = gtk_widget_get_first_child(w); b; b = gtk_widget_get_next_sibling(b))
                gtk_check_button_set_active(GTK_CHECK_BUTTON(b), FALSE);
        } else {
            if (!valid_id(selected)) return "INVALIDPARAM: invalid SELECTED";
            GtkWidget *b = g_hash_table_lookup(a->controls, selected);
            if (!b) return "UNKNOWNID: radio button not found";
            if (g_object_get_data(G_OBJECT(b), "jac-radio-group") != w)
                return "INVALIDCONTROL: button is not a member of this group";
            gtk_check_button_set_active(GTK_CHECK_BUTTON(b), TRUE);
        }
    } else {
        const char *selected = "";
        for (GtkWidget *b = gtk_widget_get_first_child(w); b; b = gtk_widget_get_next_sibling(b))
            if (gtk_check_button_get_active(GTK_CHECK_BUTTON(b))) {
                selected = g_object_get_data(G_OBJECT(b), "jac-id"); break;
            }
        send_action(a, id, "SELECTED", selected);
    }
    return NULL;
}

/* Selection lists use a console-owned string model and zero-based indexes. */
static void list_changed(GObject *object, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    JacApplication *a = data;
    if (a->receiving || !active_control(a, GTK_WIDGET(object))) return;
    guint index = gtk_drop_down_get_selected(GTK_DROP_DOWN(object));
    char text[32];
    if (index == GTK_INVALID_LIST_POSITION) strcpy(text, "-1");
    else g_snprintf(text, sizeof text, "%u", index);
    send_action(a, g_object_get_data(object, "jac-id"), "INDEX", text);
}
static void list_bind_label(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
    (void)factory;
    GtkWidget *label = gtk_label_new(NULL);
    label_size(label, GPOINTER_TO_INT(data));
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_list_item_set_child(item, label);
}
static void list_bind_text(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
    (void)factory; (void)data;
    GtkStringObject *object = GTK_STRING_OBJECT(gtk_list_item_get_item(item));
    gtk_label_set_text(GTK_LABEL(gtk_list_item_get_child(item)), gtk_string_object_get_string(object));
}
static const char *list_command(JacApplication *a, const cJSON *o, const char *cmd)
{
    const char *create_keys[] = {"ID", "GRAVITY", "WEIGHT", "VALIGN", "SIZE", NULL};
    const char *item_keys[] = {"ID", "TEXT", NULL};
    const char *set_keys[] = {"ID", "INDEX", NULL};
    const char *get_keys[] = {"ID", NULL};
    gboolean create = !strcmp(cmd, "ADDLIST");
    gboolean append = !strcmp(cmd, "ADDLISTITEM");
    gboolean set = !strcmp(cmd, "SETLIST");
    if (!allowed(o, create ? create_keys : append ? item_keys : set ? set_keys : get_keys))
        return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    if (create) {
        if (w) return "DUPLICATEID: ID already exists";
        int percent = size_percent(value(o, "SIZE", "MEDIUM"));
        if (!percent) return "INVALIDPARAM: invalid SIZE";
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
            if (errno || end == ws || *end || !isfinite(weight) || weight < 0)
                return "INVALIDPARAM: invalid WEIGHT";
        }
        GtkStringList *model = gtk_string_list_new(NULL);
        /* gtk_drop_down_new takes ownership of the model reference. */
        w = gtk_drop_down_new(G_LIST_MODEL(model), NULL);
        GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
        g_signal_connect(factory, "setup", G_CALLBACK(list_bind_label), GINT_TO_POINTER(percent));
        g_signal_connect(factory, "bind", G_CALLBACK(list_bind_text), NULL);
        gtk_drop_down_set_factory(GTK_DROP_DOWN(w), factory);
        gtk_drop_down_set_list_factory(GTK_DROP_DOWN(w), factory);
        g_object_unref(factory);
        GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(outer, weight > 0);
        gtk_widget_set_hexpand(inner, TRUE);
        gtk_widget_set_halign(inner, weight > 0 && !jac_field(o, "GRAVITY") ? GTK_ALIGN_FILL : align);
        if (weight > 0 && !jac_field(o, "GRAVITY")) gtk_widget_set_hexpand(w, TRUE);
        gtk_widget_set_valign(w, layout_valign(o));
        gtk_box_append(GTK_BOX(inner), w);
        gtk_box_append(GTK_BOX(outer), inner);
        layout_append(a->row, outer, weight, layout_valign(o));
        g_object_set_data_full(G_OBJECT(w), "jac-id", g_strdup(id), g_free);
        g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(w));
        g_signal_connect(w, "notify::selected", G_CALLBACK(list_changed), a);
        return NULL;
    }
    if (!w) return "UNKNOWNID: list not found";
    if (!GTK_IS_DROP_DOWN(w)) return "INVALIDCONTROL: incompatible control type";
    GtkDropDown *drop = GTK_DROP_DOWN(w);
    GtkStringList *model = GTK_STRING_LIST(gtk_drop_down_get_model(drop));
    guint count = g_list_model_get_n_items(G_LIST_MODEL(model));
    if (append) {
        const char *text = jac_field(o, "TEXT");
        if (!text) return "MISSINGPARAM: TEXT required";
        gtk_string_list_append(model, text);
        if (!count) gtk_drop_down_set_selected(drop, 0);
    } else if (set) {
        const char *text = jac_field(o, "INDEX");
        if (!text) return "MISSINGPARAM: INDEX required";
        if (!*text || strspn(text, "0123456789") != strlen(text))
            return "INVALIDPARAM: invalid INDEX";
        errno = 0;
        guint64 index = g_ascii_strtoull(text, NULL, 10);
        if (errno || index >= count) return "INVALIDPARAM: INDEX out of range";
        gtk_drop_down_set_selected(drop, (guint)index);
    } else {
        guint index = gtk_drop_down_get_selected(drop);
        if (!strcmp(cmd, "GETLISTTEXT")) {
            const char *text = index == GTK_INVALID_LIST_POSITION ? "" : gtk_string_list_get_string(model, index);
            send_action(a, id, "TEXT", text ? text : "");
        } else {
            char text[32];
            if (index == GTK_INVALID_LIST_POSITION) strcpy(text, "-1");
            else g_snprintf(text, sizeof text, "%u", index);
            send_action(a, id, "INDEX", text);
        }
    }
    return NULL;
}

/* Console services keep host resources and time zone data off the AVR. */
static gboolean hide_toast(gpointer data)
{
    JacApplication *a = data;
    a->toast_timer = 0;
    gtk_widget_set_visible(a->toast, FALSE);
    return G_SOURCE_REMOVE;
}
static const char *toast_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {"TEXT", "DURATION", NULL};
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    const char *text = jac_field(o, "TEXT");
    if (!text) return "MISSINGPARAM: TEXT required";
    const char *duration = value(o, "DURATION", "2000");
    if (!*duration || strspn(duration, "0123456789") != strlen(duration))
        return "INVALIDPARAM: invalid DURATION";
    errno = 0;
    guint64 ms = g_ascii_strtoull(duration, NULL, 10);
    if (errno || ms < 1 || ms > 60000) return "INVALIDPARAM: DURATION must be 1 through 60000";
    if (a->toast_timer) g_source_remove(a->toast_timer);
    gtk_label_set_text(GTK_LABEL(a->toast), text);
    gtk_widget_set_visible(a->toast, TRUE);
    a->toast_timer = g_timeout_add((guint)ms, hide_toast, a);
    return NULL;
}
static const char *datetime_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {"TIMEZONE", NULL};
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    const char *name = jac_field(o, "TIMEZONE");
    GTimeZone *zone = name ? (*name ? g_time_zone_new_identifier(name) : NULL) : g_time_zone_new_local();
    if (!zone) return "INVALIDPARAM: invalid TIMEZONE";
    GDateTime *dt = g_date_time_new_now(zone);
    g_time_zone_unref(zone);
    if (!dt) return "INTERNAL: unable to obtain date and time";
    const char *fields[] = {"YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND", "WEEKDAY"};
    int vals[] = {g_date_time_get_year(dt), g_date_time_get_month(dt),
        g_date_time_get_day_of_month(dt), g_date_time_get_hour(dt),
        g_date_time_get_minute(dt), g_date_time_get_second(dt), g_date_time_get_day_of_week(dt)};
    cJSON *reply = cJSON_CreateObject();
    gboolean ok = reply && cJSON_AddStringToObject(reply, "REP", "DATETIME");
    for (guint i = 0; ok && i < G_N_ELEMENTS(fields); ++i) {
        char buf[16];
        g_snprintf(buf, sizeof buf, i == 0 ? "%04d" : "%d", vals[i]);
        ok = cJSON_AddStringToObject(reply, fields[i], buf) != NULL;
    }
    if (ok) ok = send_reply(a, reply);
    cJSON_Delete(reply);
    g_date_time_unref(dt);
    return ok ? NULL : "INTERNAL: unable to construct DATETIME reply";
}
static gint compare_zone_names(gconstpointer a, gconstpointer b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}
static const char *timezones_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {"ID", NULL};
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    const char *id = jac_field(o, "ID");
    if (!id) return "MISSINGPARAM: ID required";
    if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
    GtkWidget *w = g_hash_table_lookup(a->controls, id);
    if (!w) return "UNKNOWNID: list not found";
    if (!GTK_IS_DROP_DOWN(w)) return "INVALIDCONTROL: incompatible control type";
    char *data = NULL;
    if (!g_file_get_contents("/usr/share/zoneinfo/zone.tab", &data, NULL, NULL) &&
        !g_file_get_contents("/usr/share/zoneinfo/zone1970.tab", &data, NULL, NULL))
        return "INTERNAL: system time zone table unavailable";
    GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
    GHashTable *seen = g_hash_table_new(g_str_hash, g_str_equal);
    char *utc = g_strdup("UTC");
    g_ptr_array_add(names, utc);
    g_hash_table_add(seen, utc);
    char **lines = g_strsplit(data, "\n", -1);
    for (char **line = lines; *line; ++line) {
        if (!**line || **line == '#') continue;
        char **parts = g_strsplit(*line, "\t", 4);
        if (g_strv_length(parts) >= 3 && *parts[2] && !g_hash_table_contains(seen, parts[2])) {
            GTimeZone *zone = g_time_zone_new_identifier(parts[2]);
            if (zone) {
                char *copy = g_strdup(parts[2]);
                g_ptr_array_add(names, copy);
                g_hash_table_add(seen, copy);
                g_time_zone_unref(zone);
            }
        }
        g_strfreev(parts);
    }
    g_strfreev(lines);
    g_free(data);
    g_hash_table_destroy(seen);
    g_ptr_array_sort(names, compare_zone_names);
    g_ptr_array_add(names, NULL);
    GtkDropDown *drop = GTK_DROP_DOWN(w);
    GtkStringList *model = GTK_STRING_LIST(gtk_drop_down_get_model(drop));
    gtk_string_list_splice(model, 0, g_list_model_get_n_items(G_LIST_MODEL(model)),
                           (const char *const *)names->pdata);
    gtk_drop_down_set_selected(drop, 0);
    g_ptr_array_unref(names);
    return NULL;
}

void jac_application_set_host(JacApplication *a, GtkWidget *display, JacTitleHandler handler, gpointer data)
{
    a->host_display = display;
    a->title_handler = handler;
    a->host_data = data;
}
static const char *title_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {"TITLE", NULL};
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    const char *title = jac_field(o, "TITLE");
    if (!title) return "MISSINGPARAM: TITLE required";
    if (!a->title_handler) return "INTERNAL: console host unavailable";
    a->title_handler(a->host_data, title);
    return NULL;
}
static const char *console_command(JacApplication *a, const cJSON *o)
{
    const char *keys[] = {NULL};
    if (!allowed(o, keys)) return "INVALIDPARAM: unexpected field";
    char width[16], height_text[16];
    g_snprintf(width, sizeof width, "%d", a->host_display ? gtk_widget_get_width(a->host_display) : 0);
    g_snprintf(height_text, sizeof height_text, "%d", a->host_display ? gtk_widget_get_height(a->host_display) : 0);
    cJSON *reply = cJSON_CreateObject();
    gboolean ok = reply && cJSON_AddStringToObject(reply, "REP", "GETCONSOLE") &&
        cJSON_AddStringToObject(reply, "PLATFORM", "LINUX") &&
        cJSON_AddStringToObject(reply, "VERSION", JAC_RELEASE_VERSION) &&
        cJSON_AddStringToObject(reply, "WIDTH", width) &&
        cJSON_AddStringToObject(reply, "HEIGHT", height_text);
    if (ok) ok = send_reply(a, reply);
    cJSON_Delete(reply);
    return ok ? NULL : "INTERNAL: unable to construct GETCONSOLE reply";
}
static const char *dispatch(JacApplication *a, const cJSON *o)
{
    const char *cmd = jac_field(o, "REQ");
    const char *id = jac_field(o, "ID");
    const char *text = value(o, "TEXT", "");
    const char *none[] = {NULL};
    const char *row_keys[] = {"WEIGHT", NULL};
    const char *space_keys[] = {"HEIGHT", "WEIGHT", NULL};
    const char *spacer[] = {"HEIGHT", NULL};
    if (jac_field(o, "VALIGN") && (int)layout_valign(o) == -1)
        return "INVALIDPARAM: invalid VALIGN";
    const char *add[] = {"ID", "TEXT", "GRAVITY", "WEIGHT", "VALIGN", "SIZE", "FGCOLOR", "BGCOLOR", "BORDERCOLOR", NULL};
    const char *set[] = {"ID", "TEXT", NULL};
    if (!strcmp(cmd, "BLANK") || !strcmp(cmd, "NEWLINE")) {
        gboolean is_blank = !strcmp(cmd, "BLANK");
        if (!allowed(o, is_blank ? none : row_keys)) return "INVALIDPARAM: unexpected field";
        double weight;
        if (!parse_weight(jac_field(o, "WEIGHT"), &weight)) return "INVALIDPARAM: invalid WEIGHT";
        if (is_blank) blank(a); else { layout_set_weight(a->row, weight); new_row(a); }
    } else if (!strcmp(cmd, "ADDSPACE") || !strcmp(cmd, "ADDLINE")) {
        gboolean line = !strcmp(cmd, "ADDLINE");
        if (!allowed(o, line ? spacer : space_keys)) return "INVALIDPARAM: unexpected field";
        if (!line && jac_field(o, "WEIGHT")) {
            double weight;
            if (jac_field(o, "HEIGHT")) return "INVALIDPARAM: HEIGHT and WEIGHT are mutually exclusive";
            if (!parse_weight(jac_field(o, "WEIGHT"), &weight)) return "INVALIDPARAM: invalid WEIGHT";
            layout_append(a->row, gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), weight, GTK_ALIGN_FILL);
            return NULL;
        }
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
        layout_append(a->content, area, 0, GTK_ALIGN_FILL);
        new_row(a);
    } else if (!strcmp(cmd, "ADDTEXT")) {
        if (!allowed(o, add)) return "INVALIDPARAM: unexpected field";
        if (!style_valid(o)) return "INVALIDPARAM: style color must be six hexadecimal digits or DEFAULT";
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
            if (errno || end == weight || *end || !isfinite(w) || w < 0)
                return "INVALIDPARAM: invalid WEIGHT";
        }
        GtkWidget *label = gtk_label_new(text);
        label_size(label, percent);
        gtk_label_set_xalign(GTK_LABEL(label), align);
        style_apply(label, o);
        gtk_widget_set_hexpand(label, w > 0);
        layout_append(a->row, label, w, layout_valign(o));
        if (id) g_hash_table_insert(a->controls, g_strdup(id), g_object_ref(label));
    } else if (!strcmp(cmd, "SETSTYLE")) return style_command(a, o);
    else if (!strcmp(cmd, "SETTEXT")) {
        if (!allowed(o, set)) return "INVALIDPARAM: unexpected field";
        if (!id || !jac_field(o, "TEXT")) return "MISSINGPARAM: ID and TEXT required";
        if (!valid_id(id)) return "INVALIDPARAM: invalid ID";
        GtkWidget *label = g_hash_table_lookup(a->controls, id);
        if (!label) return "UNKNOWNID: text control not found";
        if (!GTK_IS_LABEL(label)) return "INVALIDCONTROL: incompatible control type";
        gtk_label_set_text(GTK_LABEL(label), text);
    } else if (!strcmp(cmd, "ADDEDIT") || !strcmp(cmd, "SETEDIT") || !strcmp(cmd, "GETEDIT")) return edit_command(a, o, cmd);
    else if (!strcmp(cmd, "ADDSEEK") || !strcmp(cmd, "SETSEEK") || !strcmp(cmd, "GETSEEK")) return seek_command(a, o, cmd);
    else if (!strcmp(cmd, "ADDCOLOR") || !strcmp(cmd, "SETCOLOR") || !strcmp(cmd, "GETCOLOR") ||
             !strcmp(cmd, "ADDCOLORDISPLAY") || !strcmp(cmd, "SETCOLORDISPLAY")) return color_command(a, o, cmd);
    else if (!strcmp(cmd, "RADIOGROUP") || !strcmp(cmd, "ADDRADIOBUTTON") ||
             !strcmp(cmd, "GETRADIOGROUP") || !strcmp(cmd, "SETRADIOGROUP")) return radio_command(a, o, cmd);
    else if (!strcmp(cmd, "ADDLIST") || !strcmp(cmd, "ADDLISTITEM") ||
             !strcmp(cmd, "SETLIST") || !strcmp(cmd, "GETLIST") || !strcmp(cmd, "GETLISTTEXT")) return list_command(a, o, cmd);
    else if (!strcmp(cmd, "LOGWRITE")) {
        const char *keys[] = {"TEXT",NULL};
        if (!allowed(o,keys)) return "INVALIDPARAM: unexpected field";
        if (!jac_field(o,"TEXT")) return "MISSINGPARAM: TEXT required";
        return jac_application_log_append(a->diagnostics,text)?NULL:"INVALIDPARAM: application log full";
    }
    else if (!strcmp(cmd, "TOAST")) return toast_command(a, o);
    else if (!strcmp(cmd, "DATETIME")) return datetime_command(a, o);
    else if (!strcmp(cmd, "LISTTIMEZONES")) return timezones_command(a, o);
    else if (!strcmp(cmd, "SETTITLE")) return title_command(a, o);
    else if (!strcmp(cmd, "GETCONSOLE")) return console_command(a, o);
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
JacReceiveResult jac_application_receive_live(JacApplication *a, const char *line, gboolean waiting)
{
    const char *error;
    if (!g_utf8_validate(line, -1, NULL)) {
        report_request_error(a, "INVALIDJSON: invalid UTF-8", line); return JAC_RECEIVE_ERROR;
    }
    cJSON *o = jac_parse_request(line, &error);
    if (!o) {
        report_request_error(a, error, line);
        return JAC_RECEIVE_ERROR;
    }
    gboolean datetime = !strcmp(jac_field(o, "REQ"), "DATETIME");
    if (waiting && !datetime) {
        cJSON_Delete(o);
        return JAC_RECEIVE_WAITING;
    }
    a->receiving = TRUE;
    error = dispatch(a, o);
    a->receiving = FALSE;
    if (!error) {
        const char *completed = jac_field(o, "REQ");
        if ((g_str_has_prefix(completed, "ADD") && strcmp(completed, "ADDRADIOBUTTON")) ||
            !strcmp(completed, "NEWLINE")) a->radio_group = NULL;
        char *safe = diagnostic_json(a, o);
        if (safe) {
            jac_diagnostics_log_safe(a->diagnostics, JAC_RX, safe);
            /* Never retain manually entered edit contents in command history. */
            const char *cmd = jac_field(o, "REQ");
            if (strcmp(cmd,"LOGWRITE") && (!jac_field(o, "TEXT") || (strcmp(cmd, "ADDEDIT") && strcmp(cmd, "SETEDIT"))))
                jac_diagnostics_remember(a->diagnostics, line);
            cJSON_free(safe);
        }
        if (a->pending_reply) jac_diagnostics_log_safe(a->diagnostics, JAC_TX, a->pending_reply);
    } else {
        report_request_error(a, error, line);
    }
    g_clear_pointer(&a->pending_reply, g_free);
    JacReceiveResult result = !error ? (datetime ? JAC_RECEIVE_DATETIME : JAC_RECEIVE_OK) : g_str_has_prefix(error, "UNKNOWNID:") ? JAC_RECEIVE_UNKNOWN_ID : JAC_RECEIVE_ERROR;
    cJSON_Delete(o);
    return result;
}

JacReceiveResult jac_application_receive(JacApplication *a, const char *line)
{
    return jac_application_receive_live(a, line, FALSE);
}

/* The viewport is shared, but its test and live widget trees never share
 * IDs or callbacks capable of sending into the other session. */
void jac_application_set_sender(JacApplication *a, JacSend send, gpointer data)
{
    if (!!a->send == !!send) {
        a->send = send; a->send_data = data;
        return;
    }
    a->switching = TRUE;
    cancel_all_seek(a);
    cancel_all_color(a);
    if (a->toast_timer) { g_source_remove(a->toast_timer); a->toast_timer = 0; }
    gtk_widget_set_visible(a->toast, FALSE);
    g_clear_pointer(&a->pending_reply, g_free);
    if (send) {
        GtkRoot *root = gtk_widget_get_root(a->page);
        a->test_title = g_strdup(GTK_IS_WINDOW(root) ? gtk_window_get_title(GTK_WINDOW(root)) : JAC_RELEASE_TITLE);
        a->test_content = g_object_ref(a->content);
        a->test_row = a->row;
        a->test_radio_group = a->radio_group;
        a->test_controls = a->controls;
        gtk_viewport_set_child(GTK_VIEWPORT(a->viewport), NULL);
        a->controls = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
        a->content = new_content();
        a->radio_group = NULL;
        new_row(a);
        gtk_viewport_set_child(GTK_VIEWPORT(a->viewport), a->content);
    } else {
        /* Drop live controls while event routing is still suppressed. */
        g_hash_table_remove_all(a->controls);
        gtk_viewport_set_child(GTK_VIEWPORT(a->viewport), NULL);
        g_hash_table_destroy(a->controls);
        a->controls = a->test_controls;
        a->content = a->test_content;
        a->row = a->test_row;
        a->radio_group = a->test_radio_group;
        gtk_viewport_set_child(GTK_VIEWPORT(a->viewport), a->content);
        g_object_unref(a->test_content);
        a->test_content = a->test_row = a->test_radio_group = NULL;
        a->test_controls = NULL;
    }
    a->send = send; a->send_data = data;
    /* Restore the appropriate title without changing operator navigation. */
    if (a->title_handler)
        a->title_handler(a->host_data, send ? JAC_RELEASE_TITLE : a->test_title);
    if (!send) g_clear_pointer(&a->test_title, g_free);
    a->switching = FALSE;
}

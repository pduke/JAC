/*
 * JAC - JSON Automation Console
 *
 * File:        main.c
 * Description: GTK application entry point, presentation, and module integration.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtk/gtk.h>
#include "diagnostics.h"
#include "application.h"
#include "jac-version.h"
#include "configuration.h"

static void receive_line(gpointer data, const char *line)
{
    jac_application_receive(data, line);
}

typedef struct {
    GtkWindow *window;
    GtkWidget *stack, *navigation, *status;
    gboolean shortcut_down;
} JacHost;
static void host_mode(gpointer data, int application_mode, const char *title)
{
    JacHost *host = data;
    if (title) gtk_window_set_title(host->window, title);
    if (application_mode < 0) return; /* Title only: preserve presentation. */
    if (application_mode) gtk_stack_set_visible_child_name(GTK_STACK(host->stack), "application");
    gtk_widget_set_visible(host->navigation, !application_mode);
    gtk_widget_set_visible(host->status, !application_mode);
}
/* Keep the navigation highlight synchronized with the actual visible page. */
static void update_navigation(GtkStack *stack, GParamSpec *pspec, gpointer data)
{
    (void)pspec;
    JacHost *host = data;
    const char *page = gtk_stack_get_visible_child_name(stack);
    for (GtkWidget *button = gtk_widget_get_first_child(host->navigation);
         button; button = gtk_widget_get_next_sibling(button)) {
        const char *name = g_object_get_data(G_OBJECT(button), "jac-page");
        if (page && g_strcmp0(page, name) == 0)
            gtk_widget_add_css_class(button, "suggested-action");
        else
            gtk_widget_remove_css_class(button, "suggested-action");
    }
}
static void navigate(GtkButton *button, gpointer data)
{
    JacHost *host = data;
    gtk_stack_set_visible_child_name(GTK_STACK(host->stack), g_object_get_data(G_OBJECT(button), "jac-page"));
}
static gboolean toggle_development(GtkEventControllerKey *controller, guint keyval,
    guint keycode, GdkModifierType state, gpointer data)
{
    (void)controller; (void)keycode;
    GdkModifierType mods = state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SHIFT_MASK | GDK_SUPER_MASK);
    if (gdk_keyval_to_lower(keyval) == GDK_KEY_j && mods == (GDK_CONTROL_MASK | GDK_ALT_MASK)) {
        JacHost *host = data;
        if (!host->shortcut_down) {
            host->shortcut_down = TRUE;
            host_mode(host, gtk_widget_get_visible(host->navigation), NULL);
        }
        return TRUE;
    }
    return FALSE;
}
static void shortcut_released(GtkEventControllerKey *controller, guint keyval,
    guint keycode, GdkModifierType state, gpointer data)
{
    (void)controller; (void)keycode; (void)state;
    JacHost *host = data;
    if (gdk_keyval_to_lower(keyval) == GDK_KEY_j) host->shortcut_down = FALSE;
}
static void shortcut_focus_left(GtkEventControllerFocus *controller, gpointer data)
{
    (void)controller;
    JacHost *host = data;
    host->shortcut_down = FALSE;
}
static void activate(GtkApplication *app, gpointer data)
{
    (void)data;
    GtkWindow *existing = gtk_application_get_active_window(app);
    if (existing) { gtk_window_present(existing); return; }
    GtkWidget *window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), JAC_RELEASE_TITLE);
    gtk_window_set_default_size(GTK_WINDOW(window), 640, 480);

    GtkWidget *layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *overlay = gtk_overlay_new();
    gtk_window_set_child(GTK_WINDOW(window), overlay);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), layout);

    JacHost *host = g_new0(JacHost, 1);
    host->window = GTK_WINDOW(window);
    g_object_set_data_full(G_OBJECT(window), "jac-host", host, g_free);
    host->stack = gtk_stack_new();
    gtk_stack_set_hhomogeneous(GTK_STACK(host->stack), FALSE);
    gtk_stack_set_vhomogeneous(GTK_STACK(host->stack), FALSE);
    gtk_widget_set_vexpand(host->stack, TRUE);
    gtk_box_append(GTK_BOX(layout), host->stack);
    GtkWidget *header = gtk_header_bar_new();
    gtk_window_set_titlebar(GTK_WINDOW(window), header);
    host->navigation = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), host->navigation);
    const char *names[] = {"application", "diagnostics", "configuration"};
    const char *labels[] = {"Application", "Diagnostics", "Configuration"};
    const char *icons[] = {"video-display-symbolic", "utilities-terminal-symbolic", "preferences-system-symbolic"};
    for (guint i = 0; i < G_N_ELEMENTS(names); ++i) {
        GtkWidget *button = gtk_button_new_from_icon_name(icons[i]);
        gtk_widget_set_tooltip_text(button, labels[i]);
        gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_LABEL, labels[i], -1);
        g_object_set_data(G_OBJECT(button), "jac-page", (gpointer)names[i]);
        g_signal_connect(button, "clicked", G_CALLBACK(navigate), host);
        gtk_box_append(GTK_BOX(host->navigation), button);
    }
    GtkEventController *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(toggle_development), host);
    g_signal_connect(keys, "key-released", G_CALLBACK(shortcut_released), host);
    gtk_widget_add_controller(window, keys);
    GtkEventController *focus = gtk_event_controller_focus_new();
    g_signal_connect(focus, "leave", G_CALLBACK(shortcut_focus_left), host);
    gtk_widget_add_controller(window, focus);

    JacDiagnostics *diagnostics = jac_diagnostics_new(GTK_WINDOW(window));
    g_object_set_data_full(G_OBJECT(window), "jac-diagnostics", diagnostics, (GDestroyNotify)jac_diagnostics_free);

    JacApplication *application = jac_application_new(diagnostics, GTK_OVERLAY(overlay));
    g_object_set_data_full(G_OBJECT(window), "jac-application", application, (GDestroyNotify)jac_application_free);
    jac_diagnostics_set_receiver(diagnostics, receive_line, application);
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, ".jac-divider { background-color: @theme_fg_color; } "
        ".jac-toast { background-color: #263238; color: #ffffff; border-radius: 8px; padding: 10px 16px; }", -1);
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(window), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    gtk_stack_add_named(GTK_STACK(host->stack), jac_application_page(application), "application");
    gtk_stack_add_named(GTK_STACK(host->stack), jac_diagnostics_page(diagnostics), "diagnostics");
    JacConfiguration *configuration = jac_configuration_new();
    g_object_set_data_full(G_OBJECT(window), "jac-configuration", configuration, (GDestroyNotify)jac_configuration_free);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), jac_configuration_led(configuration));
    gtk_stack_add_named(GTK_STACK(host->stack), jac_configuration_page(configuration), "configuration");
    gtk_stack_set_visible_child_name(GTK_STACK(host->stack), "configuration");
    g_signal_connect(host->stack, "notify::visible-child-name",
                     G_CALLBACK(update_navigation), host);
    update_navigation(GTK_STACK(host->stack), NULL, host);
    jac_application_set_host(application, host->stack, host_mode, host);

    GtkWidget *status = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    host->status = status;
    gtk_widget_set_margin_start(status, 8);
    gtk_widget_set_margin_end(status, 8);
    gtk_widget_set_margin_top(status, 4);
    gtk_widget_set_margin_bottom(status, 4);
    gtk_box_append(GTK_BOX(layout), status);
    GtkWidget *connection_status=gtk_label_new("Disconnected");
    gtk_box_append(GTK_BOX(status), connection_status);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(status), spacer);
    gtk_box_append(GTK_BOX(status), jac_diagnostics_counter(diagnostics));

    jac_configuration_start(configuration, application, diagnostics, connection_status,
                            GTK_STACK(host->stack));
    jac_configuration_restore_window(configuration, GTK_WINDOW(window));
    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv)
{
    GtkApplication *app = gtk_application_new("org.jac.console",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}

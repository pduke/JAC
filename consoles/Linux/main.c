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
#include <stdio.h>
#include <string.h>
#include "configuration.h"

#ifdef JAC_DEVELOPER_TOOLS
static void receive_line(gpointer data, const char *line)
{
    jac_application_receive(data, line);
}
#endif

typedef struct {
    GtkWindow *window;
    GtkWidget *stack, *navigation, *status, *chrome_toggle, *chrome_icon;
    JacConfiguration *configuration;
} JacHost;
static void host_title(gpointer data, const char *title)
{
    JacHost *host = data;
    if (title) gtk_window_set_title(host->window, title);
}
/* Draw the same small chevron as Android, in the GTK theme foreground. */
static void draw_chevron(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data)
{
    JacHost *host = data;
    double x = w/2.0, y = h/2.0;
    double direction = gtk_widget_get_visible(host->navigation) ? 1.0 : -1.0;
    GdkRGBA color;
    gtk_style_context_get_color(gtk_widget_get_style_context(GTK_WIDGET(area)), &color);
    cairo_set_source_rgba(cr, color.red, color.green, color.blue, color.alpha);
    cairo_set_line_width(cr, 2.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, x - 3.0*direction, y - 6.0);
    cairo_line_to(cr, x + 3.0*direction, y);
    cairo_line_to(cr, x - 3.0*direction, y + 6.0);
    cairo_stroke(cr);
}
static void set_navigation_visible(JacHost *host, gboolean visible)
{
    gtk_widget_set_visible(host->navigation, visible);
    gtk_widget_set_visible(host->status, visible);
    gtk_widget_queue_draw(host->chrome_icon);
    const char *label = visible ? "Hide navigation and status" : "Show navigation and status";
    gtk_widget_set_tooltip_text(host->chrome_toggle, label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(host->chrome_toggle),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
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
static void toggle_navigation(GtkButton *button, gpointer data)
{
    (void)button;
    JacHost *host = data;
    gboolean visible = !gtk_widget_get_visible(host->navigation);
    set_navigation_visible(host, visible);
    jac_configuration_set_compact_toolbar(host->configuration, !visible);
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
    /* Explicit box order keeps the chevron to the right of the four
     * navigation icons and outside the group that is collapsed. */
    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    host->navigation = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(right), host->navigation);
    host->chrome_toggle = gtk_button_new();
    host->chrome_icon = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(host->chrome_icon), 16);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(host->chrome_icon), 16);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(host->chrome_icon), draw_chevron, host, NULL);
    gtk_button_set_child(GTK_BUTTON(host->chrome_toggle), host->chrome_icon);
    gtk_box_append(GTK_BOX(right), host->chrome_toggle);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), right);
    g_signal_connect(host->chrome_toggle, "clicked", G_CALLBACK(toggle_navigation), host);
    const char *names[] = {"application", "app-log", "diagnostics", "configuration"};
    const char *labels[] = {"Application", "Application Log", "Diagnostics", "Connection / Device"};
    const char *icons[] = {"video-display-symbolic", "text-x-generic-symbolic", "utilities-terminal-symbolic", "preferences-system-symbolic"};
    for (guint i = 0; i < G_N_ELEMENTS(names); ++i) {
        GtkWidget *button = gtk_button_new_from_icon_name(icons[i]);
        gtk_widget_set_tooltip_text(button, labels[i]);
        gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_LABEL, labels[i], -1);
        g_object_set_data(G_OBJECT(button), "jac-page", (gpointer)names[i]);
        g_signal_connect(button, "clicked", G_CALLBACK(navigate), host);
        gtk_box_append(GTK_BOX(host->navigation), button);
    }
    JacDiagnostics *diagnostics = jac_diagnostics_new(GTK_WINDOW(window));
    g_object_set_data_full(G_OBJECT(window), "jac-diagnostics", diagnostics, (GDestroyNotify)jac_diagnostics_free);

    JacApplication *application = jac_application_new(diagnostics, GTK_OVERLAY(overlay));
    g_object_set_data_full(G_OBJECT(window), "jac-application", application, (GDestroyNotify)jac_application_free);
#ifdef JAC_DEVELOPER_TOOLS
    jac_diagnostics_set_receiver(diagnostics, receive_line, application);
#endif
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, ".jac-divider { background-color: @theme_fg_color; } "
        ".jac-toast { background-color: #263238; color: #ffffff; border-radius: 8px; padding: 10px 16px; }", -1);
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(window), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION - 2);
    g_object_unref(css);

    gtk_stack_add_named(GTK_STACK(host->stack), jac_application_page(application), "application");
    gtk_stack_add_named(GTK_STACK(host->stack), jac_application_log_page(diagnostics), "app-log");
    gtk_stack_add_named(GTK_STACK(host->stack), jac_diagnostics_page(diagnostics), "diagnostics");
    JacConfiguration *configuration = jac_configuration_new();
    host->configuration = configuration;
    g_object_set_data_full(G_OBJECT(window), "jac-configuration", configuration, (GDestroyNotify)jac_configuration_free);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), jac_configuration_led(configuration));
    gtk_stack_add_named(GTK_STACK(host->stack), jac_configuration_page(configuration), "configuration");
    gtk_stack_set_visible_child_name(GTK_STACK(host->stack), "configuration");
    g_signal_connect(host->stack, "notify::visible-child-name",
                     G_CALLBACK(update_navigation), host);
    update_navigation(GTK_STACK(host->stack), NULL, host);
    jac_application_set_host(application, host->stack, host_title, host);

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

    set_navigation_visible(host, !jac_configuration_compact_toolbar(configuration));
    jac_configuration_start(configuration, application, diagnostics, connection_status,
                            GTK_STACK(host->stack));
    jac_configuration_restore_window(configuration, GTK_WINDOW(window));
    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts(JAC_RELEASE_TITLE);
        return 0;
    }
#ifdef JAC_DEVELOPER_TOOLS
    const char *app_id = "org.jac.console.dev";
#else
    const char *app_id = "org.jac.console";
#endif
    GtkApplication *app = gtk_application_new(app_id,
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}

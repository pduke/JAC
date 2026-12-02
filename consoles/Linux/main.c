/*
 * JAC - JSON Automation Console
 *
 * File:        main.c
 * Description: GTK application entry point, tabs, and module integration.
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

static void receive_line(gpointer data, const char *line)
{
    jac_application_receive(data, line);
}

static void activate(GtkApplication *app, gpointer data)
{
    (void)data;
    GtkWindow *existing = gtk_application_get_active_window(app);
    if (existing) { gtk_window_present(existing); return; }
    GtkWidget *window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), "JAC 1.0");
    gtk_window_set_default_size(GTK_WINDOW(window), 640, 480);

    GtkWidget *layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *overlay = gtk_overlay_new();
    gtk_window_set_child(GTK_WINDOW(window), overlay);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), layout);

    GtkWidget *notebook = gtk_notebook_new();
    gtk_widget_set_vexpand(notebook, TRUE);
    gtk_box_append(GTK_BOX(layout), notebook);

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

    const char *tabs[] = {"Application", "Configuration", "Communications"};
    for (unsigned int i = 0; i < G_N_ELEMENTS(tabs); ++i) {
        GtkWidget *page = i == 2 ? jac_diagnostics_page(diagnostics) :
            (i == 0 ? jac_application_page(application) : gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
        gtk_notebook_append_page(GTK_NOTEBOOK(notebook), page,
                                 gtk_label_new(tabs[i]));
    }

    GtkWidget *status = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(status, 8);
    gtk_widget_set_margin_end(status, 8);
    gtk_widget_set_margin_top(status, 4);
    gtk_widget_set_margin_bottom(status, 4);
    gtk_box_append(GTK_BOX(layout), status);
    gtk_box_append(GTK_BOX(status), gtk_label_new("Disconnected"));

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(status), spacer);
    gtk_box_append(GTK_BOX(status), jac_diagnostics_counter(diagnostics));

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

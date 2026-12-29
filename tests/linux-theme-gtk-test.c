/* Parse the exact shipped GTK CSS using the target GTK runtime.
 * Run on a desktop or under a virtual display (xvfb-run). */
#include <gtk/gtk.h>
#include <stdio.h>
#include "../consoles/Linux/application-theme.h"
static void css_error(GtkCssProvider *provider,GtkCssSection *section,const GError *error,gpointer data)
{
    (void)provider; (void)section;
    unsigned *errors=data;
    ++*errors;
    fprintf(stderr,"Theme CSS: %s\n",error->message);
}
int main(void)
{
    if (!gtk_init_check()) {
        fputs("No graphical display; run on the desktop or under xvfb-run.\n",stderr);
        return 1;
    }
    unsigned errors=0;
    GtkCssProvider *provider=gtk_css_provider_new();
    g_signal_connect(provider,"parsing-error",G_CALLBACK(css_error),&errors);
    gtk_css_provider_load_from_data(provider,jac_theme_css(),-1);
    g_object_unref(provider);
    if (errors) return 1;
    puts("GTK parsed all application theme styles successfully");
    return 0;
}

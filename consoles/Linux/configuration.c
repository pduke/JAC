/*
 * JAC - JSON Automation Console
 * File:        configuration.c
 * Description: Persistent serial configuration and connection LED.
 * Author:      Paul Duke
 * Created:     2026-12-02
 * Project:     https://github.com/pduke/JAC
 * SPDX-License-Identifier: MIT
 */
#include "configuration.h"
#include <cjson/cJSON.h>
#include <glib/gstdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>

struct JacConfiguration {
    GtkWidget *page, *led, *device, *status, *settings[5], *autoconnect, *reconnect;
    GtkStringList *devices;
    GPtrArray *paths;
    GHashTable *pending_devices;
    char *selected, *filename;
    guint refresh_timer, blink_timer;
    gboolean refreshing, lit, missing;
};
static const char *keys[] = {"baud", "data_bits", "parity", "stop_bits", "flow_control"};
static const char *baud[] = {"1200","2400","4800","9600","19200","38400","57600","115200","230400","460800","921600",NULL};
static const char *bits[] = {"5","6","7","8",NULL};
static const char *parity[] = {"None","Even","Odd",NULL};
static const char *stop[] = {"1","2",NULL};
static const char *flow[] = {"None","RTS/CTS","XON/XOFF",NULL};
static const char *const *options[] = {baud,bits,parity,stop,flow};
static const guint defaults[] = {7,3,0,0,0};
static const char *field(cJSON *o, const char *key) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(o,key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}
static void save(JacConfiguration *c) {
    if (c->refreshing) return;
    cJSON *o = cJSON_CreateObject();
    if (!o) return;
    cJSON_AddStringToObject(o,"transport","USB Serial");
    cJSON_AddStringToObject(o,"device",c->selected ? c->selected : "");
    for (guint i=0;i<G_N_ELEMENTS(keys);i++) {
        guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->settings[i]));
        if(n<g_list_model_get_n_items(gtk_drop_down_get_model(GTK_DROP_DOWN(c->settings[i])))) cJSON_AddStringToObject(o,keys[i],options[i][n]);
    }
    cJSON_AddBoolToObject(o,"auto_connect",gtk_check_button_get_active(GTK_CHECK_BUTTON(c->autoconnect)));
    cJSON_AddBoolToObject(o,"auto_reconnect",gtk_check_button_get_active(GTK_CHECK_BUTTON(c->reconnect)));
    char *json=cJSON_Print(o); cJSON_Delete(o);
    if (!json) return;
    char *dir=g_path_get_dirname(c->filename);
    GError *err=NULL;
    if (g_mkdir_with_parents(dir,0700)<0 || !g_file_set_contents(c->filename,json,-1,&err)) {
        gtk_label_set_text(GTK_LABEL(c->status),err?err->message:"Cannot create configuration directory");
        g_clear_error(&err);
    }
    g_free(dir); cJSON_free(json);
}
static void changed(GObject *obj,GParamSpec *spec,gpointer data) {
    (void)spec; JacConfiguration *c=data;
    if(c->refreshing) return;
    if(obj==G_OBJECT(c->device)) {
        guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->device));
        if(n<c->paths->len) {g_free(c->selected);c->selected=g_strdup(g_ptr_array_index(c->paths,n));}
    }
    save(c);
}
static void toggled(GtkCheckButton *b,gpointer data) {(void)b;save(data);}
static gint compare_paths(gconstpointer a,gconstpointer b) {return g_strcmp0(*(char *const *)a,*(char *const *)b);}
static void add_path(GPtrArray *list,GHashTable *seen,const char *path) {
    char *real=realpath(path,NULL);
    if(!real || !g_file_test(real,G_FILE_TEST_EXISTS) || g_hash_table_contains(seen,real)) {free(real);return;}
    g_hash_table_add(seen,g_strdup(real)); free(real);
    g_ptr_array_add(list,g_strdup(path));
}
static gboolean paths_equal(GPtrArray *a,GPtrArray *b) {
    if(!a || !b || a->len!=b->len) return FALSE;
    for(guint i=0;i<a->len;i++)
        if(g_strcmp0(g_ptr_array_index(a,i),g_ptr_array_index(b,i))) return FALSE;
    return TRUE;
}
static gboolean refresh(gpointer data) {
    JacConfiguration *c=data;
    GPtrArray *list=g_ptr_array_new_with_free_func(g_free);
    GHashTable *seen=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    GDir *dir=g_dir_open("/dev/serial/by-id",0,NULL); const char *name;
    if(dir) {
        while((name=g_dir_read_name(dir))) {char *p=g_build_filename("/dev/serial/by-id",name,NULL);add_path(list,seen,p);g_free(p);}
        g_dir_close(dir);
    }
    dir=g_dir_open("/sys/class/tty",0,NULL);
    if(dir) {
        while((name=g_dir_read_name(dir))) {
            char *sys=g_build_filename("/sys/class/tty",name,"device",NULL);
            /* USB serial and CDC ACM; also hardware UARTs exposed as ttyS/AMA. */
            if(g_file_test(sys,G_FILE_TEST_EXISTS) && (g_str_has_prefix(name,"ttyUSB")||g_str_has_prefix(name,"ttyACM")||g_str_has_prefix(name,"ttyS")||g_str_has_prefix(name,"ttyAMA"))) {
                char *p=g_build_filename("/dev",name,NULL);add_path(list,seen,p);g_free(p);
            }
            g_free(sys);
        }
        g_dir_close(dir);
    }
    g_hash_table_unref(seen);g_ptr_array_sort(list,compare_paths);
    /* Newly discovered devices must be present continuously for five seconds.
     * Remove absent devices on the next scan, independently of additions. */
    gint64 now=g_get_monotonic_time();
    GHashTableIter iter; gpointer key;
    g_hash_table_iter_init(&iter,c->pending_devices);
    while(g_hash_table_iter_next(&iter,&key,NULL))
        if(!g_ptr_array_find_with_equal_func(list,key,g_str_equal,NULL))
            g_hash_table_iter_remove(&iter);
    for(guint i=0;i<list->len;) {
        const char *path=g_ptr_array_index(list,i);
        gboolean known=g_ptr_array_find_with_equal_func(c->paths,path,g_str_equal,NULL);
        if(c->missing && c->paths->len && !g_strcmp0(path,g_ptr_array_index(c->paths,c->paths->len-1))) known=FALSE;
        if(known || !c->paths->len) {
            g_hash_table_remove(c->pending_devices,path);i++;continue;
        }
        gint64 *since=g_hash_table_lookup(c->pending_devices,path);
        if(!since) {
            since=g_new(gint64,1);*since=now;
            g_hash_table_insert(c->pending_devices,g_strdup(path),since);
        }
        if(now-*since<5*G_USEC_PER_SEC) {g_ptr_array_remove_index(list,i);continue;}
        g_hash_table_remove(c->pending_devices,path);i++;
    }
    /* Preserve unavailable saved device instead of silently selecting another. */
    g_ptr_array_insert(list,0,g_strdup(""));
    gboolean missing=FALSE;
    guint index=0;
    if(c->selected && *c->selected) {
        for(guint i=1;i<list->len;i++) if(!g_strcmp0(c->selected,g_ptr_array_index(list,i))) {index=i;break;}
        if(!index) {missing=TRUE;index=list->len;g_ptr_array_add(list,g_strdup(c->selected));}
    }
    if(paths_equal(list,c->paths) && missing==c->missing) {
        g_ptr_array_unref(list);return G_SOURCE_CONTINUE;
    }
    c->refreshing=TRUE;
    char **labels=g_new0(char *,list->len+1);
    for(guint i=0;i<list->len;i++) {
        const char *path=g_ptr_array_index(list,i);
        char *label;
        if(i==0) label=g_strdup("Select serial device");
        else if(missing && i==index) label=g_strdup_printf("%s (unavailable)",path);
        else if(g_str_has_prefix(path,"/dev/serial/by-id/")) {
            char *base=g_path_get_basename(path);char *real=realpath(path,NULL);
            label=g_strdup_printf("%s — %s",base,real?real:path);g_free(base);free(real);
        } else label=g_strdup(path);
        labels[i]=label;
    }
    gtk_string_list_splice(c->devices,0,g_list_model_get_n_items(G_LIST_MODEL(c->devices)),(const char *const *)labels);
    g_strfreev(labels);
    g_ptr_array_unref(c->paths);c->paths=list;c->missing=missing;
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->device),index);
    c->refreshing=FALSE;return G_SOURCE_CONTINUE;
}
static void refresh_clicked(GtkButton *b,gpointer data) {(void)b;refresh(data);}
static void draw_led(GtkDrawingArea *area,cairo_t *cr,int w,int h,gpointer data) {
    (void)area;JacConfiguration *c=data;
    cairo_arc(cr,w/2.0,h/2.0,6,0,2*G_PI);
    cairo_set_source_rgb(cr,c->lit?0.88:0.27,c->lit?0.12:0.045,c->lit?0.12:0.045);cairo_fill(cr);
}
static gboolean blink(gpointer data) {JacConfiguration *c=data;c->lit=!c->lit;gtk_widget_queue_draw(c->led);return G_SOURCE_CONTINUE;}
static void attach(GtkGrid *grid,int row,const char *name,GtkWidget *w) {
    GtkWidget *label=gtk_label_new(name);gtk_widget_set_halign(label,GTK_ALIGN_START);
    gtk_grid_attach(grid,label,0,row,1,1);gtk_widget_set_hexpand(w,TRUE);gtk_grid_attach(grid,w,1,row,1,1);
}
JacConfiguration *jac_configuration_new(void) {
    JacConfiguration *c=g_new0(JacConfiguration,1);c->refreshing=TRUE;
    c->filename=g_build_filename(g_get_user_config_dir(),"jac","config.json",NULL);
    char *raw=NULL; cJSON *o=NULL;
    if(g_file_get_contents(c->filename,&raw,NULL,NULL)) {o=cJSON_Parse(raw);g_free(raw);}
    c->selected=g_strdup(field(o,"device"));c->paths=g_ptr_array_new_with_free_func(g_free);
    c->pending_devices=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
    c->page=gtk_scrolled_window_new();gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(c->page),GTK_POLICY_AUTOMATIC,GTK_POLICY_AUTOMATIC);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,12);gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(c->page),box);
    gtk_widget_set_margin_start(box,16);gtk_widget_set_margin_end(box,16);gtk_widget_set_margin_top(box,16);gtk_widget_set_margin_bottom(box,16);
    GtkWidget *heading=gtk_label_new("Communications");gtk_widget_set_halign(heading,GTK_ALIGN_START);gtk_widget_add_css_class(heading,"title-2");gtk_box_append(GTK_BOX(box),heading);
    GtkWidget *grid=gtk_grid_new();gtk_grid_set_row_spacing(GTK_GRID(grid),8);gtk_grid_set_column_spacing(GTK_GRID(grid),16);gtk_box_append(GTK_BOX(box),grid);
    const char *types[]={"USB Serial",NULL};attach(GTK_GRID(grid),0,"Connection type",gtk_drop_down_new_from_strings(types));
    c->devices=gtk_string_list_new(NULL);c->device=gtk_drop_down_new(G_LIST_MODEL(g_object_ref(c->devices)),NULL);
    GtkWidget *devrow=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);gtk_widget_set_hexpand(c->device,TRUE);gtk_box_append(GTK_BOX(devrow),c->device);
    GtkWidget *button=gtk_button_new_from_icon_name("view-refresh-symbolic");gtk_widget_set_tooltip_text(button,"Refresh serial devices");gtk_box_append(GTK_BOX(devrow),button);g_signal_connect(button,"clicked",G_CALLBACK(refresh_clicked),c);attach(GTK_GRID(grid),1,"Serial device",devrow);
    const char *labels[]={"Baud rate","Data bits","Parity","Stop bits","Flow control"};
    for(guint i=0;i<G_N_ELEMENTS(keys);i++) {
        c->settings[i]=gtk_drop_down_new_from_strings(options[i]);guint n=defaults[i];const char *v=field(o,keys[i]);
        for(guint j=0;options[i][j];j++) if(v && !strcmp(v,options[i][j])) {n=j;break;}
        gtk_drop_down_set_selected(GTK_DROP_DOWN(c->settings[i]),n);attach(GTK_GRID(grid),i+2,labels[i],c->settings[i]);
        g_signal_connect(c->settings[i],"notify::selected",G_CALLBACK(changed),c);
    }
    c->autoconnect=gtk_check_button_new_with_label("Connect automatically at startup");c->reconnect=gtk_check_button_new_with_label("Reconnect automatically after device loss");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->autoconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_connect")));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->reconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_reconnect")));cJSON_Delete(o);
    gtk_box_append(GTK_BOX(box),c->autoconnect);gtk_box_append(GTK_BOX(box),c->reconnect);
    g_signal_connect(c->autoconnect,"toggled",G_CALLBACK(toggled),c);g_signal_connect(c->reconnect,"toggled",G_CALLBACK(toggled),c);
    gtk_box_append(GTK_BOX(box),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);gtk_box_append(GTK_BOX(box),row);
    c->status=gtk_label_new("Disconnected — serial transport pending");gtk_label_set_wrap(GTK_LABEL(c->status),TRUE);gtk_widget_set_hexpand(c->status,TRUE);gtk_widget_set_halign(c->status,GTK_ALIGN_START);gtk_box_append(GTK_BOX(row),c->status);
    GtkWidget *connect=gtk_button_new_with_label("Connect");gtk_widget_set_sensitive(connect,FALSE);gtk_box_append(GTK_BOX(row),connect);
    c->led=gtk_drawing_area_new();gtk_widget_set_size_request(c->led,20,20);gtk_widget_set_valign(c->led,GTK_ALIGN_CENTER);gtk_widget_set_tooltip_text(c->led,"Disconnected");c->lit=TRUE;
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(c->led),draw_led,c,NULL);
    refresh(c);g_signal_connect(c->device,"notify::selected",G_CALLBACK(changed),c);
    c->refresh_timer=g_timeout_add(250,refresh,c);c->blink_timer=g_timeout_add(1000,blink,c);c->refreshing=FALSE;
    return c;
}
GtkWidget *jac_configuration_page(JacConfiguration *c){return c->page;}
GtkWidget *jac_configuration_led(JacConfiguration *c){return c->led;}
void jac_configuration_free(JacConfiguration *c){if(!c)return;g_source_remove(c->refresh_timer);g_source_remove(c->blink_timer);g_object_unref(c->devices);g_ptr_array_unref(c->paths);g_hash_table_unref(c->pending_devices);g_free(c->selected);g_free(c->filename);g_free(c);}

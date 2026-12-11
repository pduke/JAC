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
#include "communications.h"
#include "../../libraries/Linux/jac-rfcomm-socket.h"
#include <poll.h>
#include <cjson/cJSON.h>
#include <glib/gstdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>

typedef struct { JacConfiguration *owner; GCancellable *cancel; gboolean retry; } TcpAttempt;
#if defined(JAC_HAVE_X11) && defined(GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#endif

struct JacConfiguration {
    GtkWidget *page, *led, *device, *status, *settings[5], *autoconnect, *reconnect;
    GtkStringList *devices;
    GtkWidget *custom_entry, *transport, *tcp_host, *tcp_port, *bt_address, *bt_channel;
    int bt_fd;
    gint64 bt_deadline;
    gboolean bt_retry;
    TcpAttempt *attempt;
    gboolean custom;
    GtkWidget *connect, *grid, *host_status;
    GtkStack *host_stack;
    JacCommunications *comm;
    JacApplication *application;
    JacDiagnostics *diagnostics;
    guint comm_timer;
    gboolean retry, connecting;
    gint64 next_attempt;
    GPtrArray *paths;
    GHashTable *pending_devices;
    char *selected, *filename;
    guint refresh_timer, blink_timer, geometry_timer;
    gboolean refreshing, lit, missing;
    int window_width, window_height, window_x, window_y;
    gboolean window_position, window_maximized;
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
static gboolean is_tcp(JacConfiguration *c) {
    return gtk_drop_down_get_selected(GTK_DROP_DOWN(c->transport))==1;
}
static gboolean is_bt(JacConfiguration *c) {return gtk_drop_down_get_selected(GTK_DROP_DOWN(c->transport))==2;}
static const char *bt_address(JacConfiguration *c) {return gtk_editable_get_text(GTK_EDITABLE(c->bt_address));}
static unsigned bt_channel(JacConfiguration *c) {return (unsigned)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->bt_channel));}
static const char *tcp_host(JacConfiguration *c) {
    return gtk_editable_get_text(GTK_EDITABLE(c->tcp_host));
}
static unsigned tcp_port(JacConfiguration *c) {
    return (unsigned)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->tcp_port));
}
static void cancel_attempt(JacConfiguration *c) {
    if(c->bt_fd>=0){close(c->bt_fd);c->bt_fd=-1;}
    if(c->attempt) {
        TcpAttempt *a=c->attempt;c->attempt=NULL;a->owner=NULL;
        g_cancellable_cancel(a->cancel);
    }
    c->connecting=FALSE;
}
static void save(JacConfiguration *c) {
    cJSON *o = cJSON_CreateObject();
    if (!o) return;
    cJSON_AddStringToObject(o,"transport",is_tcp(c)?"TCP/IP":is_bt(c)?"Bluetooth":"USB Serial");
    cJSON_AddStringToObject(o,"tcp_host",tcp_host(c));
    cJSON_AddNumberToObject(o,"tcp_port",tcp_port(c));
    cJSON_AddStringToObject(o,"bt_address",bt_address(c));
    cJSON_AddNumberToObject(o,"bt_channel",bt_channel(c));
    cJSON_AddStringToObject(o,"device",c->selected ? c->selected : "");
    cJSON_AddBoolToObject(o,"custom_device",c->custom);
    for (guint i=0;i<G_N_ELEMENTS(keys);i++) {
        guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->settings[i]));
        if(n<g_list_model_get_n_items(gtk_drop_down_get_model(GTK_DROP_DOWN(c->settings[i])))) cJSON_AddStringToObject(o,keys[i],options[i][n]);
    }
    cJSON_AddBoolToObject(o,"auto_connect",gtk_check_button_get_active(GTK_CHECK_BUTTON(c->autoconnect)));
    cJSON_AddBoolToObject(o,"auto_reconnect",gtk_check_button_get_active(GTK_CHECK_BUTTON(c->reconnect)));
    cJSON *geometry=cJSON_AddObjectToObject(o,"window");
    if (geometry) {
        cJSON_AddNumberToObject(geometry,"width",c->window_width);
        cJSON_AddNumberToObject(geometry,"height",c->window_height);
        cJSON_AddBoolToObject(geometry,"maximized",c->window_maximized);
        if(c->window_position) {
            cJSON_AddNumberToObject(geometry,"x",c->window_x);
            cJSON_AddNumberToObject(geometry,"y",c->window_y);
        }
    }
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
static void update_connection(JacConfiguration *c);
static gboolean refresh(gpointer data);
/* Follow device aliases (including socat PTY links), but reject ordinary files. */
static gboolean custom_available(const char *path) {
    GStatBuf st;
    return path && g_path_is_absolute(path) && g_stat(path,&st)==0 && S_ISCHR(st.st_mode);
}
static void custom_changed(GtkEditable *entry,gpointer data) {
    JacConfiguration *c=data;
    if(c->refreshing || !c->custom) return;
    g_free(c->selected);c->selected=g_strdup(gtk_editable_get_text(entry));
    /* Never replace the dropdown model from an edit notification. */
    save(c);
    if(c->comm) update_connection(c);
}
static void transport_visibility(JacConfiguration *c) {
    gboolean tcp=is_tcp(c),bt=is_bt(c);
    for(int row=1;row<=10;row++)for(int col=0;col<2;col++) {
        GtkWidget *w=gtk_grid_get_child_at(GTK_GRID(c->grid),col,row);
        if(w)gtk_widget_set_visible(w,row<=6?!tcp&&!bt:row<=8?tcp:bt);
    }
}
static void tcp_changed(GtkWidget *widget,gpointer data) {
    (void)widget;JacConfiguration *c=data;
    if(c->refreshing)return;
    save(c);if(c->comm)update_connection(c);
}
static void changed(GObject *obj,GParamSpec *spec,gpointer data) {
    (void)spec; JacConfiguration *c=data;
    if(c->refreshing) return;
    if(obj==G_OBJECT(c->transport))transport_visibility(c);
    if(obj==G_OBJECT(c->device)) {
        guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->device));
        if(n>c->paths->len) return;
        gboolean was_custom=c->custom;
        c->custom=n==c->paths->len;
        g_free(c->selected);
        if(c->custom) c->selected=g_strdup(gtk_editable_get_text(GTK_EDITABLE(c->custom_entry)));
        else c->selected=g_strdup(g_ptr_array_index(c->paths,n));
        if(!was_custom && !c->custom)
            c->missing=c->missing && n==c->paths->len-1;
        else c->missing=FALSE;
        gtk_widget_set_visible(c->custom_entry,c->custom);
        /* The periodic scan reconciles the model outside this notification. */
    }
    save(c);
    if(c->comm) update_connection(c);
}
static void toggled(GtkCheckButton *b,gpointer data) {(void)b;JacConfiguration *c=data;if(!c->refreshing) save(c);}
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
        if(!c->custom && c->missing && c->paths->len && !g_strcmp0(path,g_ptr_array_index(c->paths,c->paths->len-1))) known=FALSE;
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
    if(c->custom) {
        index=list->len;missing=!custom_available(c->selected);
    } else if(c->selected && *c->selected) {
        for(guint i=1;i<list->len;i++) if(!g_strcmp0(c->selected,g_ptr_array_index(list,i))) {index=i;break;}
        if(!index) {missing=TRUE;index=list->len;g_ptr_array_add(list,g_strdup(c->selected));}
    }
    if(paths_equal(list,c->paths) && (c->custom || missing==c->missing)) {
        gboolean availability_changed=missing!=c->missing;
        c->missing=missing;
        g_ptr_array_unref(list);
        if(availability_changed && c->comm) update_connection(c);
        return G_SOURCE_CONTINUE;
    }
    c->refreshing=TRUE;
    char **labels=g_new0(char *,list->len+2);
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
    labels[list->len]=g_strdup("Custom device...");
    g_signal_handlers_block_by_func(c->device,G_CALLBACK(changed),c);
    gtk_string_list_splice(c->devices,0,g_list_model_get_n_items(G_LIST_MODEL(c->devices)),(const char *const *)labels);
    g_strfreev(labels);
    g_ptr_array_unref(c->paths);c->paths=list;c->missing=missing;
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->device),index);
    g_signal_handlers_unblock_by_func(c->device,G_CALLBACK(changed),c);
    c->refreshing=FALSE;if(c->comm) update_connection(c);return G_SOURCE_CONTINUE;
}
static void refresh_clicked(GtkButton *b,gpointer data) {(void)b;refresh(data);}
static void draw_led(GtkDrawingArea *area,cairo_t *cr,int w,int h,gpointer data) {
    (void)area;JacConfiguration *c=data;
    cairo_arc(cr,w/2.0,h/2.0,6,0,2*G_PI);
    if(jac_comm_connected(c->comm)) cairo_set_source_rgb(cr,0.15,0.64,0.41);
    else if(c->connecting || c->retry) cairo_set_source_rgb(cr,c->lit?0.90:0.28,c->lit?0.65:0.20,0.04);
    else cairo_set_source_rgb(cr,c->lit?0.88:0.27,c->lit?0.12:0.045,c->lit?0.12:0.045);
    cairo_fill(cr);
}
static gboolean blink(gpointer data) {
    JacConfiguration *c=data;
    gint64 interval=(c->connecting||c->retry)?250000:1000000;
    c->lit=(g_get_monotonic_time()/interval)%2==0;
    gtk_widget_queue_draw(c->led);return G_SOURCE_CONTINUE;
}
static void attach(GtkGrid *grid,int row,const char *name,GtkWidget *w) {
    GtkWidget *label=gtk_label_new(name);gtk_widget_set_halign(label,GTK_ALIGN_START);
    gtk_grid_attach(grid,label,0,row,1,1);gtk_widget_set_hexpand(w,TRUE);gtk_grid_attach(grid,w,1,row,1,1);
}
JacConfiguration *jac_configuration_new(void) {
    JacConfiguration *c=g_new0(JacConfiguration,1);c->refreshing=TRUE;c->bt_fd=-1;
    c->filename=g_build_filename(g_get_user_config_dir(),"jac","config.json",NULL);
    char *raw=NULL; cJSON *o=NULL;
    if(g_file_get_contents(c->filename,&raw,NULL,NULL)) {o=cJSON_Parse(raw);g_free(raw);}
    cJSON *geometry=cJSON_GetObjectItemCaseSensitive(o,"window");
    cJSON *w=cJSON_GetObjectItemCaseSensitive(geometry,"width"), *h=cJSON_GetObjectItemCaseSensitive(geometry,"height");
    cJSON *x=cJSON_GetObjectItemCaseSensitive(geometry,"x"), *y=cJSON_GetObjectItemCaseSensitive(geometry,"y");
    c->window_width=cJSON_IsNumber(w)?w->valueint:640;
    c->window_height=cJSON_IsNumber(h)?h->valueint:480;
    c->window_position=cJSON_IsNumber(x)&&cJSON_IsNumber(y);
    if(c->window_position) {c->window_x=x->valueint;c->window_y=y->valueint;}
    c->window_maximized=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(geometry,"maximized"));
    c->selected=g_strdup(field(o,"device"));
    c->custom=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"custom_device"));c->paths=g_ptr_array_new_with_free_func(g_free);
    c->pending_devices=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
    c->page=gtk_scrolled_window_new();
    GtkScrolledWindow *scroll=GTK_SCROLLED_WINDOW(c->page);
    gtk_scrolled_window_set_policy(scroll,GTK_POLICY_AUTOMATIC,GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_overlay_scrolling(scroll,FALSE);
    gtk_scrolled_window_set_min_content_width(scroll,0);
    gtk_scrolled_window_set_min_content_height(scroll,0);
    gtk_scrolled_window_set_propagate_natural_width(scroll,FALSE);
    gtk_scrolled_window_set_propagate_natural_height(scroll,FALSE);
    /* Keep the configuration content accessible even in a small window. */
    GtkWidget *viewport=gtk_viewport_new(NULL,NULL);
    gtk_scrollable_set_hscroll_policy(GTK_SCROLLABLE(viewport),GTK_SCROLL_NATURAL);
    gtk_scrollable_set_vscroll_policy(GTK_SCROLLABLE(viewport),GTK_SCROLL_MINIMUM);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,12);
    gtk_viewport_set_child(GTK_VIEWPORT(viewport),box);
    gtk_scrolled_window_set_child(scroll,viewport);
    gtk_widget_set_hexpand(c->page,TRUE);
    gtk_widget_set_vexpand(c->page,TRUE);
    gtk_widget_set_margin_start(box,16);gtk_widget_set_margin_end(box,16);gtk_widget_set_margin_top(box,16);gtk_widget_set_margin_bottom(box,16);
    GtkWidget *heading=gtk_label_new("Communications");gtk_widget_set_halign(heading,GTK_ALIGN_START);gtk_widget_add_css_class(heading,"title-2");gtk_box_append(GTK_BOX(box),heading);
    GtkWidget *grid=gtk_grid_new();c->grid=grid;gtk_grid_set_row_spacing(GTK_GRID(grid),8);gtk_grid_set_column_spacing(GTK_GRID(grid),16);gtk_box_append(GTK_BOX(box),grid);
    const char *types[]={"USB Serial","TCP/IP","Bluetooth",NULL};
    c->transport=gtk_drop_down_new_from_strings(types);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->transport),!g_strcmp0(field(o,"transport"),"TCP/IP")?1:!g_strcmp0(field(o,"transport"),"Bluetooth")?2:0);
    attach(GTK_GRID(grid),0,"Connection type",c->transport);
    c->devices=gtk_string_list_new(NULL);c->device=gtk_drop_down_new(G_LIST_MODEL(g_object_ref(c->devices)),NULL);
    GtkWidget *devrow=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);gtk_widget_set_hexpand(c->device,TRUE);gtk_box_append(GTK_BOX(devrow),c->device);
    GtkWidget *button=gtk_button_new_from_icon_name("view-refresh-symbolic");gtk_widget_set_tooltip_text(button,"Refresh serial devices");gtk_box_append(GTK_BOX(devrow),button);g_signal_connect(button,"clicked",G_CALLBACK(refresh_clicked),c);
    GtkWidget *devbox=gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
    gtk_box_append(GTK_BOX(devbox),devrow);
    c->custom_entry=gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(c->custom_entry),"/tmp/jac-console or /dev/rfcomm0");
    gtk_widget_set_tooltip_text(c->custom_entry,"Absolute path to a serial device; saved as entered");
    if(c->custom && c->selected)gtk_editable_set_text(GTK_EDITABLE(c->custom_entry),c->selected);
    gtk_widget_set_visible(c->custom_entry,c->custom);
    gtk_box_append(GTK_BOX(devbox),c->custom_entry);
    g_signal_connect(c->custom_entry,"changed",G_CALLBACK(custom_changed),c);
    attach(GTK_GRID(grid),1,"Serial device",devbox);
    const char *labels[]={"Baud rate","Data bits","Parity","Stop bits","Flow control"};
    for(guint i=0;i<G_N_ELEMENTS(keys);i++) {
        c->settings[i]=gtk_drop_down_new_from_strings(options[i]);guint n=defaults[i];const char *v=field(o,keys[i]);
        for(guint j=0;options[i][j];j++) if(v && !strcmp(v,options[i][j])) {n=j;break;}
        gtk_drop_down_set_selected(GTK_DROP_DOWN(c->settings[i]),n);attach(GTK_GRID(grid),i+2,labels[i],c->settings[i]);
        g_signal_connect(c->settings[i],"notify::selected",G_CALLBACK(changed),c);
    }
    c->tcp_host=gtk_entry_new();gtk_entry_set_placeholder_text(GTK_ENTRY(c->tcp_host),"Hostname or IPv4 address");
    gtk_editable_set_text(GTK_EDITABLE(c->tcp_host),field(o,"tcp_host")?field(o,"tcp_host"):"localhost");
    attach(GTK_GRID(grid),7,"Host",c->tcp_host);
    c->tcp_port=gtk_spin_button_new_with_range(1,65535,1);
    cJSON *port=cJSON_GetObjectItemCaseSensitive(o,"tcp_port");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->tcp_port),cJSON_IsNumber(port)&&port->valueint>=1&&port->valueint<=65535?port->valueint:50000);
    attach(GTK_GRID(grid),8,"Port",c->tcp_port);
    c->bt_address=gtk_entry_new();gtk_entry_set_placeholder_text(GTK_ENTRY(c->bt_address),"AA:BB:CC:DD:EE:FF");
    gtk_editable_set_text(GTK_EDITABLE(c->bt_address),field(o,"bt_address")?field(o,"bt_address"):"");
    attach(GTK_GRID(grid),9,"Bluetooth address",c->bt_address);
    c->bt_channel=gtk_spin_button_new_with_range(1,30,1);
    cJSON *channel=cJSON_GetObjectItemCaseSensitive(o,"bt_channel");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->bt_channel),cJSON_IsNumber(channel)&&channel->valueint>=1&&channel->valueint<=30?channel->valueint:1);
    attach(GTK_GRID(grid),10,"RFCOMM channel",c->bt_channel);
    g_signal_connect(c->bt_address,"changed",G_CALLBACK(tcp_changed),c);
    g_signal_connect(c->bt_channel,"value-changed",G_CALLBACK(tcp_changed),c);
    transport_visibility(c);
    g_signal_connect(c->transport,"notify::selected",G_CALLBACK(changed),c);
    g_signal_connect(c->tcp_host,"changed",G_CALLBACK(tcp_changed),c);
    g_signal_connect(c->tcp_port,"value-changed",G_CALLBACK(tcp_changed),c);
    c->autoconnect=gtk_check_button_new_with_label("Connect automatically at startup");c->reconnect=gtk_check_button_new_with_label("Reconnect automatically after device loss");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->autoconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_connect")));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->reconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_reconnect")));cJSON_Delete(o);
    gtk_box_append(GTK_BOX(box),c->autoconnect);gtk_box_append(GTK_BOX(box),c->reconnect);
    g_signal_connect(c->autoconnect,"toggled",G_CALLBACK(toggled),c);g_signal_connect(c->reconnect,"toggled",G_CALLBACK(toggled),c);
    gtk_box_append(GTK_BOX(box),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);gtk_box_append(GTK_BOX(box),row);
    c->status=gtk_label_new("Disconnected");gtk_label_set_wrap(GTK_LABEL(c->status),TRUE);gtk_widget_set_hexpand(c->status,TRUE);gtk_widget_set_halign(c->status,GTK_ALIGN_START);gtk_box_append(GTK_BOX(row),c->status);
    GtkWidget *connect=gtk_button_new_with_label("Connect");c->connect=connect;gtk_widget_set_sensitive(connect,FALSE);gtk_box_append(GTK_BOX(row),connect);
    c->led=gtk_drawing_area_new();gtk_widget_set_size_request(c->led,20,20);gtk_widget_set_valign(c->led,GTK_ALIGN_CENTER);gtk_widget_set_tooltip_text(c->led,"Disconnected");c->lit=TRUE;
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(c->led),draw_led,c,NULL);
    refresh(c);g_signal_connect(c->device,"notify::selected",G_CALLBACK(changed),c);
    c->refresh_timer=g_timeout_add(250,refresh,c);c->blink_timer=g_timeout_add(125,blink,c);c->refreshing=FALSE;
    return c;
}
GtkWidget *jac_configuration_page(JacConfiguration *c){return c->page;}
GtkWidget *jac_configuration_led(JacConfiguration *c){return c->led;}
void jac_configuration_free(JacConfiguration *c){if(!c)return;cancel_attempt(c);if(c->comm_timer)g_source_remove(c->comm_timer);jac_comm_free(c->comm);if(c->geometry_timer)g_source_remove(c->geometry_timer);g_source_remove(c->refresh_timer);g_source_remove(c->blink_timer);g_object_unref(c->devices);g_ptr_array_unref(c->paths);g_hash_table_unref(c->pending_devices);g_free(c->selected);g_free(c->filename);g_free(c);}

/* Geometry is expressed in GTK logical pixels. Position is best-effort on X11;
 * Wayland intentionally delegates window placement to the compositor. */
static gboolean geometry_fits(JacConfiguration *c,GdkDisplay *display) {
    if(c->window_width<=0 || c->window_height<=0) return FALSE;
    GListModel *monitors=gdk_display_get_monitors(display);
    for(guint i=0;i<g_list_model_get_n_items(monitors);i++) {
        GdkMonitor *monitor=g_list_model_get_item(monitors,i);
        GdkRectangle r;gdk_monitor_get_geometry(monitor,&r);g_object_unref(monitor);
        if(c->window_width>r.width || c->window_height>r.height) continue;
        if(!c->window_position || (c->window_x>=r.x && c->window_y>=r.y &&
           (gint64)c->window_x+c->window_width<=(gint64)r.x+r.width &&
           (gint64)c->window_y+c->window_height<=(gint64)r.y+r.height)) return TRUE;
    }
    return FALSE;
}
static void capture_geometry(JacConfiguration *c,GtkWindow *window) {
    if(gtk_window_is_maximized(window) || gtk_window_is_fullscreen(window)) return;
    GdkSurface *surface=gtk_native_get_surface(GTK_NATIVE(window));
    if(!surface || !gdk_surface_get_mapped(surface)) return;
    /* Read the actual allocated dimensions, not the startup size request. */
    int w=gtk_widget_get_width(GTK_WIDGET(window));
    int h=gtk_widget_get_height(GTK_WIDGET(window));
    if(w<=0 || h<=0) {w=gdk_surface_get_width(surface);h=gdk_surface_get_height(surface);}
    if(w<=0 || h<=0) return;
    c->window_width=w;c->window_height=h;
#if defined(JAC_HAVE_X11) && defined(GDK_WINDOWING_X11)
    if(GDK_IS_X11_SURFACE(surface)) {
        Display *d=gdk_x11_display_get_xdisplay(gdk_surface_get_display(surface));
        Window xid=gdk_x11_surface_get_xid(surface),child;
        int x,y,scale=gdk_surface_get_scale_factor(surface);
        if(XTranslateCoordinates(d,xid,DefaultRootWindow(d),0,0,&x,&y,&child)) {
            c->window_x=x/scale;c->window_y=y/scale;c->window_position=TRUE;
        }
    }
#endif
}
/* Poll actual geometry on the GTK main loop, independent of resize signals.
 * No disk writes unless the stored geometry changes. */
static gboolean poll_geometry(gpointer data) {
    GtkWindow *window=GTK_WINDOW(data);
    JacConfiguration *c=g_object_get_data(G_OBJECT(window),"jac-configuration");
    if(!c) return G_SOURCE_REMOVE;
    if(!gtk_widget_get_mapped(GTK_WIDGET(window))) return G_SOURCE_CONTINUE;
    int w=c->window_width,h=c->window_height,x=c->window_x,y=c->window_y;
    gboolean position=c->window_position,maximized=c->window_maximized;
    capture_geometry(c,window);
    c->window_maximized=gtk_window_is_maximized(window);
    if(w!=c->window_width || h!=c->window_height || x!=c->window_x ||
       y!=c->window_y || position!=c->window_position ||
       maximized!=c->window_maximized) save(c);
    return G_SOURCE_CONTINUE;
}
static void restore_mapped(GtkWidget *widget,gpointer data) {
    JacConfiguration *c=data;
    GdkSurface *surface=gtk_native_get_surface(GTK_NATIVE(widget));
    if(!surface) return;
    g_signal_handlers_disconnect_by_func(widget,G_CALLBACK(restore_mapped),data);
#if defined(JAC_HAVE_X11) && defined(GDK_WINDOWING_X11)
    if(c->window_position && GDK_IS_X11_SURFACE(surface)) {
        Display *d=gdk_x11_display_get_xdisplay(gdk_surface_get_display(surface));
        Window xid=gdk_x11_surface_get_xid(surface);
        int scale=gdk_surface_get_scale_factor(surface);
        /* EWMH move request, static gravity means client-area coordinates. */
        XEvent e={0};e.xclient.type=ClientMessage;e.xclient.window=xid;
        e.xclient.message_type=XInternAtom(d,"_NET_MOVERESIZE_WINDOW",False);
        e.xclient.format=32;e.xclient.data.l[0]=StaticGravity | (1L<<8) | (1L<<9) | (1L<<12);
        e.xclient.data.l[1]=(long)c->window_x*scale;e.xclient.data.l[2]=(long)c->window_y*scale;
        XSendEvent(d,DefaultRootWindow(d),False,SubstructureRedirectMask|SubstructureNotifyMask,&e);
        XFlush(d);
    }
#endif
    if(!c->geometry_timer)
        c->geometry_timer=g_timeout_add(500,poll_geometry,widget);
}
/* Queue and flush the last notification before enabling local testing or closing.
 * A blocked or lost device must not prevent the operator from disconnecting. */
static void send_notification(JacConfiguration *c, const char *line) {
    if (!jac_comm_send(c->comm,line)) {
        char *msg=g_strdup_printf("Cannot queue connection notification | Reply: %s",line);
        jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,msg);g_free(msg);
        return;
    }
    /* Match the regular TX log convention: accepted by the transport queue. */
    jac_diagnostics_log_safe(c->diagnostics,JAC_TX,line);
    if (!jac_comm_flush(c->comm,250)) {
        char *msg=g_strdup_printf("Connection notification could not be drained | Reply: %s",line);
        jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,msg);g_free(msg);
    }
}
static void notify_disconnect(JacConfiguration *c) {
    if(jac_comm_connected(c->comm))
        send_notification(c,"{\"REP\":\"DISCONNECT\"}");
}
static gboolean save_on_close(GtkWindow *window,gpointer data) {
    JacConfiguration *c=data;
    if(c->geometry_timer) {g_source_remove(c->geometry_timer);c->geometry_timer=0;}
    capture_geometry(c,window);
    c->window_maximized=gtk_window_is_maximized(window);
    save(c);
    if(c->comm_timer){g_source_remove(c->comm_timer);c->comm_timer=0;}
    cancel_attempt(c);
    if(c->comm){notify_disconnect(c);jac_comm_close(c->comm);}
    return FALSE;
}
void jac_configuration_restore_window(JacConfiguration *c,GtkWindow *window) {
    GdkDisplay *display=gtk_widget_get_display(GTK_WIDGET(window));
#if defined(JAC_HAVE_X11) && defined(GDK_WINDOWING_X11)
    if(!GDK_IS_X11_DISPLAY(display)) c->window_position=FALSE;
#else
    c->window_position=FALSE;
#endif
    if(!geometry_fits(c,display)) {
        c->window_width=640;c->window_height=480;
        c->window_position=FALSE;c->window_maximized=FALSE;
    }
    gtk_window_set_default_size(window,c->window_width,c->window_height);
    if(c->window_maximized) gtk_window_maximize(window);
    g_signal_connect(window,"map",G_CALLBACK(restore_mapped),c);
    g_signal_connect(window,"close-request",G_CALLBACK(save_on_close),c);
}

/* Connection policy lives here; the transport itself knows nothing about GTK. */
static const char *setting(JacConfiguration *c,guint i) {
    guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->settings[i]));
    return n<g_list_model_get_n_items(gtk_drop_down_get_model(GTK_DROP_DOWN(c->settings[i])))?options[i][n]:options[i][defaults[i]];
}
static gboolean available(JacConfiguration *c) {
    if(is_tcp(c))return *tcp_host(c)!=0;
    if(is_bt(c)){struct jac_rfcomm_addr addr;return jac_rfcomm_address(&addr,bt_address(c),bt_channel(c))==0;}
    if(c->custom)return custom_available(c->selected);
    return c->selected && *c->selected && !c->missing &&
        g_ptr_array_find_with_equal_func(c->paths,c->selected,g_str_equal,NULL) &&
        g_file_test(c->selected,G_FILE_TEST_EXISTS);
}
static void update_connection(JacConfiguration *c) {
    gboolean live=jac_comm_connected(c->comm), busy=c->connecting||c->retry;
    const char *state=live?"Connected":busy?"Connecting / waiting for connection":"Disconnected";
    gtk_label_set_text(GTK_LABEL(c->status),state);
    gtk_label_set_text(GTK_LABEL(c->host_status),state);
    const char *button_label=live?"Disconnect":busy?"Cancel":"Connect";
    gboolean can_connect=live||busy||available(c);
    GtkWidget *diag_connect=jac_diagnostics_connection_button(c->diagnostics);
    gtk_button_set_label(GTK_BUTTON(c->connect),button_label);
    gtk_widget_set_sensitive(c->connect,can_connect);
    gtk_button_set_label(GTK_BUTTON(diag_connect),button_label);
    gtk_widget_set_sensitive(diag_connect,can_connect);
    gtk_widget_set_sensitive(c->grid,!live&&!busy);
    gtk_widget_set_sensitive(c->autoconnect,!live&&!busy);
    gtk_widget_set_sensitive(c->reconnect,!live&&!busy);
    char *tip=is_tcp(c)?g_strdup_printf("%s — %s:%u",state,tcp_host(c),tcp_port(c)):
        is_bt(c)?g_strdup_printf("%s — %s channel %u",state,bt_address(c),bt_channel(c)):
        g_strdup_printf("%s — %s at %s baud",state,c->selected&&*c->selected?c->selected:"No device",setting(c,0));
    gtk_widget_set_tooltip_text(c->led,tip);g_free(tip);gtk_widget_queue_draw(c->led);
}
static void incoming(void *data,const char *line) {JacConfiguration *c=data;jac_application_receive(c->application,line);}
static void framing_error(void *data,const char *line) {JacConfiguration *c=data;jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,line);}
static gboolean outgoing(gpointer data,const char *line) {JacConfiguration *c=data;return jac_comm_send(c->comm,line);}
static void disconnected(JacConfiguration *c,gboolean lost) {
    if(!lost)notify_disconnect(c);
    jac_comm_close(c->comm);
    jac_application_set_sender(c->application,NULL,NULL);
    jac_diagnostics_set_connected(c->diagnostics,FALSE);
    c->retry=lost && gtk_check_button_get_active(GTK_CHECK_BUTTON(c->reconnect));
    c->connecting=FALSE;c->next_attempt=g_get_monotonic_time()+5*G_USEC_PER_SEC;
    jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,lost?"Connection lost":"Disconnected by operator");
    gtk_stack_set_visible_child_name(c->host_stack,"diagnostics");
    update_connection(c);
}
static void connection_finished(JacConfiguration *c,gboolean ok,gboolean retry,const char *error) {
    c->connecting=FALSE;
    if(ok) {
        c->retry=FALSE;
        jac_diagnostics_set_connected(c->diagnostics,TRUE);
        jac_application_set_sender(c->application,outgoing,c);
        gtk_stack_set_visible_child_name(c->host_stack,"application");
        char *msg=is_tcp(c)?g_strdup_printf("Connected to %s:%u over TCP/IP",tcp_host(c),tcp_port(c)):
            is_bt(c)?g_strdup_printf("Connected to %s channel %u over Bluetooth",bt_address(c),bt_channel(c)):
            g_strdup_printf("Connected to %s at %s baud, %s data bits, %s parity, %s stop bits, %s flow control",c->selected,setting(c,0),setting(c,1),setting(c,2),setting(c,3),setting(c,4));
        jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,msg);g_free(msg);
        send_notification(c,"{\"REP\":\"CONNECT\"}");
    } else {
        c->retry=retry;c->next_attempt=g_get_monotonic_time()+5*G_USEC_PER_SEC;
        char *msg=g_strdup_printf("Cannot connect to %s: %s",is_tcp(c)?tcp_host(c):is_bt(c)?bt_address(c):c->selected,error);
        jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,msg);g_free(msg);
    }
    update_connection(c);
    if(!ok&&!c->retry)gtk_label_set_text(GTK_LABEL(c->status),error);
}
static void tcp_connected(GObject *source,GAsyncResult *result,gpointer data) {
    TcpAttempt *a=data;GError *error=NULL;
    GSocketConnection *connection=g_socket_client_connect_finish(G_SOCKET_CLIENT(source),result,&error);
    JacConfiguration *c=a->owner;
    if(c) {
        c->attempt=NULL;
        gboolean ok=FALSE;
        const char *message=error?error->message:"TCP connection failed";
        if(connection) {
            int fd=fcntl(g_socket_get_fd(g_socket_connection_get_socket(connection)),F_DUPFD_CLOEXEC,0);
            if(fd<0)message=g_strerror(errno);
            else {ok=jac_comm_adopt_tcp(c->comm,fd);message=jac_comm_error(c->comm);}
        }
        connection_finished(c,ok,a->retry,message);
    }
    g_clear_object(&connection);g_clear_error(&error);g_object_unref(a->cancel);g_free(a);
}
static void bt_finish(JacConfiguration *c,int error) {
    int fd=c->bt_fd;c->bt_fd=-1;
    if(error){if(fd>=0)close(fd);connection_finished(c,FALSE,c->bt_retry,g_strerror(error));return;}
    gboolean ok=jac_comm_adopt_bluetooth(c->comm,fd);
    connection_finished(c,ok,c->bt_retry,jac_comm_error(c->comm));
}
static void bt_poll(JacConfiguration *c) {
    struct pollfd p={c->bt_fd,POLLOUT,0};
    int n=poll(&p,1,0);
    if(n<0 && errno!=EINTR){bt_finish(c,errno);return;}
    if(n>0){int error=0;socklen_t len=sizeof error;
        if(getsockopt(c->bt_fd,SOL_SOCKET,SO_ERROR,&error,&len)<0)error=errno;
        if(!error && !(p.revents&POLLOUT))error=EIO;
        bt_finish(c,error);
    } else if(g_get_monotonic_time()>=c->bt_deadline)bt_finish(c,ETIMEDOUT);
}
static void connect_device(JacConfiguration *c) {
    if(!available(c)||c->connecting)return;
    gboolean retry=c->retry && gtk_check_button_get_active(GTK_CHECK_BUTTON(c->reconnect));c->connecting=TRUE;update_connection(c);
    if(is_tcp(c)) {
        GSocketClient *client=g_socket_client_new();
        g_socket_client_set_enable_proxy(client,FALSE);
        g_socket_client_set_family(client,G_SOCKET_FAMILY_IPV4);
        g_socket_client_set_timeout(client,5);
        GSocketConnectable *address=g_network_address_new(tcp_host(c),tcp_port(c));
        TcpAttempt *a=g_new0(TcpAttempt,1);a->owner=c;a->retry=retry;a->cancel=g_cancellable_new();c->attempt=a;
        g_socket_client_connect_async(client,address,a->cancel,tcp_connected,a);
        g_object_unref(address);g_object_unref(client);
    } else if(is_bt(c)) {
        struct jac_rfcomm_addr address;c->bt_retry=retry;
        if(jac_rfcomm_address(&address,bt_address(c),bt_channel(c))<0){bt_finish(c,errno);return;}
        c->bt_fd=jac_rfcomm_socket();
        if(c->bt_fd<0){bt_finish(c,errno);return;}
        c->bt_deadline=g_get_monotonic_time()+15*G_USEC_PER_SEC;
        if(connect(c->bt_fd,(struct sockaddr *)&address,sizeof address)==0)bt_finish(c,0);
        else if(errno!=EINPROGRESS && errno!=EAGAIN && errno!=EALREADY)bt_finish(c,errno);
    } else {
        gboolean ok=jac_comm_open(c->comm,c->selected,atoi(setting(c,0)),atoi(setting(c,1)),setting(c,2),atoi(setting(c,3)),setting(c,4));
        connection_finished(c,ok,retry,jac_comm_error(c->comm));
    }
}
static void connect_clicked(GtkButton *b,gpointer data) {
    (void)b;JacConfiguration *c=data;
    if(jac_comm_connected(c->comm))disconnected(c,FALSE);
    else if(c->retry||c->connecting){c->retry=FALSE;cancel_attempt(c);update_connection(c);}
    else connect_device(c);
}
static gboolean poll_comm(gpointer data) {
    JacConfiguration *c=data;
    if(c->bt_fd>=0)bt_poll(c);
    if(jac_comm_connected(c->comm)) {
        if(!jac_comm_poll(c->comm)) {
            jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,jac_comm_error(c->comm));
            disconnected(c,TRUE);
        }
    } else if(!c->connecting && c->retry && available(c) && g_get_monotonic_time()>=c->next_attempt)connect_device(c);
    return G_SOURCE_CONTINUE;
}
void jac_configuration_start(JacConfiguration *c,JacApplication *a,JacDiagnostics *d,GtkWidget *status,GtkStack *stack) {
    c->application=a;c->diagnostics=d;c->host_status=status;c->host_stack=stack;
    c->comm=jac_comm_new(incoming,framing_error,c);
    if(!c->comm){jac_diagnostics_log_safe(d,JAC_ERROR,"Cannot allocate communications transport");return;}
    g_signal_connect(c->connect,"clicked",G_CALLBACK(connect_clicked),c);
    g_signal_connect(jac_diagnostics_connection_button(d),"clicked",G_CALLBACK(connect_clicked),c);
    c->retry=(is_tcp(c)?*tcp_host(c)!=0:is_bt(c)?available(c):c->selected&&*c->selected)&&gtk_check_button_get_active(GTK_CHECK_BUTTON(c->autoconnect));
    c->next_attempt=g_get_monotonic_time();
    c->comm_timer=g_timeout_add(10,poll_comm,c);update_connection(c);
}

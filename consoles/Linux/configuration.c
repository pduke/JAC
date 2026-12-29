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
#include "jac-version.h"
#include "communications.h"
#include "protocol.h"
#include "serial-session.h"
#include "bluetooth-pairing.h"
#include "../../libraries/Linux/jac-rfcomm-socket.h"
#include <poll.h>
#include <cjson/cJSON.h>
#include <glib/gstdio.h>
#include <gio/gio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>

typedef struct { JacConfiguration *owner; GCancellable *cancel; gboolean retry; } TcpAttempt;
typedef struct { JacConfiguration *owner; GSubprocess *process; guint timeout; } BtSdp;
typedef struct { JacConfiguration *owner; GCancellable *cancel; } BtScan;
typedef struct { JacConfiguration *owner; GCancellable *cancel; } BtInventory;
typedef struct { char *address, *label, *path; gboolean paired, legacy_pairing; } BtDevice;
typedef struct {
    JacConfiguration *owner;
    GCancellable *cancel;
    char *path, *adapter, *bluez, *device_label;
    GError *failure;
    GDBusConnection *bus;
    guint agent_id, stage;
    gint64 deadline;
    GtkWidget *dialog, *message, *pin_entry;
    GDBusMethodInvocation *prompt;
    JacBtPrompt prompt_kind;
    gboolean legacy_pairing;
} BtPair;
#if defined(JAC_HAVE_X11) && defined(GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#endif

struct JacConfiguration {
    GtkWidget *page, *led, *device, *status, *settings[5], *json_mode, *autoconnect, *reconnect;
    GtkWidget *led_group, *tx_led, *rx_led, *app_theme;
    gboolean tx_lit, rx_lit;
    GtkStringList *devices;
    GtkWidget *custom_entry, *transport, *tcp_host, *tcp_port, *bt_address, *bt_channel;
    GtkWidget *bt_devices, *bt_scan_button, *bt_scan_status, *bt_pair_button;
    GPtrArray *bt_results;
    BtScan *bt_scan;
    BtInventory *bt_inventory_pending;
    GDBusObjectManager *bt_inventory;
    gint64 bt_inventory_retry_at;
    JacBtPairState bt_state;
    BtPair *bt_pair;
    BtSdp *bt_sdp;
    unsigned bt_resolved_channel;
    int bt_fd;
    gint64 bt_deadline, bt_retry_at;
    unsigned bt_sdp_retries;
    gboolean bt_retry;
    TcpAttempt *attempt;
    gboolean custom, log_communications, ignore_errors, compact_toolbar;
    GtkWidget *connect, *grid, *host_status;
    GtkStack *host_stack;
    JacCommunications *comm;
    JacApplication *application;
    JacDiagnostics *diagnostics;
    guint comm_timer;
    gboolean retry, connecting;
    gint64 next_attempt;
    JacSerialSession serial_session;
    GPtrArray *paths;
    GHashTable *pending_devices;
    char *selected, *filename;
    guint refresh_timer, geometry_timer;
    gboolean refreshing, missing;
    int window_width, window_height, window_x, window_y;
    gboolean window_position, window_maximized;
};
static const char *keys[] = {"baud", "data_bits", "parity", "stop_bits", "flow_control"};
static const char *baud[] = {"1200","2400","4800","9600","19200","38400","57600","115200","230400","250000","460800","500000","921600","1000000","1152000","2000000",NULL};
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
    c->bt_retry_at=0;
    if(c->bt_sdp){BtSdp *a=c->bt_sdp;c->bt_sdp=NULL;a->owner=NULL;g_subprocess_force_exit(a->process);}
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
    cJSON_AddStringToObject(o,"application_theme",jac_theme_name((JacTheme)gtk_drop_down_get_selected(GTK_DROP_DOWN(c->app_theme))));
    cJSON_AddStringToObject(o,"json_mode",gtk_drop_down_get_selected(GTK_DROP_DOWN(c->json_mode))==1?"Compact":"Verbose");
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
    cJSON_AddBoolToObject(o,"log_communications",c->log_communications);
    cJSON_AddBoolToObject(o,"ignore_errors",c->ignore_errors);
    cJSON_AddBoolToObject(o,"compact_toolbar",c->compact_toolbar);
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
    for(int row=1;row<=12;row++)for(int col=0;col<2;col++) {
        GtkWidget *w=gtk_grid_get_child_at(GTK_GRID(c->grid),col,row);
        if(w)gtk_widget_set_visible(w,row<=6?!tcp&&!bt:row<=8?tcp:bt);
    }
}
static void tcp_changed(GtkWidget *widget,gpointer data) {
    JacConfiguration *c=data;
    if(c->refreshing)return;
    if(widget==c->bt_address && c->bt_devices) {
        guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->bt_devices));
        if(n>0 && n<=c->bt_results->len) {
            BtDevice *d=g_ptr_array_index(c->bt_results,n-1);
            if(g_ascii_strcasecmp(d->address,bt_address(c))) {
                c->refreshing=TRUE;
                gtk_drop_down_set_selected(GTK_DROP_DOWN(c->bt_devices),0);
                c->refreshing=FALSE;
            }
        }
    }
    save(c);if(c->comm)update_connection(c);
}
/* BlueZ discovery is Linux-specific; RFCOMM and the JAC stream remain
 * independent of D-Bus. Use a private bus connection so our discovery
 * session is released even if the worker is cancelled or JAC exits. */
static void bt_device_free(gpointer data) {
    BtDevice *d=data;g_free(d->address);g_free(d->label);g_free(d->path);g_free(d);
}
static gint bt_device_compare(gconstpointer a,gconstpointer b) {
    const BtDevice *da=*(BtDevice *const *)a,*db=*(BtDevice *const *)b;
    return g_strcmp0(da->label,db->label);
}
static GVariant *bt_objects(GDBusConnection *bus,GCancellable *cancel,GError **error) {
    return g_dbus_connection_call_sync(bus,"org.bluez","/",
        "org.freedesktop.DBus.ObjectManager","GetManagedObjects",NULL,
        G_VARIANT_TYPE("(a{oa{sa{sv}}})"),G_DBUS_CALL_FLAGS_NONE,5000,cancel,error);
}
static GVariant *bt_adapter_call(GDBusConnection *bus,const char *adapter,
        const char *method,GVariant *args,GCancellable *cancel,GError **error) {
    return g_dbus_connection_call_sync(bus,"org.bluez",adapter,"org.bluez.Adapter1",
        method,args,G_VARIANT_TYPE("()"),G_DBUS_CALL_FLAGS_NONE,5000,cancel,error);
}
static void bt_scan_worker(GTask *task,gpointer source,gpointer task_data,GCancellable *cancel) {
    (void)source;(void)task_data;
    GError *error=NULL; GDBusConnection *bus=NULL; GVariant *objects=NULL,*reply=NULL;
    char *adapter=NULL; gboolean started=FALSE;
    GPtrArray *results=g_ptr_array_new_with_free_func(bt_device_free);
    char *address=g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM,cancel,&error);
    if(!address)goto done;
    bus=g_dbus_connection_new_for_address_sync(address,
        G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT|G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,
        NULL,cancel,&error);g_free(address);
    if(!bus)goto done;
    g_dbus_connection_set_exit_on_close(bus,FALSE);
    objects=bt_objects(bus,cancel,&error);if(!objects)goto done;
    GVariantIter *it=NULL; const char *path; GVariant *interfaces;
    g_variant_get(objects,"(a{oa{sa{sv}}})",&it);
    while(g_variant_iter_next(it,"{&o@a{sa{sv}}}",&path,&interfaces)) {
        GVariant *props=g_variant_lookup_value(interfaces,"org.bluez.Adapter1",G_VARIANT_TYPE_VARDICT);
        gboolean powered=FALSE;
        if(props && g_variant_lookup(props,"Powered","b",&powered) && powered &&
           (!adapter || g_strcmp0(path,adapter)<0)) {g_free(adapter);adapter=g_strdup(path);}
        g_clear_pointer(&props,g_variant_unref);g_variant_unref(interfaces);
    }
    g_variant_iter_free(it);g_clear_pointer(&objects,g_variant_unref);
    if(!adapter){g_set_error_literal(&error,G_IO_ERROR,G_IO_ERROR_NOT_FOUND,"No powered Bluetooth adapter");goto done;}
    GVariantBuilder filter;g_variant_builder_init(&filter,G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&filter,"{sv}","Transport",g_variant_new_string("bredr"));
    reply=bt_adapter_call(bus,adapter,"SetDiscoveryFilter",g_variant_new("(a{sv})",&filter),cancel,&error);
    if(!reply)goto done;
    g_clear_pointer(&reply,g_variant_unref);
    reply=bt_adapter_call(bus,adapter,"StartDiscovery",NULL,cancel,&error);
    if(!reply)goto done;
    started=TRUE;g_clear_pointer(&reply,g_variant_unref);
    gint64 deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
    while(!g_cancellable_is_cancelled(cancel) && g_get_monotonic_time()<deadline)g_usleep(100000);
    if(g_cancellable_set_error_if_cancelled(cancel,&error))goto done;
    objects=bt_objects(bus,cancel,&error);if(!objects)goto done;
    g_variant_get(objects,"(a{oa{sa{sv}}})",&it);
    while(g_variant_iter_next(it,"{&o@a{sa{sv}}}",&path,&interfaces)) {
        GVariant *props=g_variant_lookup_value(interfaces,"org.bluez.Device1",G_VARIANT_TYPE_VARDICT);
        const char *mac=NULL,*name=NULL,*parent=NULL,*type=NULL; gboolean paired=FALSE, legacy_pairing=FALSE;
        if(props && g_variant_lookup(props,"Adapter","&o",&parent) && !g_strcmp0(parent,adapter) &&
           g_variant_lookup(props,"Address","&s",&mac)) {
            struct jac_rfcomm_addr parsed;
            g_variant_lookup(props,"AddressType","&s",&type);
            if(g_strcmp0(type,"random") && jac_rfcomm_address(&parsed,mac,1)==0) {
                g_variant_lookup(props,"Alias","&s",&name);
                g_variant_lookup(props,"Paired","b",&paired);
                g_variant_lookup(props,"LegacyPairing","b",&legacy_pairing);
                BtDevice *d=g_new0(BtDevice,1);d->address=g_strdup(mac);d->path=g_strdup(path);d->paired=paired;d->legacy_pairing=legacy_pairing;
                d->label=g_strdup_printf("%s (%s)%s",name&&*name?name:mac,mac,paired?" — paired":"");
                g_ptr_array_add(results,d);
            }
        }
        g_clear_pointer(&props,g_variant_unref);g_variant_unref(interfaces);
    }
    g_variant_iter_free(it);g_ptr_array_sort(results,bt_device_compare);
 done:
    if(started){GVariant *stop=bt_adapter_call(bus,adapter,"StopDiscovery",NULL,NULL,NULL);g_clear_pointer(&stop,g_variant_unref);}
    g_clear_pointer(&objects,g_variant_unref);g_clear_pointer(&reply,g_variant_unref);g_free(adapter);
    if(bus){g_dbus_connection_close_sync(bus,NULL,NULL);g_object_unref(bus);}
    if(error){g_ptr_array_unref(results);g_task_return_error(task,error);}
    else g_task_return_pointer(task,results,(GDestroyNotify)g_ptr_array_unref);
}
static BtDevice *bt_selected(JacConfiguration *c) {
    guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->bt_devices));
    if(n==0 || n>c->bt_results->len)return NULL;
    BtDevice *d=g_ptr_array_index(c->bt_results,n-1);
    return g_ascii_strcasecmp(d->address,bt_address(c))?NULL:d;
}
/* BlueZ owns the bond database. Its ObjectManager cache follows property
 * changes, device removals and daemon restarts without doing synchronous
 * D-Bus work on the GTK thread. Use the same first powered adapter as Scan.
 */
static void bt_inventory_ready(GObject *source,GAsyncResult *result,gpointer data) {
    (void)source;BtInventory *request=data;
    GDBusObjectManager *manager=g_dbus_object_manager_client_new_for_bus_finish(result,NULL);
    JacConfiguration *c=request->owner;
    if(c) {
        c->bt_inventory_pending=NULL;
        c->bt_inventory=g_steal_pointer(&manager);
        c->bt_inventory_retry_at=g_get_monotonic_time()+2*G_USEC_PER_SEC;
        if(is_bt(c))update_connection(c);
    }
    g_clear_object(&manager);g_object_unref(request->cancel);g_free(request);
}
static void bt_inventory_start(JacConfiguration *c) {
    if(c->bt_inventory||c->bt_inventory_pending||g_get_monotonic_time()<c->bt_inventory_retry_at)return;
    BtInventory *request=g_new0(BtInventory,1);
    request->owner=c;request->cancel=g_cancellable_new();c->bt_inventory_pending=request;
    g_dbus_object_manager_client_new_for_bus(G_BUS_TYPE_SYSTEM,
        G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_DO_NOT_AUTO_START,"org.bluez","/",
        NULL,NULL,NULL,request->cancel,bt_inventory_ready,request);
}
static gboolean bt_cached_bool(GDBusInterface *interface,const char *name) {
    GVariant *v=g_dbus_proxy_get_cached_property(G_DBUS_PROXY(interface),name);
    gboolean yes=v&&g_variant_is_of_type(v,G_VARIANT_TYPE_BOOLEAN)&&g_variant_get_boolean(v);
    g_clear_pointer(&v,g_variant_unref);return yes;
}
static gboolean bt_cached_matches(GDBusInterface *interface,const char *name,const GVariantType *type,const char *value,gboolean ignore_case) {
    GVariant *v=g_dbus_proxy_get_cached_property(G_DBUS_PROXY(interface),name);
    gboolean matches=v&&g_variant_is_of_type(v,type)&&
        !(ignore_case?g_ascii_strcasecmp(g_variant_get_string(v,NULL),value):g_strcmp0(g_variant_get_string(v,NULL),value));
    g_clear_pointer(&v,g_variant_unref);return matches;
}
static gboolean bt_address_valid(JacConfiguration *c) {
    struct jac_rfcomm_addr addr;return jac_rfcomm_address(&addr,bt_address(c),1)==0;
}
static JacBtPairState bt_pair_state(JacConfiguration *c) {
    if(!bt_address_valid(c))return JAC_BT_PAIR_INVALID;
    if(!c->bt_inventory)return c->bt_inventory_pending?JAC_BT_PAIR_CHECKING:JAC_BT_PAIR_UNAVAILABLE;
    char *owner=g_dbus_object_manager_client_get_name_owner(G_DBUS_OBJECT_MANAGER_CLIENT(c->bt_inventory));
    if(!owner)return JAC_BT_PAIR_UNAVAILABLE;
    g_free(owner);
    GList *objects=g_dbus_object_manager_get_objects(c->bt_inventory);
    const char *adapter=NULL;
    for(GList *it=objects;it;it=it->next) {
        GDBusObject *obj=it->data;
        GDBusInterface *iface=g_dbus_object_get_interface(obj,"org.bluez.Adapter1");
        const char *path=g_dbus_object_get_object_path(obj);
        if(iface&&bt_cached_bool(iface,"Powered")&&(!adapter||g_strcmp0(path,adapter)<0))adapter=path;
        g_clear_object(&iface);
    }
    gboolean paired=FALSE;
    if(adapter)for(GList *it=objects;it&&!paired;it=it->next) {
        GDBusInterface *iface=g_dbus_object_get_interface(it->data,"org.bluez.Device1");
        if(iface) {
            paired=bt_cached_matches(iface,"Adapter",G_VARIANT_TYPE_OBJECT_PATH,adapter,FALSE)&&
                bt_cached_matches(iface,"Address",G_VARIANT_TYPE_STRING,bt_address(c),TRUE)&&
                !bt_cached_matches(iface,"AddressType",G_VARIANT_TYPE_STRING,"random",FALSE)&&bt_cached_bool(iface,"Paired");
            g_object_unref(iface);
        }
    }
    JacBtPairState state=jac_bt_pair_state(TRUE,TRUE,adapter!=NULL,paired);
    g_list_free_full(objects,g_object_unref);
    return state;
}
/* Scan results are only a directory of devices, never proof of pairing.
 * Keep their presentation in step with the current BlueZ device objects.
 */
static void bt_refresh_scan_labels(JacConfiguration *c) {
    if(!c->bt_inventory||c->bt_scan||c->bt_pair)return;
    const char *suffix=" — paired";
    for(guint i=0;i<c->bt_results->len;i++) {
        BtDevice *d=g_ptr_array_index(c->bt_results,i);
        GDBusInterface *iface=g_dbus_object_manager_get_interface(c->bt_inventory,d->path,"org.bluez.Device1");
        gboolean paired=iface&&bt_cached_bool(iface,"Paired");
        g_clear_object(&iface);
        if(paired==d->paired)continue;
        d->paired=paired;
        char *label=paired?g_strconcat(d->label,suffix,NULL):
            g_strndup(d->label,strlen(d->label)-(g_str_has_suffix(d->label,suffix)?strlen(suffix):0));
        g_free(d->label);d->label=label;
        const char *items[]={d->label,NULL};
        guint selected=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->bt_devices));
        c->refreshing=TRUE;
        gtk_string_list_splice(GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(c->bt_devices))),i+1,1,items);
        gtk_drop_down_set_selected(GTK_DROP_DOWN(c->bt_devices),selected);
        c->refreshing=FALSE;
    }
}
static void bt_pair_sensitivity(JacConfiguration *c) {
    BtDevice *d=bt_selected(c);
    gboolean idle=!c->bt_scan&&!c->bt_pair&&!c->connecting&&!c->retry&&is_bt(c)&&
        !(c->comm&&jac_comm_connected(c->comm));
    gtk_widget_set_sensitive(c->bt_pair_button,idle&&d&&c->bt_state==JAC_BT_PAIR_UNPAIRED);
    gtk_widget_set_sensitive(c->bt_scan_button,idle);
}
/* A temporary, application-scoped agent on the same private connection as
 * Device1.Pair. Never replace the desktop's default agent. All callbacks and
 * GTK operations run in the main context. */
#define BT_AGENT_PATH "/org/jac/PairingAgent"
static const char bt_agent_xml[] =
    "<node><interface name='org.bluez.Agent1'>"
    "<method name='Release'/><method name='Cancel'/>"
    "<method name='RequestPinCode'><arg type='o' direction='in'/><arg type='s' direction='out'/></method>"
    "<method name='RequestPasskey'><arg type='o' direction='in'/><arg type='u' direction='out'/></method>"
    "<method name='RequestConfirmation'><arg type='o' direction='in'/><arg type='u' direction='in'/></method>"
    "<method name='RequestAuthorization'><arg type='o' direction='in'/></method>"
    "</interface></node>";
/* The input field exists only for the lifetime of this pairing dialog.
 * Clear it on every reply, rejection or cancellation. Never put PINs or
 * passkey text in preferences, diagnostic messages or automatic retries.
 */
static void bt_prompt_finish(BtPair *p,const char *error,GVariant *reply) {
    GDBusMethodInvocation *inv=g_steal_pointer(&p->prompt);
    p->prompt_kind=JAC_BT_PROMPT_NONE;
    if(p->dialog) {
        gtk_editable_set_text(GTK_EDITABLE(p->pin_entry),"");
        gtk_widget_set_visible(p->pin_entry,FALSE);
        gtk_dialog_set_response_sensitive(GTK_DIALOG(p->dialog),GTK_RESPONSE_ACCEPT,FALSE);
    }
    if(!inv) {
        if(reply)g_variant_unref(g_variant_ref_sink(reply));
        return;
    }
    if(error)g_dbus_method_invocation_return_dbus_error(inv,error,"Pairing not confirmed");
    else g_dbus_method_invocation_return_value(inv,reply);
}
static void bt_prompt_clear(BtPair *p,const char *error) {
    bt_prompt_finish(p,error,NULL);
}
static gboolean bt_entry_valid(BtPair *p) {
    const char *text=gtk_editable_get_text(GTK_EDITABLE(p->pin_entry));
    uint32_t key;
    return p->prompt_kind==JAC_BT_PROMPT_PIN ? jac_bt_pin_valid(text) :
           p->prompt_kind==JAC_BT_PROMPT_PASSKEY && jac_bt_passkey_value(text,&key);
}
static void bt_pin_changed(GtkEditable *entry,gpointer data) {
    (void)entry;
    BtPair *p=data;
    if(p->dialog&&p->prompt&&(p->prompt_kind==JAC_BT_PROMPT_PIN||p->prompt_kind==JAC_BT_PROMPT_PASSKEY))
        gtk_dialog_set_response_sensitive(GTK_DIALOG(p->dialog),GTK_RESPONSE_ACCEPT,bt_entry_valid(p));
}
static void bt_dialog_response(GtkDialog *dialog,int response,gpointer data) {
    BtPair *p=data;
    if(response==GTK_RESPONSE_ACCEPT) {
        if(!p->prompt)return;
        GVariant *reply=NULL;
        if(p->prompt_kind==JAC_BT_PROMPT_PIN) {
            if(!bt_entry_valid(p))return;
            reply=g_variant_new("(s)",gtk_editable_get_text(GTK_EDITABLE(p->pin_entry)));
        } else if(p->prompt_kind==JAC_BT_PROMPT_PASSKEY) {
            uint32_t key;
            if(!jac_bt_passkey_value(gtk_editable_get_text(GTK_EDITABLE(p->pin_entry)),&key))return;
            reply=g_variant_new("(u)",(guint32)key);
        }
        bt_prompt_finish(p,NULL,reply);
        gtk_label_set_text(GTK_LABEL(p->message),"Waiting for pairing to complete…");
    } else {
        bt_prompt_clear(p,"org.bluez.Error.Rejected");
        g_cancellable_cancel(p->cancel);
        gtk_dialog_set_response_sensitive(dialog,GTK_RESPONSE_CANCEL,FALSE);
        gtk_label_set_text(GTK_LABEL(p->message),"Cancelling pairing…");
    }
}
static void bt_pin_activate(GtkEntry *entry,gpointer data) {
    (void)entry;
    BtPair *p=data;
    if(p->dialog&&p->prompt&&bt_entry_valid(p))
        gtk_dialog_response(GTK_DIALOG(p->dialog),GTK_RESPONSE_ACCEPT);
}
static void bt_agent_method(GDBusConnection *bus,const char *sender,const char *object,
        const char *interface,const char *method,GVariant *params,
        GDBusMethodInvocation *inv,gpointer data) {
    (void)bus;(void)object;(void)interface;BtPair *p=data;
    if(g_strcmp0(sender,p->bluez)) {
        g_dbus_method_invocation_return_dbus_error(inv,"org.bluez.Error.Rejected","Unexpected sender");return;
    }
    if(!strcmp(method,"Cancel")||!strcmp(method,"Release")) {
        bt_prompt_clear(p,"org.bluez.Error.Canceled");
        g_dbus_method_invocation_return_value(inv,NULL);return;
    }
    const char *device=NULL;guint32 passkey=0;
    JacBtPrompt kind=jac_bt_prompt(method);
    if(kind==JAC_BT_PROMPT_CONFIRM)g_variant_get(params,"(&ou)",&device,&passkey);
    else if(kind!=JAC_BT_PROMPT_NONE)g_variant_get(params,"(&o)",&device);
    if(!device||g_strcmp0(device,p->path)||!p->owner||!p->dialog||p->prompt||g_cancellable_is_cancelled(p->cancel)) {
        g_dbus_method_invocation_return_dbus_error(inv,"org.bluez.Error.Rejected","Unexpected pairing request");return;
    }
    p->prompt=inv; /* method invocation ownership is transferred to the handler */
    p->prompt_kind=kind;
    gboolean input=kind==JAC_BT_PROMPT_PIN||kind==JAC_BT_PROMPT_PASSKEY;
    char *text;
    switch(kind) {
    case JAC_BT_PROMPT_PIN:
        text=g_strdup_printf("Enter Bluetooth PIN for %s",p->device_label);break;
    case JAC_BT_PROMPT_PASSKEY:
        text=g_strdup_printf("Enter the six-digit passkey displayed by %s",p->device_label);break;
    case JAC_BT_PROMPT_CONFIRM:
        text=g_strdup_printf("Confirm that %s displays this passkey:\n\n%06u",p->device_label,passkey);break;
    default:
        text=g_strdup_printf("Allow pairing with %s? Only approve if you recognize it.",p->device_label);break;
    }
    gtk_label_set_text(GTK_LABEL(p->message),text);g_free(text);
    GtkDialog *dialog=GTK_DIALOG(p->dialog);
    GtkWidget *accept=gtk_dialog_get_widget_for_response(dialog,GTK_RESPONSE_ACCEPT);
    gtk_button_set_label(GTK_BUTTON(accept),input?"Pair":"Confirm");
    gtk_editable_set_text(GTK_EDITABLE(p->pin_entry),"");
    gtk_entry_set_placeholder_text(GTK_ENTRY(p->pin_entry),kind==JAC_BT_PROMPT_PASSKEY?"Passkey":"PIN");
    gtk_widget_set_visible(p->pin_entry,input);
    gtk_dialog_set_response_sensitive(dialog,GTK_RESPONSE_ACCEPT,!input);
    if(input)gtk_widget_grab_focus(p->pin_entry);
}
static const GDBusInterfaceVTable bt_agent_vtable={.method_call=bt_agent_method};
static void bt_pair_finished(GObject *,GAsyncResult *,gpointer);
static void bt_pair_complete(GTask *task,GError *error) {
    BtPair *p=g_task_get_task_data(task);
    bt_prompt_clear(p,"org.bluez.Error.Canceled");
    if(p->dialog){gtk_window_destroy(GTK_WINDOW(p->dialog));g_clear_object(&p->dialog);}
    if(p->bus) {
        if(p->agent_id)g_dbus_connection_unregister_object(p->bus,p->agent_id);
        /* Closing our private bus releases its agent and discovery session. */
        g_dbus_connection_close(p->bus,NULL,NULL,NULL);
        g_clear_object(&p->bus);
    }
    if(error)g_task_return_error(task,error);else g_task_return_boolean(task,TRUE);
    g_object_unref(task);
}
static void bt_pair_step(GTask *task);
static gboolean bt_pair_retry(gpointer data){bt_pair_step(data);return G_SOURCE_REMOVE;}
static void bt_pair_reply(GObject *source,GAsyncResult *result,gpointer data) {
    GTask *task=data;BtPair *p=g_task_get_task_data(task);GError *error=NULL;
    GVariant *r=g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),result,&error);
    if(p->stage==6) { /* CancelPairing cleanup; preserve original error. */
        g_clear_pointer(&r,g_variant_unref);g_clear_error(&error);
        bt_pair_complete(task,g_steal_pointer(&p->failure));return;
    }
    if(p->stage==4 && !r && !g_cancellable_is_cancelled(p->cancel) && g_get_monotonic_time()<p->deadline) {
        g_clear_error(&error);g_timeout_add(250,bt_pair_retry,task);return;
    }
    if(p->stage==5 && !r) {
        char *remote=error?g_dbus_error_get_remote_error(error):NULL;
        if(!g_strcmp0(remote,"org.bluez.Error.AlreadyExists"))g_clear_error(&error);
        g_free(remote);
        if(error&&(g_cancellable_is_cancelled(p->cancel)||g_error_matches(error,G_IO_ERROR,G_IO_ERROR_TIMED_OUT))) {
            p->failure=g_steal_pointer(&error);p->stage=6;
            g_dbus_connection_call(p->bus,"org.bluez",p->path,"org.bluez.Device1","CancelPairing",NULL,
                G_VARIANT_TYPE("()"),G_DBUS_CALL_FLAGS_NONE,5000,NULL,bt_pair_reply,task);return;
        }
    }
    if(error){g_clear_pointer(&r,g_variant_unref);bt_pair_complete(task,error);return;}
    if(p->stage==0) {
        const char *name;g_variant_get(r,"(&s)",&name);p->bluez=g_strdup(name);
        GDBusNodeInfo *info=g_dbus_node_info_new_for_xml(bt_agent_xml,&error);
        if(info){p->agent_id=g_dbus_connection_register_object(p->bus,BT_AGENT_PATH,info->interfaces[0],&bt_agent_vtable,p,NULL,&error);g_dbus_node_info_unref(info);}
    }
    if(p->stage==4 && r) { /* Device object exists again. */
        GVariant *value=NULL;g_variant_get(r,"(v)",&value);
        gboolean paired=g_variant_is_of_type(value,G_VARIANT_TYPE_BOOLEAN)&&g_variant_get_boolean(value);
        g_variant_unref(value);
        if(paired){g_variant_unref(r);bt_pair_complete(task,NULL);return;}
    }
    g_clear_pointer(&r,g_variant_unref);
    if(error){bt_pair_complete(task,error);return;}
    if(p->stage==5){bt_pair_complete(task,NULL);return;}
    p->stage++;if(p->stage==4)p->deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
    bt_pair_step(task);
}
static void bt_pair_step(GTask *task) {
    BtPair *p=g_task_get_task_data(task);GError *error=NULL;
    if(g_cancellable_set_error_if_cancelled(p->cancel,&error)){bt_pair_complete(task,error);return;}
    const char *dest="org.bluez",*path=p->adapter,*iface="org.bluez.Adapter1",*method=NULL;
    GVariant *args=NULL;const GVariantType *type=G_VARIANT_TYPE("()");int timeout=5000;
    switch(p->stage) {
    case 0:dest="org.freedesktop.DBus";path="/org/freedesktop/DBus";iface=dest;method="GetNameOwner";args=g_variant_new("(s)","org.bluez");type=G_VARIANT_TYPE("(s)");break;
    case 1:path="/org/bluez";iface="org.bluez.AgentManager1";method="RegisterAgent";args=g_variant_new("(os)",BT_AGENT_PATH,jac_bt_agent_capability(p->legacy_pairing));break;
    case 2:{GVariantBuilder f;g_variant_builder_init(&f,G_VARIANT_TYPE_VARDICT);g_variant_builder_add(&f,"{sv}","Transport",g_variant_new_string("bredr"));method="SetDiscoveryFilter";args=g_variant_new("(a{sv})",&f);break;}
    case 3:method="StartDiscovery";break;
    case 4:path=p->path;iface="org.freedesktop.DBus.Properties";method="Get";args=g_variant_new("(ss)","org.bluez.Device1","Paired");type=G_VARIANT_TYPE("(v)");break;
    case 5:path=p->path;iface="org.bluez.Device1";method="Pair";timeout=120000;break;
    default:g_assert_not_reached();
    }
    g_dbus_connection_call(p->bus,dest,path,iface,method,args,type,G_DBUS_CALL_FLAGS_NONE,timeout,p->cancel,bt_pair_reply,task);
}
static void bt_pair_bus_ready(GObject *source,GAsyncResult *result,gpointer data) {
    (void)source;GTask *task=data;BtPair *p=g_task_get_task_data(task);GError *error=NULL;
    p->bus=g_dbus_connection_new_for_address_finish(result,&error);
    if(!p->bus){bt_pair_complete(task,error);return;}
    g_dbus_connection_set_exit_on_close(p->bus,FALSE);bt_pair_step(task);
}
static void bt_pair_start(GTask *task) {
    BtPair *p=g_task_get_task_data(task);GError *error=NULL;
    char *address=g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM,p->cancel,&error);
    if(!address){bt_pair_complete(task,error);return;}
    g_dbus_connection_new_for_address(address,G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT|G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,
        NULL,p->cancel,bt_pair_bus_ready,task);g_free(address);
}
static void bt_error(JacConfiguration *c,const char *fallback,GError *error) {
    const char *message=fallback;
    char *remote=error?g_dbus_error_get_remote_error(error):NULL;
    if(remote&&g_str_has_suffix(remote,"UnknownObject"))message="Device no longer available — scan again";
    else if(remote&&g_str_has_suffix(remote,"AuthenticationTimeout"))message="Authentication timed out";
    else if(remote&&g_str_has_suffix(remote,"AuthenticationRejected"))message="Authentication rejected";
    else if(error&&g_error_matches(error,G_IO_ERROR,G_IO_ERROR_CANCELLED))message="Pairing cancelled";
    else if(error&&g_error_matches(error,G_IO_ERROR,G_IO_ERROR_TIMED_OUT))message="Bluetooth request timed out";
    gtk_label_set_text(GTK_LABEL(c->bt_scan_status),message);
    if(error&&c->diagnostics)jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,error->message);
    g_free(remote);
}
static void bt_pair_finished(GObject *source,GAsyncResult *result,gpointer data) {
    (void)source;BtPair *pair=data;GError *error=NULL;
    gboolean ok=g_task_propagate_boolean(G_TASK(result),&error);
    JacConfiguration *c=pair->owner;
    if(c) {
        c->bt_pair=NULL;
        if(ok) {
            for(guint i=0;i<c->bt_results->len;i++) {
                BtDevice *d=g_ptr_array_index(c->bt_results,i);
                if(!g_strcmp0(d->path,pair->path)&&!d->paired) {
                    d->paired=TRUE;
                    char *label=g_strconcat(d->label," — paired",NULL);
                    g_free(d->label);d->label=label;
                    const char *items[]={d->label,NULL};
                    guint selected=gtk_drop_down_get_selected(GTK_DROP_DOWN(c->bt_devices));
                    c->refreshing=TRUE;
                    gtk_string_list_splice(GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(c->bt_devices))),i+1,1,items);
                    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->bt_devices),selected);
                    c->refreshing=FALSE;
                }
            }
            gtk_label_set_text(GTK_LABEL(c->bt_scan_status),"Paired — ready to connect");
        } else {
            bt_error(c,"Pairing failed — see Diagnostics",error);
            /* Drop an expired selection, leaving manual address entry intact. */
            if(pair->stage==4 && !g_cancellable_is_cancelled(pair->cancel)) {
                for(guint i=0;i<c->bt_results->len;i++) {
                    BtDevice *d=g_ptr_array_index(c->bt_results,i);
                    if(!g_strcmp0(d->path,pair->path)) {
                        c->refreshing=TRUE;
                        gtk_drop_down_set_selected(GTK_DROP_DOWN(c->bt_devices),0);
                        gtk_string_list_splice(GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(c->bt_devices))),i+1,1,NULL);
                        g_ptr_array_remove_index(c->bt_results,i);c->refreshing=FALSE;break;
                    }
                }
            }
        }
        update_connection(c);
    }
    g_clear_error(&error);g_object_unref(pair->cancel);g_free(pair->path);g_free(pair->adapter);g_free(pair->bluez);g_free(pair->device_label);g_free(pair);
}
static void bt_pair_clicked(GtkButton *button,gpointer data) {
    (void)button;JacConfiguration *c=data;BtDevice *d=bt_selected(c);
    if(!d||bt_pair_state(c)!=JAC_BT_PAIR_UNPAIRED||c->bt_pair||c->bt_scan||!is_bt(c)||c->connecting||c->retry||
       !c->comm||jac_comm_connected(c->comm))return;
    BtPair *pair=g_new0(BtPair,1);pair->owner=c;pair->path=g_strdup(d->path);
    pair->adapter=g_path_get_dirname(pair->path);
    pair->device_label=g_strdup(d->label);pair->legacy_pairing=d->legacy_pairing;
    pair->cancel=g_cancellable_new();c->bt_pair=pair;
    GtkRoot *root=gtk_widget_get_root(c->page);
    pair->dialog=gtk_dialog_new_with_buttons("Bluetooth pairing",GTK_IS_WINDOW(root)?GTK_WINDOW(root):NULL,
        GTK_DIALOG_MODAL,"Cancel / Reject",GTK_RESPONSE_CANCEL,"Confirm",GTK_RESPONSE_ACCEPT,NULL);
    g_object_ref_sink(pair->dialog);
    pair->message=gtk_label_new("Finding the selected device and starting pairing…");
    gtk_label_set_wrap(GTK_LABEL(pair->message),TRUE);
    gtk_widget_set_margin_top(pair->message,20);gtk_widget_set_margin_bottom(pair->message,20);
    gtk_widget_set_margin_start(pair->message,20);gtk_widget_set_margin_end(pair->message,20);
    GtkWidget *content=gtk_dialog_get_content_area(GTK_DIALOG(pair->dialog));
    gtk_box_append(GTK_BOX(content),pair->message);
    pair->pin_entry=gtk_entry_new();
    gtk_entry_set_visibility(GTK_ENTRY(pair->pin_entry),TRUE);
    gtk_entry_set_max_length(GTK_ENTRY(pair->pin_entry),64);
    gtk_editable_set_enable_undo(GTK_EDITABLE(pair->pin_entry),FALSE);
    gtk_widget_set_margin_start(pair->pin_entry,20);gtk_widget_set_margin_end(pair->pin_entry,20);
    gtk_widget_set_margin_bottom(pair->pin_entry,20);
    gtk_box_append(GTK_BOX(content),pair->pin_entry);
    gtk_widget_set_visible(pair->pin_entry,FALSE);
    g_signal_connect(pair->pin_entry,"changed",G_CALLBACK(bt_pin_changed),pair);
    g_signal_connect(pair->pin_entry,"activate",G_CALLBACK(bt_pin_activate),pair);
    gtk_dialog_set_response_sensitive(GTK_DIALOG(pair->dialog),GTK_RESPONSE_ACCEPT,FALSE);
    g_signal_connect(pair->dialog,"response",G_CALLBACK(bt_dialog_response),pair);
    gtk_window_set_deletable(GTK_WINDOW(pair->dialog),FALSE);
    gtk_window_present(GTK_WINDOW(pair->dialog));
    gtk_label_set_text(GTK_LABEL(c->bt_scan_status),"Pairing — respond to the Bluetooth authentication prompt");
    update_connection(c);
    GTask *task=g_task_new(NULL,pair->cancel,bt_pair_finished,pair);
    g_task_set_task_data(task,pair,NULL);
    g_task_set_check_cancellable(task,FALSE);bt_pair_start(task);
}
static void bt_device_selected(GObject *obj,GParamSpec *spec,gpointer data) {
    (void)spec;JacConfiguration *c=data;
    if(c->refreshing || c->connecting || c->retry || !is_bt(c) ||
       (c->comm && jac_comm_connected(c->comm)))return;
    guint n=gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
    if(n>0 && n<=c->bt_results->len) {
        BtDevice *d=g_ptr_array_index(c->bt_results,n-1);
        c->refreshing=TRUE;
        gtk_editable_set_text(GTK_EDITABLE(c->bt_address),d->address);
        c->refreshing=FALSE;
        save(c);
    }
    if(c->comm)update_connection(c);
}
static void bt_scan_finished(GObject *source,GAsyncResult *result,gpointer data) {
    (void)source;BtScan *scan=data;GError *error=NULL;
    GPtrArray *results=g_task_propagate_pointer(G_TASK(result),&error);
    JacConfiguration *c=scan->owner;
    if(c) {
        c->bt_scan=NULL;gtk_widget_set_sensitive(c->bt_scan_button,TRUE);
        if(results) {
            g_ptr_array_unref(c->bt_results);c->bt_results=results;results=NULL;
            GtkStringList *list=gtk_string_list_new(NULL);
            gtk_string_list_append(list,"Select a Bluetooth device");
            for(guint i=0;i<c->bt_results->len;i++) {
                BtDevice *d=g_ptr_array_index(c->bt_results,i);gtk_string_list_append(list,d->label);
            }
            c->refreshing=TRUE;
            gtk_drop_down_set_model(GTK_DROP_DOWN(c->bt_devices),G_LIST_MODEL(list));
            guint selected=0;
            for(guint i=0;i<c->bt_results->len;i++) {
                BtDevice *d=g_ptr_array_index(c->bt_results,i);
                if(!g_ascii_strcasecmp(d->address,bt_address(c))){selected=i+1;break;}
            }
            gtk_drop_down_set_selected(GTK_DROP_DOWN(c->bt_devices),selected);
            c->refreshing=FALSE;g_object_unref(list);
            char *message=g_strdup_printf("%u known/discovered device(s)",c->bt_results->len);
            gtk_label_set_text(GTK_LABEL(c->bt_scan_status),message);g_free(message);
        } else bt_error(c,"Bluetooth scan failed — see Diagnostics",error);
        if(c->comm)update_connection(c);
    }
    g_clear_pointer(&results,g_ptr_array_unref);g_clear_error(&error);
    g_object_unref(scan->cancel);g_free(scan);
}
static void bt_scan_clicked(GtkButton *button,gpointer data) {
    (void)button;JacConfiguration *c=data;
    if(c->bt_scan || c->bt_pair || !is_bt(c) || c->connecting || c->retry ||
       (c->comm && jac_comm_connected(c->comm)))return;
    BtScan *scan=g_new0(BtScan,1);scan->owner=c;scan->cancel=g_cancellable_new();c->bt_scan=scan;
    bt_pair_sensitivity(c);
    gtk_label_set_text(GTK_LABEL(c->bt_scan_status),"Scanning for Bluetooth Classic devices (10 seconds)…");
    GTask *task=g_task_new(NULL,scan->cancel,bt_scan_finished,scan);
    g_task_run_in_thread(task,bt_scan_worker);g_object_unref(task);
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
static void logging_toggled(GtkCheckButton *b,gpointer data) {
    JacConfiguration *c=data;
    c->log_communications=gtk_check_button_get_active(b);
    save(c);
}
static void ignore_errors_toggled(GtkCheckButton *b,gpointer data) {
    JacConfiguration *c=data;
    c->ignore_errors=gtk_check_button_get_active(b);
    save(c);
}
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
    if(c->comm&&is_bt(c)) {
        bt_inventory_start(c);
        if(c->bt_state!=bt_pair_state(c))update_connection(c);
        bt_refresh_scan_labels(c);
    }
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
            label=g_strdup_printf("%s — %s",real?real:path,base);g_free(base);free(real);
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
static void led_color(cairo_t *cr, unsigned rgb) {
    cairo_set_source_rgb(cr, ((rgb>>16)&255)/255.0, ((rgb>>8)&255)/255.0, (rgb&255)/255.0);
}
static void draw_led(GtkDrawingArea *area,cairo_t *cr,int w,int h,gpointer data) {
    (void)area;JacConfiguration *c=data;
    cairo_arc(cr,w/2.0,h/2.0,9,0,2*G_PI);
    if(jac_comm_connected(c->comm) && !c->serial_session.active) led_color(cr,0x16883e);
    else if(c->connecting || c->retry || c->serial_session.active) led_color(cr,0xd18b00);
    else led_color(cr,0xc92e35);
    cairo_fill(cr);
}
static void draw_activity(GtkDrawingArea *area,cairo_t *cr,int w,int h,gpointer data) {
    JacConfiguration *c=data;
    gboolean tx=GTK_WIDGET(area)==c->tx_led;
    gboolean lit=tx?c->tx_lit:c->rx_lit;
    cairo_arc(cr,w/2.0,h/2.0,6,0,2*G_PI);
    led_color(cr,lit?(tx?0xe19b00:0x1786d5):0xc1c3c6);
    cairo_fill(cr);
}
/* Use the native theme's text color for the labels, including dark themes. */
static void add_led(GtkWidget *group, GtkWidget *led, const char *text) {
    GtkWidget *column=gtk_box_new(GTK_ORIENTATION_VERTICAL,0);
    gtk_widget_set_valign(column,GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(column),led);
    GtkWidget *label=gtk_label_new(text);
    gtk_widget_add_css_class(label,"caption");
    gtk_box_append(GTK_BOX(column),label);
    gtk_box_append(GTK_BOX(group),column);
}
static void update_activity(JacConfiguration *c) {
    gboolean tx=jac_comm_tx_active(c->comm), rx=jac_comm_rx_active(c->comm);
    if(tx!=c->tx_lit){c->tx_lit=tx;gtk_widget_queue_draw(c->tx_led);}
    if(rx!=c->rx_lit){c->rx_lit=rx;gtk_widget_queue_draw(c->rx_led);}
}
/* Separate factories: the closed button can shrink to an ellipsis, but the
 * popup keeps full device names. Do not truncate the model or saved values. */
static void choice_setup(GtkSignalListItemFactory *factory,GtkListItem *item,gpointer data) {
    (void)factory;
    GtkWidget *label=gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(label),0.0);
    if(GPOINTER_TO_INT(data)) {
        gtk_label_set_ellipsize(GTK_LABEL(label),PANGO_ELLIPSIZE_END);
        gtk_label_set_width_chars(GTK_LABEL(label),1);
        gtk_widget_set_hexpand(label,TRUE);
    }
    gtk_list_item_set_child(item,label);
}
static void choice_bind(GtkSignalListItemFactory *factory,GtkListItem *item,gpointer data) {
    (void)factory;(void)data;
    GtkStringObject *value=GTK_STRING_OBJECT(gtk_list_item_get_item(item));
    GtkWidget *label=gtk_list_item_get_child(item);
    const char *text=value?gtk_string_object_get_string(value):"";
    gtk_label_set_text(GTK_LABEL(label),text);
    gtk_widget_set_tooltip_text(label,text);
}
static void shrink_dropdown(GtkWidget *widget) {
    for(int closed=0;closed<=1;closed++) {
        GtkListItemFactory *factory=gtk_signal_list_item_factory_new();
        g_signal_connect(factory,"setup",G_CALLBACK(choice_setup),GINT_TO_POINTER(closed));
        g_signal_connect(factory,"bind",G_CALLBACK(choice_bind),NULL);
        if(closed)gtk_drop_down_set_factory(GTK_DROP_DOWN(widget),factory);
        else gtk_drop_down_set_list_factory(GTK_DROP_DOWN(widget),factory);
        g_object_unref(factory);
    }
}
static void shrink_entry(GtkWidget *widget) {
    gtk_editable_set_width_chars(GTK_EDITABLE(widget),1);
}
static GtkWidget *wrap_check(const char *text) {
    GtkWidget *button=gtk_check_button_new();
    GtkWidget *label=gtk_label_new(text);
    gtk_label_set_wrap(GTK_LABEL(label),TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(label),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(label),0.0);
    gtk_check_button_set_child(GTK_CHECK_BUTTON(button),label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button),GTK_ACCESSIBLE_PROPERTY_LABEL,text,-1);
    return button;
}
static void attach(GtkGrid *grid,int row,const char *name,GtkWidget *w) {
    GtkWidget *label=gtk_label_new(name);gtk_widget_set_halign(label,GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(label),TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(label),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(label),0.0);
    gtk_grid_attach(grid,label,0,row,1,1);gtk_widget_set_hexpand(w,TRUE);gtk_grid_attach(grid,w,1,row,1,1);
}
static void theme_changed(GObject *object,GParamSpec *spec,gpointer data)
{
    (void)spec;
    JacConfiguration *c=data;
    JacTheme theme=(JacTheme)gtk_drop_down_get_selected(GTK_DROP_DOWN(object));
    if (c->application) jac_application_set_theme(c->application,theme);
    if (!c->refreshing) save(c);
}
JacConfiguration *jac_configuration_new(void) {
    JacConfiguration *c=g_new0(JacConfiguration,1);c->refreshing=TRUE;c->bt_fd=-1;
#ifdef JAC_DEVELOPER_TOOLS
    c->filename=g_build_filename(g_get_user_config_dir(),"jac-dev","config.json",NULL);
#else
    c->filename=g_build_filename(g_get_user_config_dir(),"jac","config.json",NULL);
#endif
    char *raw=NULL; cJSON *o=NULL;
    if(g_file_get_contents(c->filename,&raw,NULL,NULL)) {o=cJSON_Parse(raw);g_free(raw);}
    c->log_communications=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"log_communications"));
    c->ignore_errors=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"ignore_errors"));
    c->compact_toolbar=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"compact_toolbar"));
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
    gtk_scrollable_set_hscroll_policy(GTK_SCROLLABLE(viewport),GTK_SCROLL_MINIMUM);
    gtk_scrollable_set_vscroll_policy(GTK_SCROLLABLE(viewport),GTK_SCROLL_MINIMUM);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,12);
    gtk_viewport_set_child(GTK_VIEWPORT(viewport),box);
    gtk_scrolled_window_set_child(scroll,viewport);
    gtk_widget_set_hexpand(c->page,TRUE);
    gtk_widget_set_vexpand(c->page,TRUE);
    gtk_widget_set_margin_start(box,16);gtk_widget_set_margin_end(box,16);gtk_widget_set_margin_top(box,16);gtk_widget_set_margin_bottom(box,16);
    GtkWidget *appearance_row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,12);
    GtkWidget *appearance=gtk_label_new("Appearance");
    gtk_widget_set_halign(appearance,GTK_ALIGN_START);
    gtk_widget_add_css_class(appearance,"title-2");
    gtk_widget_set_hexpand(appearance,TRUE);
    gtk_box_append(GTK_BOX(appearance_row),appearance);
    GtkWidget *version=gtk_label_new(JAC_RELEASE_VERSION);
    gtk_widget_set_halign(version,GTK_ALIGN_END);
    gtk_widget_set_valign(version,GTK_ALIGN_CENTER);
    gtk_label_set_selectable(GTK_LABEL(version),TRUE);
    gtk_box_append(GTK_BOX(appearance_row),version);
    gtk_box_append(GTK_BOX(box),appearance_row);
    GtkWidget *appearance_grid=gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(appearance_grid),16);
    gtk_box_append(GTK_BOX(box),appearance_grid);
    const char *themes[]={jac_theme_name(JAC_THEME_NORMAL),jac_theme_name(JAC_THEME_DARK),
        jac_theme_name(JAC_THEME_CONTRAST),NULL};
    c->app_theme=gtk_drop_down_new_from_strings(themes);
    shrink_dropdown(c->app_theme);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->app_theme),jac_theme_parse(field(o,"application_theme")));
    attach(GTK_GRID(appearance_grid),0,"Application theme",c->app_theme);
    g_signal_connect(c->app_theme,"notify::selected",G_CALLBACK(theme_changed),c);
    GtkWidget *heading=gtk_label_new("Communications");gtk_widget_set_halign(heading,GTK_ALIGN_START);gtk_widget_add_css_class(heading,"title-2");gtk_box_append(GTK_BOX(box),heading);
    GtkWidget *grid=gtk_grid_new();c->grid=grid;gtk_grid_set_row_spacing(GTK_GRID(grid),8);gtk_grid_set_column_spacing(GTK_GRID(grid),16);gtk_box_append(GTK_BOX(box),grid);
    const char *types[]={"USB Serial","TCP/IP","Bluetooth",NULL};
    c->transport=gtk_drop_down_new_from_strings(types);shrink_dropdown(c->transport);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->transport),!g_strcmp0(field(o,"transport"),"TCP/IP")?1:!g_strcmp0(field(o,"transport"),"Bluetooth")?2:0);
    attach(GTK_GRID(grid),0,"Connection type",c->transport);
    c->devices=gtk_string_list_new(NULL);c->device=gtk_drop_down_new(G_LIST_MODEL(g_object_ref(c->devices)),NULL);shrink_dropdown(c->device);
    GtkWidget *devrow=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);gtk_widget_set_hexpand(c->device,TRUE);gtk_box_append(GTK_BOX(devrow),c->device);
    GtkWidget *button=gtk_button_new_from_icon_name("view-refresh-symbolic");gtk_widget_set_tooltip_text(button,"Refresh serial devices");gtk_box_append(GTK_BOX(devrow),button);g_signal_connect(button,"clicked",G_CALLBACK(refresh_clicked),c);
    GtkWidget *devbox=gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
    gtk_box_append(GTK_BOX(devbox),devrow);
    c->custom_entry=gtk_entry_new();shrink_entry(c->custom_entry);
    gtk_entry_set_placeholder_text(GTK_ENTRY(c->custom_entry),"/tmp/jac-console or /dev/rfcomm0");
    gtk_widget_set_tooltip_text(c->custom_entry,"Absolute path to a serial device; saved as entered");
    if(c->custom && c->selected)gtk_editable_set_text(GTK_EDITABLE(c->custom_entry),c->selected);
    gtk_widget_set_visible(c->custom_entry,c->custom);
    gtk_box_append(GTK_BOX(devbox),c->custom_entry);
    g_signal_connect(c->custom_entry,"changed",G_CALLBACK(custom_changed),c);
    attach(GTK_GRID(grid),1,"Serial device",devbox);
    const char *labels[]={"Baud rate","Data bits","Parity","Stop bits","Flow control"};
    for(guint i=0;i<G_N_ELEMENTS(keys);i++) {
        c->settings[i]=gtk_drop_down_new_from_strings(options[i]);shrink_dropdown(c->settings[i]);guint n=defaults[i];const char *v=field(o,keys[i]);
        for(guint j=0;options[i][j];j++) if(v && !strcmp(v,options[i][j])) {n=j;break;}
        gtk_drop_down_set_selected(GTK_DROP_DOWN(c->settings[i]),n);attach(GTK_GRID(grid),i+2,labels[i],c->settings[i]);
        g_signal_connect(c->settings[i],"notify::selected",G_CALLBACK(changed),c);
    }
    c->tcp_host=gtk_entry_new();shrink_entry(c->tcp_host);gtk_entry_set_placeholder_text(GTK_ENTRY(c->tcp_host),"Hostname or IPv4 address");
    gtk_editable_set_text(GTK_EDITABLE(c->tcp_host),field(o,"tcp_host")?field(o,"tcp_host"):"localhost");
    attach(GTK_GRID(grid),7,"Host",c->tcp_host);
    c->tcp_port=gtk_spin_button_new_with_range(1,65535,1);shrink_entry(c->tcp_port);
    cJSON *port=cJSON_GetObjectItemCaseSensitive(o,"tcp_port");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->tcp_port),cJSON_IsNumber(port)&&port->valueint>=1&&port->valueint<=65535?port->valueint:50000);
    attach(GTK_GRID(grid),8,"Port",c->tcp_port);
    c->bt_address=gtk_entry_new();shrink_entry(c->bt_address);gtk_entry_set_placeholder_text(GTK_ENTRY(c->bt_address),"AA:BB:CC:DD:EE:FF");
    gtk_editable_set_text(GTK_EDITABLE(c->bt_address),field(o,"bt_address")?field(o,"bt_address"):"");
    attach(GTK_GRID(grid),9,"Bluetooth address",c->bt_address);
    c->bt_channel=gtk_spin_button_new_with_range(0,30,1);shrink_entry(c->bt_channel);
    cJSON *channel=cJSON_GetObjectItemCaseSensitive(o,"bt_channel");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->bt_channel),cJSON_IsNumber(channel)&&channel->valueint>=0&&channel->valueint<=30?channel->valueint:0);
    attach(GTK_GRID(grid),10,"RFCOMM channel (0 = Auto)",c->bt_channel);
    c->bt_results=g_ptr_array_new_with_free_func(bt_device_free);
    const char *bt_choices[]={"Select a Bluetooth device",NULL};
    c->bt_devices=gtk_drop_down_new_from_strings(bt_choices);shrink_dropdown(c->bt_devices);
    GtkWidget *bt_row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
    gtk_widget_set_hexpand(c->bt_devices,TRUE);
    gtk_box_append(GTK_BOX(bt_row),c->bt_devices);
    c->bt_scan_button=gtk_button_new_with_label("Scan");
    gtk_box_append(GTK_BOX(bt_row),c->bt_scan_button);
    c->bt_pair_button=gtk_button_new_with_label("Pair");
    gtk_widget_set_sensitive(c->bt_pair_button,FALSE);
    gtk_box_append(GTK_BOX(bt_row),c->bt_pair_button);
    g_signal_connect(c->bt_pair_button,"clicked",G_CALLBACK(bt_pair_clicked),c);
    attach(GTK_GRID(grid),11,"Bluetooth devices",bt_row);
    c->bt_scan_status=gtk_label_new("Scan for known and nearby devices");
    gtk_label_set_wrap(GTK_LABEL(c->bt_scan_status),TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(c->bt_scan_status),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(c->bt_scan_status),0.0);
    gtk_label_set_max_width_chars(GTK_LABEL(c->bt_scan_status),55);
    attach(GTK_GRID(grid),12,"Discovery",c->bt_scan_status);
    g_signal_connect(c->bt_devices,"notify::selected",G_CALLBACK(bt_device_selected),c);
    g_signal_connect(c->bt_scan_button,"clicked",G_CALLBACK(bt_scan_clicked),c);
    g_signal_connect(c->bt_address,"changed",G_CALLBACK(tcp_changed),c);
    g_signal_connect(c->bt_channel,"value-changed",G_CALLBACK(tcp_changed),c);
    const char *json_modes[]={"Verbose","Compact",NULL};
    c->json_mode=gtk_drop_down_new_from_strings(json_modes);shrink_dropdown(c->json_mode);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(c->json_mode),!g_strcmp0(field(o,"json_mode"),"Verbose")?0:1);
    gtk_widget_set_tooltip_text(c->json_mode,"Match the JSON representation compiled into the client");
    attach(GTK_GRID(grid),13,"JSON mode",c->json_mode);
    g_signal_connect(c->json_mode,"notify::selected",G_CALLBACK(changed),c);
    transport_visibility(c);
    g_signal_connect(c->transport,"notify::selected",G_CALLBACK(changed),c);
    g_signal_connect(c->tcp_host,"changed",G_CALLBACK(tcp_changed),c);
    g_signal_connect(c->tcp_port,"value-changed",G_CALLBACK(tcp_changed),c);
    c->autoconnect=wrap_check("Connect automatically at startup");c->reconnect=wrap_check("Reconnect automatically after device loss");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->autoconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_connect")));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c->reconnect),cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"auto_reconnect")));cJSON_Delete(o);
    gtk_box_append(GTK_BOX(box),c->autoconnect);gtk_box_append(GTK_BOX(box),c->reconnect);
    g_signal_connect(c->autoconnect,"toggled",G_CALLBACK(toggled),c);g_signal_connect(c->reconnect,"toggled",G_CALLBACK(toggled),c);
    gtk_box_append(GTK_BOX(box),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);gtk_box_append(GTK_BOX(box),row);
    c->status=gtk_label_new("Disconnected");gtk_label_set_wrap(GTK_LABEL(c->status),TRUE);gtk_label_set_wrap_mode(GTK_LABEL(c->status),PANGO_WRAP_WORD_CHAR);gtk_widget_set_hexpand(c->status,TRUE);gtk_widget_set_halign(c->status,GTK_ALIGN_START);gtk_box_append(GTK_BOX(row),c->status);
    GtkWidget *connect=gtk_button_new_with_label("Connect");c->connect=connect;gtk_widget_set_sensitive(connect,FALSE);gtk_box_append(GTK_BOX(row),connect);
    c->led=gtk_drawing_area_new();gtk_widget_set_size_request(c->led,20,20);gtk_widget_set_valign(c->led,GTK_ALIGN_CENTER);gtk_widget_set_tooltip_text(c->led,"Disconnected");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(c->led),draw_led,c,NULL);
    c->led_group=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,4);
    add_led(c->led_group,c->led,"C");
    c->tx_led=gtk_drawing_area_new();c->rx_led=gtk_drawing_area_new();
    GtkWidget *activity_leds[]={c->tx_led,c->rx_led};
    const char *tips[]={"TX — console transmits data","RX — console receives data"};
    for(guint i=0;i<G_N_ELEMENTS(activity_leds);i++) {
        GtkWidget *led=activity_leds[i];
        gtk_widget_set_size_request(led,16,20);
        gtk_widget_set_valign(led,GTK_ALIGN_CENTER);
        gtk_widget_set_tooltip_text(led,tips[i]);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(led),draw_activity,c,NULL);
        add_led(c->led_group,led,i==0?"TX":"RX");
    }
    refresh(c);g_signal_connect(c->device,"notify::selected",G_CALLBACK(changed),c);
    c->refresh_timer=g_timeout_add(250,refresh,c);c->refreshing=FALSE;
    return c;
}
gboolean jac_configuration_compact_toolbar(JacConfiguration *c) { return c->compact_toolbar; }
void jac_configuration_set_compact_toolbar(JacConfiguration *c, gboolean compact) {
    if (c->compact_toolbar == compact) return;
    c->compact_toolbar = compact;
    save(c);
}
GtkWidget *jac_configuration_page(JacConfiguration *c){return c->page;}
GtkWidget *jac_configuration_led(JacConfiguration *c){return c->led_group;}
void jac_configuration_free(JacConfiguration *c){if(!c)return;if(c->bt_inventory_pending){c->bt_inventory_pending->owner=NULL;g_cancellable_cancel(c->bt_inventory_pending->cancel);}g_clear_object(&c->bt_inventory);if(c->bt_pair){c->bt_pair->owner=NULL;if(c->bt_pair->dialog){gtk_window_destroy(GTK_WINDOW(c->bt_pair->dialog));g_clear_object(&c->bt_pair->dialog);}g_cancellable_cancel(c->bt_pair->cancel);}if(c->bt_scan){c->bt_scan->owner=NULL;g_cancellable_cancel(c->bt_scan->cancel);}g_ptr_array_unref(c->bt_results);cancel_attempt(c);if(c->comm_timer)g_source_remove(c->comm_timer);jac_comm_free(c->comm);if(c->geometry_timer)g_source_remove(c->geometry_timer);g_source_remove(c->refresh_timer);g_object_unref(c->devices);g_ptr_array_unref(c->paths);g_hash_table_unref(c->pending_devices);g_free(c->selected);g_free(c->filename);g_free(c);}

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
/* Keep protocol dispatch and diagnostics in verbose JSON in either mode. */
static gboolean compact_mode(JacConfiguration *c) {
    return gtk_drop_down_get_selected(GTK_DROP_DOWN(c->json_mode))==1;
}
static gboolean send_wire(JacConfiguration *c,const char *line,gboolean connect) {
    const char *error=NULL;
    char *encoded=compact_mode(c)?jac_translate_json(line,true,&error):NULL;
    if(compact_mode(c)&&!encoded) {
        jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,error?error:"Cannot encode compact JSON");
        return FALSE;
    }
    const char *wire=encoded?encoded:line;
    gboolean ok=connect?jac_comm_send_connect_line(c->comm,wire):jac_comm_send(c->comm,wire);
    cJSON_free(encoded);
    return ok;
}
/* Queue and flush the last notification before enabling local testing or closing.
 * A blocked or lost device must not prevent the operator from disconnecting. */
static void send_notification(JacConfiguration *c, const char *line) {
    if (!send_wire(c,line,FALSE)) {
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
    if(c->bt_pair)g_cancellable_cancel(c->bt_pair->cancel);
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
    if(is_bt(c))return jac_bt_connect_allowed(c->bt_state);
    if(c->custom)return custom_available(c->selected);
    return c->selected && *c->selected && !c->missing &&
        g_ptr_array_find_with_equal_func(c->paths,c->selected,g_str_equal,NULL) &&
        g_file_test(c->selected,G_FILE_TEST_EXISTS);
}
static void update_connection(JacConfiguration *c) {
    if(is_bt(c)) {
        bt_inventory_start(c);
        JacBtPairState previous=c->bt_state;
        c->bt_state=bt_pair_state(c);
        if(previous==JAC_BT_PAIR_PAIRED&&c->bt_state==JAC_BT_PAIR_UNPAIRED&&!c->bt_scan&&!c->bt_pair)
            gtk_label_set_text(GTK_LABEL(c->bt_scan_status),"Not paired — select device and Pair");
        /* A forgotten/unpaired device must not cause repeated failed
         * connections. Temporary adapter/BlueZ loss can still recover. */
        if(c->bt_state==JAC_BT_PAIR_UNPAIRED&&!jac_comm_connected(c->comm)) {
            c->retry=FALSE;
            if(c->connecting)cancel_attempt(c);
        }
    }
    gboolean live=jac_comm_connected(c->comm)&&!c->serial_session.active,
             busy=c->connecting||c->retry||c->serial_session.active;
    const char *state=live?"Connected":c->serial_session.active?"Waiting for DATETIME":busy?"Connecting / waiting for connection":"Disconnected";
    if(is_bt(c)&&!live&&!c->serial_session.active&&!c->connecting) {
        if(c->bt_state==JAC_BT_PAIR_CHECKING)state="Checking Bluetooth pairing";
        else if(c->bt_state==JAC_BT_PAIR_UNAVAILABLE)state="Bluetooth adapter unavailable";
        else if(c->bt_state==JAC_BT_PAIR_UNPAIRED)state="Pair Bluetooth device first";
    }
    gtk_label_set_text(GTK_LABEL(c->status),state);
    gtk_label_set_text(GTK_LABEL(c->host_status),state);
    const char *button_label=(live||busy)?"Disconnect":"Connect";
    gboolean can_connect=!c->bt_pair&&(live||busy||available(c));
    GtkWidget *diag_connect=jac_diagnostics_connection_button(c->diagnostics);
    gtk_button_set_label(GTK_BUTTON(c->connect),button_label);
    gtk_widget_set_sensitive(c->connect,can_connect);
    gtk_button_set_label(GTK_BUTTON(diag_connect),button_label);
    gtk_widget_set_sensitive(diag_connect,can_connect);
    gtk_widget_set_sensitive(c->grid,!live&&!busy&&!c->bt_pair);
    bt_pair_sensitivity(c);
    gtk_widget_set_sensitive(c->autoconnect,!live&&!busy);
    gtk_widget_set_sensitive(c->reconnect,!live&&!busy);
    char *tip=is_tcp(c)?g_strdup_printf("%s — %s:%u",state,tcp_host(c),tcp_port(c)):
        is_bt(c)?(bt_channel(c)?g_strdup_printf("%s — %s channel %u",state,bt_address(c),bt_channel(c)):g_strdup_printf("%s — %s (SPP auto)",state,bt_address(c))):
        g_strdup_printf("%s — %s at %s baud",state,c->selected&&*c->selected?c->selected:"No device",setting(c,0));
    gtk_widget_set_tooltip_text(c->led,tip);g_free(tip);gtk_widget_queue_draw(c->led);
    update_activity(c);
}
static void queue_connect(JacConfiguration *c) {
    if(send_wire(c,"{\"REP\":\"CONNECT\"}",TRUE))
        jac_diagnostics_log_safe(c->diagnostics,JAC_TX,"{\"REP\":\"CONNECT\"}");
    else jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,"Cannot queue CONNECT notification");
}
static void incoming(void *data,const char *line) {
    JacConfiguration *c=data;
    const char *error=NULL;
    char *decoded=NULL;
    if(compact_mode(c)) {
        if(g_utf8_validate(line,-1,NULL))decoded=jac_translate_json(line,false,&error);
        else error="INVALIDJSON: invalid UTF-8";
        if(!decoded) {
            /* Malformed input cannot always be expanded; retain offending wire text. */
            char *msg=g_strdup_printf("%s | Compact request: %s",error?error:"Cannot decode compact JSON",line);
            jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,msg);g_free(msg);
            return;
        }
    }
    JacReceiveResult result=jac_application_receive_live(c->application,decoded?decoded:line,c->serial_session.active);
    cJSON_free(decoded);
    if(c->serial_session.active && result==JAC_RECEIVE_DATETIME) {
        jac_serial_session_stop(&c->serial_session);
        jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,"DATETIME handshake complete");
        gtk_stack_set_visible_child_name(c->host_stack,"application");
        update_connection(c);
    }
}
static void framing_error(void *data,const char *line) {JacConfiguration *c=data;jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,line);}
static gboolean outgoing(gpointer data,const char *line) {JacConfiguration *c=data;return send_wire(c,line,FALSE);}
static void disconnected(JacConfiguration *c,gboolean lost) {
    jac_serial_session_stop(&c->serial_session);
    if(!lost)notify_disconnect(c);
    jac_comm_close(c->comm);
    jac_application_set_sender(c->application,NULL,NULL);
    jac_diagnostics_set_connected(c->diagnostics,FALSE);
    c->retry=lost && gtk_check_button_get_active(GTK_CHECK_BUTTON(c->reconnect));
    c->connecting=FALSE;c->next_attempt=g_get_monotonic_time()+5*G_USEC_PER_SEC;
    jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,lost?"Connection lost":"Disconnected by operator");
    if(g_strcmp0(gtk_stack_get_visible_child_name(c->host_stack),"application")==0)
        gtk_stack_set_visible_child_name(c->host_stack,"diagnostics");
    update_connection(c);
}
static void connection_finished(JacConfiguration *c,gboolean ok,gboolean retry,const char *error) {
    c->connecting=FALSE;
    if(ok) {
        c->retry=FALSE;
        jac_diagnostics_set_connected(c->diagnostics,TRUE);
        jac_application_set_sender(c->application,outgoing,c);
        char *msg=is_tcp(c)?g_strdup_printf("Connected to %s:%u over TCP/IP",tcp_host(c),tcp_port(c)):
            is_bt(c)?g_strdup_printf("Connected to %s channel %u over Bluetooth",bt_address(c),c->bt_resolved_channel):
            g_strdup_printf("Connected to %s at %s baud, %s data bits, %s parity, %s stop bits, %s flow control",c->selected,setting(c,0),setting(c,1),setting(c,2),setting(c,3),setting(c,4));
        jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,msg);g_free(msg);
        jac_serial_session_start(&c->serial_session,g_get_monotonic_time()/1000);
        queue_connect(c);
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
    if(error){
        if(fd>=0)close(fd);
        char *msg=g_strdup_printf("Bluetooth RFCOMM channel %u: %s",c->bt_resolved_channel,g_strerror(error));
        jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,msg);g_free(msg);
        /* A transient refusal after SDP may clear once the remote stack settles.
         * Retry only once, with fresh discovery; never guess a channel. */
        if(error==ECONNREFUSED && !bt_channel(c) && c->bt_sdp_retries==0){
            c->bt_sdp_retries++;
            c->bt_retry_at=g_get_monotonic_time()+G_USEC_PER_SEC;
            jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,"Retrying Bluetooth SPP discovery in one second");
            return;
        }
        connection_finished(c,FALSE,c->bt_retry,g_strerror(error));return;
    }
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
static void bt_open_channel(JacConfiguration *c,unsigned channel) {
        if(!jac_bt_connect_allowed(bt_pair_state(c))) {
            c->retry=c->bt_retry;cancel_attempt(c);update_connection(c);return;
        }
        struct jac_rfcomm_addr address;c->bt_resolved_channel=channel;
        if(jac_rfcomm_address(&address,bt_address(c),channel)<0){bt_finish(c,errno);return;}
        c->bt_fd=jac_rfcomm_socket();
        if(c->bt_fd<0){bt_finish(c,errno);return;}
        c->bt_deadline=g_get_monotonic_time()+15*G_USEC_PER_SEC;
        if(connect(c->bt_fd,(struct sockaddr *)&address,sizeof address)==0)bt_finish(c,0);
        else if(errno!=EINPROGRESS && errno!=EAGAIN && errno!=EALREADY)bt_finish(c,errno);
}
/* SDP query stays outside the GTK event loop; sdptool is supplied by BlueZ. */
static gboolean bt_sdp_timeout(gpointer data) {
    BtSdp *a=data;a->timeout=0;g_subprocess_force_exit(a->process);return G_SOURCE_REMOVE;
}
static void bt_sdp_done(GObject *source,GAsyncResult *result,gpointer data) {
    BtSdp *a=data;GError *error=NULL;char *out=NULL,*err=NULL;
    gboolean ok=g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source),result,&out,&err,&error);
    if(a->timeout)g_source_remove(a->timeout);
    JacConfiguration *c=a->owner;
    if(c){
        c->bt_sdp=NULL;unsigned channel=0;gboolean ambiguous=FALSE;
        if(ok&&g_subprocess_get_successful(a->process)&&out){
            char **lines=g_strsplit(out,"\n",-1);
            for(char **line=lines;*line;line++){
                char *p=g_strstrip(*line);
                if(g_str_has_prefix(p,"Channel:")){
                    char *end;unsigned long n=strtoul(p+8,&end,10);
                    if(n>=1&&n<=30&&!*g_strstrip(end)){
                        if(channel&&channel!=n)ambiguous=TRUE;
                        channel=(unsigned)n;
                    }
                }
            }
            g_strfreev(lines);
        }
        if(channel&&!ambiguous){
            char *msg=g_strdup_printf("SPP service found on RFCOMM channel %u",channel);
            jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,msg);g_free(msg);
            bt_open_channel(c,channel);
        }
        else {
            if(error)jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,error->message);
            if(err&&*err)jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,err);
            connection_finished(c,FALSE,c->bt_retry,ambiguous?"Multiple SPP channels; select one manually":"SPP service unavailable; verify server and pairing");
        }
    }
    g_free(out);g_free(err);g_clear_error(&error);g_object_unref(a->process);g_free(a);
}
static void bt_sdp_start(JacConfiguration *c) {
    if(!jac_bt_connect_allowed(bt_pair_state(c))) {
        c->retry=c->bt_retry;cancel_attempt(c);update_connection(c);return;
    }
    jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,"Discovering Bluetooth SPP service");
    GError *error=NULL;
    GSubprocessLauncher *launcher=g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE|G_SUBPROCESS_FLAGS_STDERR_PIPE);
    g_subprocess_launcher_setenv(launcher,"LC_ALL","C",TRUE);
    GSubprocess *process=g_subprocess_launcher_spawn(launcher,&error,"sdptool","search","--bdaddr",bt_address(c),"SP",NULL);
    g_object_unref(launcher);
    if(!process){jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,error->message);g_clear_error(&error);connection_finished(c,FALSE,c->bt_retry,"Cannot start SDP lookup (install BlueZ sdptool)");return;}
    BtSdp *a=g_new0(BtSdp,1);a->owner=c;a->process=process;c->bt_sdp=a;
    a->timeout=g_timeout_add_seconds(15,bt_sdp_timeout,a);
    g_subprocess_communicate_utf8_async(process,NULL,NULL,bt_sdp_done,a);
}
static void connect_device(JacConfiguration *c) {
    if(is_bt(c)&&!jac_bt_connect_allowed(bt_pair_state(c))) {update_connection(c);return;}
    if(!available(c)||c->connecting||c->bt_pair)return;
    if(c->bt_scan)g_cancellable_cancel(c->bt_scan->cancel);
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
        c->bt_retry=retry;c->bt_sdp_retries=0;c->bt_retry_at=0;
        if(bt_channel(c))bt_open_channel(c,bt_channel(c));
        else bt_sdp_start(c);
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
    if(c->bt_retry_at && g_get_monotonic_time()>=c->bt_retry_at){
        c->bt_retry_at=0;bt_sdp_start(c);
    }
    if(c->bt_fd>=0)bt_poll(c);
    if(jac_comm_connected(c->comm)) {
        if(!jac_comm_poll(c->comm)) {
            jac_diagnostics_log_safe(c->diagnostics,JAC_ERROR,jac_comm_error(c->comm));
            disconnected(c,TRUE);
        } else if(!jac_comm_output_pending(c->comm) &&
                  jac_serial_session_retry(&c->serial_session,g_get_monotonic_time()/1000)) {
            jac_diagnostics_log_safe(c->diagnostics,JAC_INFO,"Waiting for DATETIME; retrying CONNECT");
            queue_connect(c);
        }
    } else if(!c->connecting && c->retry && available(c) && g_get_monotonic_time()>=c->next_attempt)connect_device(c);
    update_activity(c);
    return G_SOURCE_CONTINUE;
}
void jac_configuration_start(JacConfiguration *c,JacApplication *a,JacDiagnostics *d,GtkWidget *status,GtkStack *stack) {
    c->application=a;c->diagnostics=d;c->host_status=status;c->host_stack=stack;
    jac_application_set_theme(a,(JacTheme)gtk_drop_down_get_selected(GTK_DROP_DOWN(c->app_theme)));
    /* Restore diagnostic preferences before the auto-connect timer can produce traffic.
     * Connecting the signals afterward avoids rewriting settings at startup. */
    GtkWidget *logging=jac_diagnostics_logging_button(d);
    GtkWidget *ignore=jac_diagnostics_ignore_errors_button(d);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(logging),c->log_communications);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(ignore),c->ignore_errors);
    g_signal_connect(logging,"toggled",G_CALLBACK(logging_toggled),c);
    g_signal_connect(ignore,"toggled",G_CALLBACK(ignore_errors_toggled),c);
    c->comm=jac_comm_new(incoming,framing_error,c);
    if(!c->comm){jac_diagnostics_log_safe(d,JAC_ERROR,"Cannot allocate communications transport");return;}
    g_signal_connect(c->connect,"clicked",G_CALLBACK(connect_clicked),c);
    g_signal_connect(jac_diagnostics_connection_button(d),"clicked",G_CALLBACK(connect_clicked),c);
    c->retry=(is_tcp(c)?*tcp_host(c)!=0:is_bt(c)?bt_address_valid(c):c->selected&&*c->selected)&&gtk_check_button_get_active(GTK_CHECK_BUTTON(c->autoconnect));
    c->next_attempt=g_get_monotonic_time();
    c->comm_timer=g_timeout_add(10,poll_comm,c);update_connection(c);
}

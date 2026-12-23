#include <dlfcn.h>
#include <webkit2/webkit2.h>

// Resolve the system engine on first navigation. GTK is sufficient for an empty window.
#include "symbols.inc"
#define FIELD(name) __typeof__(&webkit_##name) name;
static struct {
    WEBKIT_SYMBOLS(FIELD)
} wk;
#undef FIELD
static void load_engine(void) {
    void *lib = dlopen("libwebkit2gtk-4.1.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!lib)
        g_error("WebKitGTK 4.1 is required: %s", dlerror());
#define BIND(name)                                                                                 \
    wk.name = dlsym(lib, "webkit_" #name);                                                         \
    if (!wk.name)                                                                                  \
        g_error("Missing WebKitGTK function: %s", #name);
    WEBKIT_SYMBOLS(BIND)
#undef BIND
}

static GtkWidget *window, *rows, *entry, *page;
static WebKitWebView *view;
static WebKitWebContext *context;
static gboolean private_mode;
static int event = -1;
static char *popup;

static void send_event(int code) {
    if (event == -1 || event == 4 || code == 0)
        event = code;
}
static void open_url(const char *url) {
    g_free(popup);
    popup = g_strdup(url);
    send_event(8);
}
#include "downloads.h"
#include "extensions.h"
#include "library.h"
#include "session.h"
#include "filters.h"
static GtkWidget *star, *findbar, *query;
static void refresh_scripts(void) {
    for (guint i = 0; i < views->len; i++) {
        WebKitWebView *w = views->pdata[i];
        if (!w)
            continue;
        WebKitUserContentManager *m = wk.web_view_get_user_content_manager(w);
        wk.user_content_manager_remove_all_scripts(m);
        wk.user_content_manager_remove_all_style_sheets(m);
        extensions_apply(m);
    }
}
static void refresh_star(void) {
    gtk_image_set_from_icon_name(
        GTK_IMAGE(gtk_button_get_image(GTK_BUTTON(star))),
        view && library_marked() ? "starred-symbolic" : "non-starred-symbolic", GTK_ICON_SIZE_MENU);
}
static void loaded(WebKitWebView *w, WebKitLoadEvent stage, gpointer unused) {
    if (stage == WEBKIT_LOAD_FINISHED)
        library_visit(w);
    if (w == view) {
        refresh_star();
        send_event(4);
    }
}
static gboolean prevent_quit(GtkWidget *w, GdkEvent *e, gpointer data) {
    if (!downloads_busy())
        return FALSE;
    GtkWidget *d =
        gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                               GTK_BUTTONS_YES_NO, "Cancel pending downloads and quit?");
    int answer = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return answer != GTK_RESPONSE_YES;
}
static void end_find(void) {
    if (view && gtk_widget_get_visible(findbar))
        wk.find_controller_search_finish(wk.web_view_get_find_controller(view));
    gtk_widget_hide(findbar);
}
static void find_text(GtkWidget *e, gpointer data) {
    if (!view)
        return;
    const char *text = gtk_entry_get_text(GTK_ENTRY(query));
    WebKitFindController *f = wk.web_view_get_find_controller(view);
    wk.find_controller_search_finish(f);
    if (*text)
        wk.find_controller_search(
            f, text, WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE | WEBKIT_FIND_OPTIONS_WRAP_AROUND, 1000);
}
static void action(GtkWidget *widget, gpointer data) {
    int n = GPOINTER_TO_INT(data);
    switch (n) {
    case 1:
        if (view)
            bookmark_toggle();
        break;
    case 2:
        library_show(TRUE);
        break;
    case 3:
        library_show(FALSE);
        break;
    case 4:
        downloads_show();
        break;
    case 5:
        extensions_show();
        break;
    case 6:
        send_event(7);
        break;
    case 7:
        send_event(9);
        break;
    case 8:
        if (view) {
            gtk_widget_show(findbar);
            gtk_widget_grab_focus(query);
            gtk_editable_select_region(GTK_EDITABLE(query), 0, -1);
            find_text(NULL, NULL);
        }
        break;
    case 9: {
        char *argv[] = {"/proc/self/exe", "--private", NULL};
        g_autofree char *exe = g_file_read_link(argv[0], NULL);
        if (exe) {
            argv[0] = exe;
            g_spawn_async(NULL, argv, NULL, 0, NULL, NULL, NULL, NULL);
        }
        break;
    }
    case 10:
        if (view)
            wk.find_controller_search_next(wk.web_view_get_find_controller(view));
        break;
    case 11:
        if (view)
            wk.find_controller_search_previous(wk.web_view_get_find_controller(view));
        break;
    case 12:
        end_find();
        if (view)
            gtk_widget_grab_focus(GTK_WIDGET(view));
        break;
    case 13:
        saver = gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(widget));
        if (saver) {
            GtkWidget *confirm = gtk_message_dialog_new(
                GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
                GTK_BUTTONS_OK_CANCEL,
                "Unload background pages now and when switching tabs? Unsaved changes and playback will be lost.");
            int response = gtk_dialog_run(GTK_DIALOG(confirm));
            gtk_widget_destroy(confirm);
            if (response != GTK_RESPONSE_OK) {
                gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(widget), FALSE);
                return;
            }
            suspend_others();
        }
        session_save();
        break;
    case 14:
        shield = gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(widget));
        if (context)
            prepare_filter();
        for (guint i = 0; i < views->len; i++)
            if (views->pdata[i])
                set_filter(views->pdata[i]);
        session_save();
        break;
    case 15:
    case 16:
    case 17:
        if (view) {
            double z = wk.web_view_get_zoom_level(view);
            wk.web_view_set_zoom_level(
                view, n == 17 ? 1.0 : CLAMP(z * (n == 15 ? 1.15 : 1 / 1.15), 0.3, 4.0));
        }
        break;
    }
    refresh_star();
}
static void menu_item(GtkWidget *menu, const char *label, int id) {
    GtkWidget *item = id == 13 || id == 14 ? gtk_check_menu_item_new_with_label(label)
                                           : gtk_menu_item_new_with_label(label);
    if (id == 13 || id == 14)
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), id == 13 ? saver : shield);
    g_signal_connect(item, id == 13 || id == 14 ? "toggled" : "activate", G_CALLBACK(action),
                     GINT_TO_POINTER(id));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
}
static void add_menu(GtkWidget *bar) {
    GtkWidget *button = gtk_menu_button_new();
    gtk_button_set_image(GTK_BUTTON(button),
                         gtk_image_new_from_icon_name("open-menu-symbolic", GTK_ICON_SIZE_MENU));
    gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
    GtkWidget *menu = gtk_menu_new();
    menu_item(menu, "New private window    Ctrl+Shift+N", 9);
    menu_item(menu, "Pin / unpin tab", 6);
    menu_item(menu, "Reopen tab    Ctrl+Shift+T", 7);
    menu_item(menu, "Bookmarks    Ctrl+Shift+O", 2);
    menu_item(menu, "History    Ctrl+Y", 3);
    menu_item(menu, "Downloads    Ctrl+Shift+J", 4);
    menu_item(menu, "Find in page    Ctrl+F", 8);
    if (!private_mode)
        menu_item(menu, "Extensions", 5);
    menu_item(menu, "Block ads and trackers", 14);
    menu_item(menu, "Memory saver · unload other tabs", 13);
    gtk_widget_show_all(menu);
    gtk_menu_button_set_popup(GTK_MENU_BUTTON(button), menu);
    gtk_container_add(GTK_CONTAINER(bar), button);
}
static void clicked(GtkWidget *w, gpointer data) { send_event(GPOINTER_TO_INT(data)); }
static void quit(GtkWidget *w, gpointer data) { send_event(0); }
static void changed(WebKitWebView *w, GParamSpec *p, gpointer data) {
    if (w != view)
        return;
    const char *uri = wk.web_view_get_uri(w);
    if (uri && !gtk_widget_has_focus(entry))
        gtk_entry_set_text(GTK_ENTRY(entry), uri);
    send_event(4);
}
static gboolean policy(WebKitWebView *w, WebKitPolicyDecision *d, WebKitPolicyDecisionType kind,
                       gpointer data) {
    if (kind == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
        WebKitResponsePolicyDecision *r = (WebKitResponsePolicyDecision *)d;
        if (wk.response_policy_decision_is_main_frame_main_resource(r) &&
            !wk.response_policy_decision_is_mime_type_supported(r)) {
            wk.policy_decision_download(d);
            return TRUE;
        }
        return FALSE;
    }
    WebKitNavigationAction *a =
        wk.navigation_policy_decision_get_navigation_action((WebKitNavigationPolicyDecision *)d);
    const char *url = wk.uri_request_get_uri(wk.navigation_action_get_request(a));
    gboolean new_tab = kind == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION ||
                       wk.navigation_action_get_mouse_button(a) == 2 ||
                       (wk.navigation_action_get_mouse_button(a) == 1 &&
                        (wk.navigation_action_get_modifiers(a) & GDK_CONTROL_MASK));
    if (new_tab && wk.navigation_action_is_user_gesture(a) &&
        (g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://"))) {
        g_free(popup);
        popup = g_strdup(url);
        send_event(8);
    }
    if (new_tab || !(g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://") ||
                     g_str_equal(url, "about:blank"))) {
        wk.policy_decision_ignore(d);
        return TRUE;
    }
    return FALSE;
}
static GtkWidget *top_slot, *toolbar, *top_slide, *top_edge, *top_panel;
static guint top_timer;
static gboolean top_hover;
static gboolean update_top(gpointer unused) {
    top_timer = 0;
    gtk_revealer_set_reveal_child(GTK_REVEALER(top_slide),
        auto_hide && (top_hover || gtk_widget_is_focus(entry)));
    return G_SOURCE_REMOVE;
}
static gboolean top_crossing(GtkWidget *widget, GdkEventCrossing *event, gpointer unused) {
    if (!auto_hide || event->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    top_hover = event->type == GDK_ENTER_NOTIFY;
    if (top_timer) g_source_remove(top_timer);
    top_timer = g_timeout_add(top_hover ? 85 : 300, update_top, NULL);
    return FALSE;
}
static void address_focus(GObject *obj, GParamSpec *spec, gpointer unused) {
    if (!auto_hide || !top_slide) return;
    if (top_timer) g_source_remove(top_timer);
    top_timer = g_timeout_add(gtk_widget_is_focus(entry) ? 1 : 300, update_top, NULL);
}
static void focus_address(void) {
    if (auto_hide) gtk_revealer_set_reveal_child(GTK_REVEALER(top_slide), TRUE);
    gtk_widget_grab_focus(entry);
    gtk_editable_select_region(GTK_EDITABLE(entry), 0, -1);
}
static void navigate(GtkWidget *w, gpointer data) {
    if (!view)
        return;
    switch (GPOINTER_TO_INT(data)) {
    case 1:
        wk.web_view_go_back(view);
        break;
    case 2:
        wk.web_view_go_forward(view);
        break;
    case 3:
        wk.web_view_reload(view);
        break;
    }
}
static GtkWidget *shade, *launcher, *launch_field;
static GWeakRef previous_focus;
static void close_launcher(void) {
    gtk_widget_hide(launcher);
    gtk_widget_hide(shade);
    g_autoptr(GtkWidget) target = g_weak_ref_get(&previous_focus);
    if (target && gtk_widget_get_mapped(target)) gtk_widget_grab_focus(target);
    gtk_entry_set_text(GTK_ENTRY(launch_field), "");
}
static void show_launcher(GtkWidget *button, gpointer unused) {
    if (!gtk_widget_get_visible(launcher)) {
        g_weak_ref_set(&previous_focus, gtk_window_get_focus(GTK_WINDOW(window)));
        gtk_widget_show(shade);
        gtk_widget_show_all(launcher);
    }
    gtk_widget_grab_focus(launch_field);
    gtk_editable_select_region(GTK_EDITABLE(launch_field),0,-1);
}
static gboolean cancel_launcher(GtkWidget *widget, GdkEventButton *e, gpointer unused) {
    close_launcher();
    return TRUE;
}
static void launch_tab(GtkEntry *field, gpointer unused) {
    g_autofree char *text = g_strdup(gtk_entry_get_text(field));
    close_launcher();
    if (*g_strstrip(text)) open_url(text);
    else send_event(2);
}
static void size_launcher(GtkWidget *widget, GtkAllocation *a, gpointer unused) {
    int width = CLAMP(a->width-40, 200, 580), old;
    gtk_widget_get_size_request(launcher,&old,NULL);
    if (width != old) gtk_widget_set_size_request(launcher,width,-1);
}
static void init_launcher(GtkWidget *layer) {
    g_weak_ref_init(&previous_focus,NULL);
    shade = gtk_event_box_new();
    gtk_widget_set_name(shade,"kaze-shade");
    gtk_overlay_add_overlay(GTK_OVERLAY(layer),shade);
    g_signal_connect(shade,"button-press-event",G_CALLBACK(cancel_launcher),NULL);
    launcher = gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_widget_set_name(launcher,"kaze-launch");
    gtk_widget_set_halign(launcher,GTK_ALIGN_CENTER);
    gtk_widget_set_valign(launcher,GTK_ALIGN_CENTER);
    gtk_overlay_add_overlay(GTK_OVERLAY(layer),launcher);
    g_signal_connect(layer,"size-allocate",G_CALLBACK(size_launcher),NULL);
    launch_field = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(launch_field),6);
    gtk_entry_set_placeholder_text(GTK_ENTRY(launch_field),
        private_mode ? "Private tab — Search or enter an address" : "Search or enter an address");
    gtk_entry_set_icon_from_icon_name(GTK_ENTRY(launch_field),GTK_ENTRY_ICON_PRIMARY,"edit-find-symbolic");
    gtk_container_add(GTK_CONTAINER(launcher),launch_field);
    g_signal_connect(launch_field,"activate",G_CALLBACK(launch_tab),NULL);
    g_autoptr(GtkEntryCompletion) matches = gtk_entry_completion_new();
    gtk_entry_completion_set_model(matches,GTK_TREE_MODEL(library));
    gtk_entry_completion_set_text_column(matches,LIB_URL);
    gtk_entry_completion_set_match_func(matches,library_complete,NULL,NULL);
    gtk_entry_set_completion(GTK_ENTRY(launch_field),matches);
    gtk_container_add(GTK_CONTAINER(launcher),gtk_label_new("Enter   Open new tab       ·       Esc   Cancel"));
}
static void toggle_tabs(GtkButton *, gpointer);
static void toggle_hide(GtkButton *, gpointer);
static gboolean key(GtkWidget *w, GdkEventKey *e, gpointer data) {
    guint k = gdk_keyval_to_lower(e->keyval);
    if (gtk_widget_get_visible(launcher)) {
        if (k == GDK_KEY_Escape) { close_launcher(); return TRUE; }
        if (k == GDK_KEY_Tab || k == GDK_KEY_ISO_Left_Tab) return TRUE;
        if (!(e->state & GDK_CONTROL_MASK)) return FALSE;
        if (k == GDK_KEY_t && !(e->state & GDK_SHIFT_MASK)) {
            show_launcher(NULL,NULL);
            return TRUE;
        }
        if (k != GDK_KEY_l && k != GDK_KEY_t && k != GDK_KEY_w && k != GDK_KEY_q)
            return FALSE;
        close_launcher();
    }
    if (e->state & GDK_CONTROL_MASK) {
        switch (k) {
        case GDK_KEY_s:
            if (e->state & GDK_MOD1_MASK) toggle_hide(NULL, NULL);
            else toggle_tabs(NULL, NULL);
            break;
        case GDK_KEY_d:
            action(NULL, GINT_TO_POINTER(1));
            break;
        case GDK_KEY_o:
            if (!(e->state & GDK_SHIFT_MASK))
                return FALSE;
            action(NULL, GINT_TO_POINTER(2));
            break;
        case GDK_KEY_y:
        case GDK_KEY_h:
            action(NULL, GINT_TO_POINTER(3));
            break;
        case GDK_KEY_j:
            action(NULL, GINT_TO_POINTER(4));
            break;
        case GDK_KEY_f:
            action(NULL, GINT_TO_POINTER(8));
            break;
        case GDK_KEY_n:
            if (!(e->state & GDK_SHIFT_MASK))
                return FALSE;
            action(NULL, GINT_TO_POINTER(9));
            break;
        case GDK_KEY_plus:
        case GDK_KEY_equal:
            action(NULL, GINT_TO_POINTER(15));
            break;
        case GDK_KEY_minus:
            action(NULL, GINT_TO_POINTER(16));
            break;
        case GDK_KEY_0:
            action(NULL, GINT_TO_POINTER(17));
            break;
        case GDK_KEY_l:
            focus_address();
            break;
        case GDK_KEY_t:
            if (e->state & GDK_SHIFT_MASK) send_event(9);
            else show_launcher(NULL,NULL);
            break;
        case GDK_KEY_w:
            send_event(3);
            break;
        case GDK_KEY_q:
            gtk_window_close(GTK_WINDOW(window));
            break;
        case GDK_KEY_r:
            navigate(NULL, GINT_TO_POINTER(3));
            break;
        case GDK_KEY_Tab:
        case GDK_KEY_ISO_Left_Tab:
            send_event(e->state & GDK_SHIFT_MASK ? 6 : 5);
            break;
        default:
            return FALSE;
        }
    } else if ((e->state & GDK_MOD1_MASK) && (k == GDK_KEY_Left || k == GDK_KEY_Right)) {
        navigate(NULL, GINT_TO_POINTER(k == GDK_KEY_Left ? 1 : 2));
    } else if (k == GDK_KEY_Escape && view) {
        if (gtk_widget_get_visible(findbar)) {
            action(NULL, GINT_TO_POINTER(12));
            return TRUE;
        }
        gtk_widget_grab_focus(GTK_WIDGET(view));
        changed(view, NULL, NULL);
        wk.web_view_stop_loading(view);
    } else
        return FALSE;
    return TRUE;
}
static void tool(GtkWidget *bar, const char *icon, const char *tip, GCallback cb, int id) {
    GtkWidget *b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(b, tip);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    g_signal_connect(b, "clicked", cb, GINT_TO_POINTER(id));
    gtk_container_add(GTK_CONTAINER(bar), b);
}
#include "home.h"
static GtkWidget *split, *fold;
static GtkWidget *rail, *drawer, *edge, *panel;
static guint hover_timer;
static gboolean reveal_panel(gpointer show) {
    hover_timer = 0;
    gtk_revealer_set_reveal_child(GTK_REVEALER(drawer), auto_hide && show != NULL);
    return G_SOURCE_REMOVE;
}
static gboolean crossing(GtkWidget *widget, GdkEventCrossing *e, gpointer data) {
    if (!auto_hide || e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    gboolean show = e->type == GDK_ENTER_NOTIFY;
    if (hover_timer) g_source_remove(hover_timer);
    hover_timer = g_timeout_add(show ? 100 : 260, reveal_panel, GINT_TO_POINTER(show));
    return FALSE;
}
static void sync_title(GtkWidget *button, gpointer unused) {
    GtkWidget *title = g_object_get_data(G_OBJECT(button), "title");
    if (title)
        gtk_widget_set_visible(title, auto_hide || !compact);
}
static void resize_tabs(GObject *obj, GParamSpec *spec, gpointer unused) {
    if (auto_hide) return;
    int width = gtk_paned_get_position(GTK_PANED(split));
    if (width >= 140)
        expanded_width = width;
    if (compact == (width < 140)) return;
    compact = width < 140;
    gtk_container_foreach(GTK_CONTAINER(rows), sync_title, NULL);
    gtk_button_set_image(GTK_BUTTON(fold), gtk_image_new_from_icon_name(
        compact ? "go-next-symbolic" : "go-previous-symbolic", GTK_ICON_SIZE_MENU));
    gtk_widget_set_tooltip_text(fold, compact ? "Expand sidebar" : "Minimize sidebar");
}
static void toggle_hide(GtkButton *button, gpointer unused) {
    if (hover_timer) g_source_remove(hover_timer);
    hover_timer = 0;
    gtk_revealer_set_reveal_child(GTK_REVEALER(drawer), FALSE);
    gboolean hide = !auto_hide;
    if (top_timer) g_source_remove(top_timer);
    top_timer = 0;
    top_hover = FALSE;
    gboolean editing = gtk_widget_is_focus(entry);
    g_object_ref(toolbar);
    gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(toolbar)), toolbar);
    gtk_container_add(GTK_CONTAINER(hide ? top_panel : top_slot), toolbar);
    g_object_unref(toolbar);
    gtk_widget_set_visible(top_edge, hide);
    gtk_widget_set_visible(top_slide, hide);
    gtk_revealer_set_reveal_child(GTK_REVEALER(top_slide), hide && editing);
    if (editing) gtk_widget_grab_focus(entry);
    auto_hide = TRUE;
    g_object_ref(rail);
    gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(rail)), rail);
    gtk_widget_set_size_request(rail, hide ? expanded_width : 60, -1);
    if (hide) gtk_container_add(GTK_CONTAINER(panel), rail);
    else gtk_paned_pack1(GTK_PANED(split), rail, FALSE, FALSE);
    g_object_unref(rail);
    auto_hide = hide;
    gtk_widget_set_visible(edge, hide);
    gtk_widget_set_visible(drawer, hide);
    gtk_widget_set_visible(fold, !hide);
    gtk_container_foreach(GTK_CONTAINER(rows), sync_title, NULL);
    if (!hide) gtk_paned_set_position(GTK_PANED(split), compact ? 60 : expanded_width);
    if (recorded) session_save();
}
static void toggle_tabs(GtkButton *button, gpointer unused) {
    if (auto_hide) {
        toggle_hide(NULL, NULL);
        return;
    }
    gtk_paned_set_position(GTK_PANED(split), compact ? expanded_width : 60);
    if (recorded) session_save();
}
void ui_start(int priv) {
    private_mode = priv;
    g_set_prgname("kaze");
    g_set_application_name("Kaze");
    gtk_init(NULL, NULL);
    g_autoptr(GInputStream) stream = g_memory_input_stream_new_from_data(kaze_svg, kaze_svg_len, NULL);
    g_autoptr(GdkPixbuf) icon = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
    if (icon)
        gtk_window_set_default_icon(icon);
    session_init();
    extensions_init();
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(window), 1100, 720);
    gtk_window_set_title(GTK_WINDOW(window), priv ? "Kaze — Private" : "Kaze");
    g_signal_connect(window, "delete-event", G_CALLBACK(prevent_quit), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(quit), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(key), NULL);
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *layer = gtk_overlay_new();
    gtk_container_add(GTK_CONTAINER(window), layer);
    gtk_container_add(GTK_CONTAINER(layer), root);
    top_slot = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(root), top_slot);
    GtkWidget *bar = toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_widget_set_name(bar, "kaze-top");
    gtk_container_add(GTK_CONTAINER(top_slot), bar);
    tool(bar, "view-dual-symbolic", "Auto-hide toolbar and sidebar (Ctrl+Alt+S)", G_CALLBACK(toggle_hide), 0);
    tool(bar, "go-previous-symbolic", "Back", G_CALLBACK(navigate), 1);
    tool(bar, "go-next-symbolic", "Forward", G_CALLBACK(navigate), 2);
    tool(bar, "view-refresh-symbolic", "Reload", G_CALLBACK(navigate), 3);
    entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 5);
    if (icon) {
        g_autoptr(GdkPixbuf) small = gdk_pixbuf_scale_simple(icon, 20, 20, GDK_INTERP_BILINEAR);
        gtk_entry_set_icon_from_pixbuf(GTK_ENTRY(entry), GTK_ENTRY_ICON_PRIMARY, small);
        gtk_entry_set_icon_activatable(GTK_ENTRY(entry), GTK_ENTRY_ICON_PRIMARY, FALSE);
    }
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), priv ? "Private — Search or enter address"
                                                          : "Search or enter address");
    GtkWidget *address = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_name(address, "kaze-address");
    gtk_box_pack_start(GTK_BOX(bar), address, TRUE, TRUE, 5);
    gtk_box_pack_start(GTK_BOX(address), entry, TRUE, TRUE, 0);
    g_signal_connect(entry, "notify::is-focus", G_CALLBACK(address_focus), NULL);
    g_signal_connect(entry, "activate", G_CALLBACK(clicked), GINT_TO_POINTER(1));
    library_init();
    init_launcher(layer);
    star = gtk_button_new_from_icon_name("non-starred-symbolic", GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(star), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(star, "Bookmark this page (Ctrl+D)");
    g_signal_connect(star, "clicked", G_CALLBACK(action), GINT_TO_POINTER(1));
    gtk_container_add(GTK_CONTAINER(address), star);
    tool(bar, "list-add-symbolic", "New tab (Ctrl+T)", G_CALLBACK(show_launcher), 0);
    tool(bar, "window-close-symbolic", "Close tab (Ctrl+W)", G_CALLBACK(clicked), 3);
    add_menu(bar);
    findbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    query = gtk_search_entry_new();
    g_signal_connect(query, "changed", G_CALLBACK(find_text), NULL);
    g_signal_connect(query, "activate", G_CALLBACK(action), GINT_TO_POINTER(10));
    gtk_box_pack_start(GTK_BOX(findbar), query, TRUE, TRUE, 8);
    tool(findbar, "go-up-symbolic", "Previous", G_CALLBACK(action), 11);
    tool(findbar, "go-down-symbolic", "Next", G_CALLBACK(action), 10);
    tool(findbar, "window-close-symbolic", "Close", G_CALLBACK(action), 12);
    gtk_container_add(GTK_CONTAINER(root), findbar);
    GtkWidget *body = split = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_name(body, "kaze-split");
    gtk_paned_set_wide_handle(GTK_PANED(body), TRUE);
    rail = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_name(rail, "kaze-tabs");
    gtk_widget_set_size_request(rail, 60, -1);
    gtk_paned_pack1(GTK_PANED(body), rail, FALSE, FALSE);
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,
        "#kaze-shade {background:rgba(12,20,42,0.34);}"
        "#kaze-launch {background:mix(@theme_bg_color,#859feb,0.12);padding:14px;border-radius:18px;box-shadow:0 12px 34px rgba(10,18,48,0.25);}"
        "#kaze-launch entry {font-size:17px;padding:10px 14px;border-radius:12px;background:@theme_base_color;color:@theme_text_color;}"
        "#kaze-launch label {font-size:12px;color:alpha(@theme_fg_color,0.78);}"
        "#kaze-top {padding:7px 10px;background:mix(@theme_bg_color,#829eef,0.20);}"
        "#kaze-top button {background:none;border:0;box-shadow:none;border-radius:9px;padding:5px;min-width:23px;min-height:23px;}"
        "#kaze-top button:hover {background:alpha(@theme_fg_color,0.09);}"
        "#kaze-address {background:@theme_base_color;border-radius:12px;padding:1px 4px;box-shadow:0 1px 3px rgba(20,25,60,0.10);}"
        "#kaze-top entry {background:none;border:0;box-shadow:none;padding:0 8px;border-radius:9px;color:@theme_text_color;}"
        "#kaze-top entry:focus {background:alpha(@theme_selected_bg_color,0.09);box-shadow:inset 0 0 0 1px alpha(@theme_selected_bg_color,0.5);}"
        "#kaze-tabs {background:linear-gradient(165deg,mix(@theme_bg_color,#829eef,0.20),mix(@theme_bg_color,#ad99e8,0.10));}"
        "#kaze-tabs button {background:none;border:0;box-shadow:none;border-radius:11px;padding:6px;min-height:26px;min-width:24px;}"
        "#kaze-tabs button:hover {background:alpha(@theme_fg_color,0.075);}"
        "#kaze-tabs button.current {background:@theme_base_color;color:@theme_text_color;box-shadow:0 2px 5px rgba(20,25,60,0.14);font-weight:600;}"
        "#kaze-tabs .tile {border-radius:7px;background:alpha(@theme_selected_bg_color,0.17);font-weight:bold;}"
        "#kaze-split > separator {min-width:6px;background:alpha(@theme_fg_color,0.08);}"
        "#kaze-split > separator:hover {background:@theme_selected_bg_color;}", -1, NULL);
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    fold = gtk_button_new_from_icon_name("go-previous-symbolic", GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(fold, "Minimize sidebar");
    gtk_widget_set_halign(fold, GTK_ALIGN_END);
    gtk_widget_set_margin_end(fold, 10);
    g_signal_connect(fold, "clicked", G_CALLBACK(toggle_tabs), NULL);
    gtk_container_add(GTK_CONTAINER(rail), fold);
    GtkWidget *overlay = gtk_overlay_new();
    gtk_box_pack_start(GTK_BOX(root), overlay, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(overlay), body);
    edge = gtk_event_box_new();
    gtk_widget_set_size_request(edge, 5, -1);
    gtk_widget_set_halign(edge, GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), edge);
    drawer = gtk_revealer_new();
    gtk_widget_set_halign(drawer, GTK_ALIGN_START);
    gtk_revealer_set_transition_type(GTK_REVEALER(drawer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
    gtk_revealer_set_transition_duration(GTK_REVEALER(drawer), 150);
    panel = gtk_event_box_new();
    gtk_container_add(GTK_CONTAINER(drawer), panel);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), drawer);
    top_edge = gtk_event_box_new();
    gtk_widget_set_size_request(top_edge, -1, 5);
    gtk_widget_set_valign(top_edge, GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), top_edge);
    top_slide = gtk_revealer_new();
    gtk_widget_set_valign(top_slide, GTK_ALIGN_START);
    gtk_revealer_set_transition_type(GTK_REVEALER(top_slide), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    gtk_revealer_set_transition_duration(GTK_REVEALER(top_slide), 150);
    top_panel = gtk_event_box_new();
    gtk_container_add(GTK_CONTAINER(top_slide), top_panel);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), top_slide);
    GtkWidget *top_targets[] = {top_edge, top_panel};
    for (int i = 0; i < 2; i++) {
        gtk_widget_add_events(top_targets[i], GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(top_targets[i], "enter-notify-event", G_CALLBACK(top_crossing), NULL);
        g_signal_connect(top_targets[i], "leave-notify-event", G_CALLBACK(top_crossing), NULL);
    }
    GtkWidget *targets[] = {edge, panel};
    for (int i = 0; i < 2; i++) {
        gtk_widget_add_events(targets[i], GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(targets[i], "enter-notify-event", G_CALLBACK(crossing), NULL);
        g_signal_connect(targets[i], "leave-notify-event", G_CALLBACK(crossing), NULL);
    }
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_EXTERNAL,
                                   GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(rail), scroll, TRUE, TRUE, 0);
    rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(rows), 6);
    gtk_container_add(GTK_CONTAINER(scroll), rows);
    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(page, 260, -1);
    init_home();
    gtk_paned_pack2(GTK_PANED(body), page, TRUE, FALSE);
    gboolean restore_hide = auto_hide, restore_rail = compact;
    auto_hide = compact = FALSE;
    g_signal_connect(body, "notify::position", G_CALLBACK(resize_tabs), NULL);
    gtk_paned_set_position(GTK_PANED(body), restore_rail ? 60 : expanded_width);
    gtk_widget_show_all(window);
    gtk_widget_hide(launcher);
    gtk_widget_hide(shade);
    gtk_widget_hide(edge);
    gtk_widget_hide(drawer);
    gtk_widget_hide(top_slide);
    gtk_widget_hide(top_edge);
    if (restore_hide) toggle_hide(NULL, NULL);
    gtk_widget_hide(findbar);
}
int ui_next(void) {
    while (event == -1)
        gtk_main_iteration_do(TRUE);
    int result = event;
    if (result == 0 && recorded) session_save();
    event = -1;
    return result;
}
const unsigned char *ui_text(int kind) {
    if (kind >= 100)
        return (const unsigned char *)restore_field(kind);
    const char *s = kind == 0   ? gtk_entry_get_text(GTK_ENTRY(entry))
                    : kind == 3 ? popup
                    : !view     ? NULL
                    : kind == 1 ? wk.web_view_get_uri(view)
                                : wk.web_view_get_title(view);
    return (const unsigned char *)(s ? s : "");
}
static void create_view(void) {
    if (!context) {
        load_engine();
        if (private_mode)
            context = wk.web_context_new_ephemeral();
        else {
            char *dir = g_build_filename(g_get_user_data_dir(), "SearchLite", NULL);
            char *cache = g_build_filename(g_get_user_cache_dir(), "SearchLite", NULL);
            WebKitWebsiteDataManager *manager = wk.website_data_manager_new(
                "base-data-directory", dir, "base-cache-directory", cache, NULL);
            context = wk.web_context_new_with_website_data_manager(manager);
            g_object_unref(manager);
            g_free(dir);
            g_free(cache);
        }
        downloads_init();
        if (!private_mode) {
            g_autofree char *cookie_file =
                g_build_filename(g_get_user_data_dir(), "SearchLite", "cookies.sqlite", NULL);
            wk.cookie_manager_set_persistent_storage(wk.web_context_get_cookie_manager(context),
                                                     cookie_file,
                                                     WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
        }
        prepare_filter();
        wk.web_context_set_sandbox_enabled(context, TRUE);
        wk.web_context_set_cache_model(context, WEBKIT_CACHE_MODEL_DOCUMENT_VIEWER);
        WebKitWebsiteDataManager *manager = wk.web_context_get_website_data_manager(context);
        wk.website_data_manager_set_tls_errors_policy(manager, WEBKIT_TLS_ERRORS_POLICY_FAIL);
        wk.website_data_manager_set_itp_enabled(manager, TRUE);
        wk.website_data_manager_set_persistent_credential_storage_enabled(manager, FALSE);
    }
    view = (WebKitWebView *)wk.web_view_new_with_context(context);
    views->pdata[current] = view;
    set_filter(view);
    extensions_apply(wk.web_view_get_user_content_manager(view));
    g_signal_connect(view, "load-changed", G_CALLBACK(loaded), NULL);
    WebKitSettings *settings = wk.web_view_get_settings(view);
    wk.settings_set_enable_page_cache(settings, FALSE);
    wk.settings_set_media_playback_requires_user_gesture(settings, TRUE);
    wk.settings_set_javascript_can_open_windows_automatically(settings, FALSE);
    g_signal_connect(view, "notify::title", G_CALLBACK(changed), NULL);
    g_signal_connect(view, "notify::uri", G_CALLBACK(changed), NULL);
    g_signal_connect(view, "decide-policy", G_CALLBACK(policy), NULL);
    gtk_box_pack_start(GTK_BOX(page), GTK_WIDGET(view), TRUE, TRUE, 0);
    gtk_widget_show(GTK_WIDGET(view));
}
void ui_show(int index, const unsigned char *url, size_t len, int reset) {
    gtk_widget_set_visible(home, !len);
    end_find();
    if (view && index != current)
        gtk_widget_hide(GTK_WIDGET(view));
    current = index;
    if (views->len <= (guint)index)
        g_ptr_array_set_size(views, index + 1);
    view = views->pdata[index];
    if (saver)
        suspend_others();
    g_autofree char *s = len ? g_strndup((const char *)url, len) : g_strdup("");
    if (view && reset) {
        gtk_entry_set_text(GTK_ENTRY(entry), s);
        gtk_widget_show(GTK_WIDGET(view));
        gtk_widget_grab_focus(GTK_WIDGET(view));
        changed(view, NULL, NULL);
    } else {
        gtk_entry_set_text(GTK_ENTRY(entry), s);
        if (!len) {
            gtk_entry_set_text(GTK_ENTRY(home_search), "");
            gtk_widget_grab_focus(home_search);
        }
        else {
            if (!view)
                create_view();
            gtk_widget_grab_focus(GTK_WIDGET(view));
            if (preparing && shield)
                g_object_set_data_full(G_OBJECT(view), "pending", g_strdup(s), g_free);
            else {
                g_object_set_data(G_OBJECT(view), "pending", NULL);
                wk.web_view_load_uri(view, s);
            }
        }
    }
    refresh_star();
}
void ui_row(int i, const unsigned char *text, size_t len, int selected) {
    char *s = g_strndup((const char *)text, len);
    GtkWidget *b = gtk_button_new();
    GtkWidget *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    gtk_container_add(GTK_CONTAINER(b), line);
    gboolean pinned = g_str_has_prefix(s, "◆  ");
    const char *name = pinned ? s + strlen("◆  ") : s;
    char initial[8] = {0};
    if (*name) g_unichar_to_utf8(g_unichar_toupper(g_utf8_get_char(name)), initial);
    GtkWidget *tile = gtk_label_new(*initial ? initial : "•");
    gtk_widget_set_size_request(tile, 24, 24);
    gtk_style_context_add_class(gtk_widget_get_style_context(tile), "tile");
    gtk_box_pack_start(GTK_BOX(line), tile, FALSE, FALSE, 0);
    gtk_widget_set_halign(line, GTK_ALIGN_FILL);
    GtkLabel *label = GTK_LABEL(gtk_label_new(s));
    gtk_box_pack_start(GTK_BOX(line), GTK_WIDGET(label), TRUE, TRUE, 0);
    gtk_widget_set_hexpand(GTK_WIDGET(label), TRUE);
    g_object_set_data(G_OBJECT(b), "title", label);
    gtk_widget_set_no_show_all(GTK_WIDGET(label), TRUE);
    sync_title(b, NULL);
    if (selected) gtk_style_context_add_class(gtk_widget_get_style_context(b), "current");
    gtk_label_set_xalign(label, 0);
    gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_END);
    gtk_button_set_relief(GTK_BUTTON(b), selected ? GTK_RELIEF_NORMAL : GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(b, s);
    g_signal_connect(b, "clicked", G_CALLBACK(clicked), GINT_TO_POINTER(100 + i));
    gtk_container_add(GTK_CONTAINER(rows), b);
    g_free(s);
}
static void remove_row(GtkWidget *w, gpointer data) { gtk_widget_destroy(w); }
void ui_command(int action) {
    if (action == 20) {
        g_key_file_unref(session);
        session = g_key_file_new();
        recorded = 0;
    }
    if (action == 21)
        session_save();
    if (action == 20)
        gtk_container_foreach(GTK_CONTAINER(rows), remove_row, NULL);
    if (action == 21)
        gtk_widget_show_all(rows);
    if (action == 22) {
        gtk_widget_error_bell(entry);
        focus_address();
    }
}

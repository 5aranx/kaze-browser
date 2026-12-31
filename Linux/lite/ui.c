#include <dlfcn.h>
#include <math.h>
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
#include "recovery.h"
// Automatic sleeping restores by URL. Never discard a POST result or a
// document whose committed request cannot be identified as a regular GET.
static gboolean reloadable_page(WebKitWebView *w) {
    Recovery *state=g_object_get_data(G_OBJECT(w),"recovery");
    return state && state->committed_get && library_url(wk.web_view_get_uri(w));
}
#include "filters.h"
#include "playback.h"
#include "privacy.h"
#include "sidebar.h"
#include "zen.h"
static void page_background(WebKitWebView *web);
static GtkWidget *star, *findbar, *query;
static void refresh_scripts(void) {
    for (guint i = 0; i < views->len; i++) {
        WebKitWebView *w = views->pdata[i];
        if (!w)
            continue;
        WebKitUserContentManager *m = wk.web_view_get_user_content_manager(w);
        wk.user_content_manager_remove_all_scripts(m);
        wk.user_content_manager_remove_all_style_sheets(m);
        playback_script(m);
        youtube_script(m);
        g_object_set_data(G_OBJECT(w),"zen-sheet",NULL);
        page_background(w);
        media_script(m);
        privacy_script(m);
        extensions_apply(m);
    }
}
static void refresh_star(void) {
    gtk_image_set_from_icon_name(
        GTK_IMAGE(gtk_button_get_image(GTK_BUTTON(star))),
        view && library_marked() ? "starred-symbolic" : "non-starred-symbolic", GTK_ICON_SIZE_MENU);
}
static void loaded(WebKitWebView *w, WebKitLoadEvent stage, gpointer unused) {
    if(stage==WEBKIT_LOAD_COMMITTED)g_object_set_data(G_OBJECT(w),"media",NULL);
    if(stage==WEBKIT_LOAD_STARTED || stage==WEBKIT_LOAD_REDIRECTED) set_filter(w);
    if (stage == WEBKIT_LOAD_FINISHED) {
        library_visit(w);
        static gboolean warmed;
        if(!warmed) {
            warmed=TRUE;
            schedule_trim();
        }
    }
    // URI/title notifications handle intermediate metadata. Rebuilding the
    // sidebar here also rewrites the session, so do that only at completion.
    if (w == view && (stage == WEBKIT_LOAD_COMMITTED || stage == WEBKIT_LOAD_FINISHED)) {
        refresh_star();
        if (stage == WEBKIT_LOAD_FINISHED) send_event(4);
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
static GtkWidget *menu_popup, *content_frame;
static const char *theme_switch_label(void) {
    return light ? "Switch to Dusk" : "Switch to Mist";
}
static gboolean supports_glass(void) {
    return rgba_available && gdk_screen_is_composited(gtk_widget_get_screen(window));
}
static gboolean glass_enabled(void) {
    return chrome_opacity<100 && supports_glass();
}
static int website_opacity;
static gboolean website_glass(void) {
    return transparent_sites && website_opacity<100 && supports_glass();
}
static void zen_sheet(WebKitWebView *web,const char *host,const char *css) {
    GObject *obj=G_OBJECT(web);
    WebKitUserStyleSheet *old=g_object_get_data(obj,"zen-sheet");
    if(old && css && !g_strcmp0(host,g_object_get_data(obj,"zen-host")))return;
    WebKitUserContentManager *manager=wk.web_view_get_user_content_manager(web);
    if(old){
        wk.user_content_manager_remove_style_sheet(manager,old);
        g_object_set_data(obj,"zen-sheet",NULL);
    }
    if(!css)return;
    g_autofree char *pattern=g_strdup_printf("*://%s/*",host);
    const char *allow[]={pattern,NULL};
    g_autofree char *style=g_strconcat(zen_variables,css,NULL);
    WebKitUserStyleSheet *sheet=wk.user_style_sheet_new(style,
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,WEBKIT_USER_STYLE_LEVEL_USER,allow,NULL);
    wk.user_content_manager_add_style_sheet(manager,sheet);
    g_object_set_data_full(obj,"zen-sheet",sheet,(GDestroyNotify)wk.user_style_sheet_unref);
    g_object_set_data_full(obj,"zen-host",g_strdup(host),g_free);
}
static void page_background(WebKitWebView *web) {
    g_autofree char *host=site_host(web);
    gboolean enabled=website_glass() && host &&
        !g_hash_table_contains(solid_hosts,host);
    GdkRGBA color={1,1,1,enabled?0:1};
    wk.web_view_set_background_color(web,&color);
    const char *profile=enabled?zen_profile(host):NULL;
    zen_sheet(web,host,profile);
    if(content_frame && (web==view || web==companion))
        gtk_widget_queue_draw(content_frame);
    if(!host || profile)return;
    // Only change large page surfaces. Preserve media, controls and text opacity.
    const char *reset="globalThis.kazeRestore?.();";
    // Only tint a complete document. Applying the fallback to the partially
    // parsed page can leave a second translucent background below the page.
    g_autofree char *script=g_strdup_printf(
        "(()=>{globalThis.kazeRestore?.();if(!document.body||document.readyState!=='complete')return;"
        "const saved=[],root=document.documentElement,body=document.body;"
        "function tint(el,value){const s=el.style;"
        "const old=s.backgroundColor,p=s.getPropertyPriority('background-color');"
        "s.setProperty('background-color',value,'important');"
        "saved.push([s,old,p,s.backgroundColor])}"
        "globalThis.kazeRestore=()=>{for(const [s,v,p,a] of saved)"
        "if(s.backgroundColor===a)s.setProperty('background-color',v,p);"
        "delete globalThis.kazeRestore};"
        "let base=null;const layers=[];"
        "function visit(el,depth){if(depth>6||layers.length>=24)return;"
        "const css=getComputedStyle(el);"
        "if(css.backgroundImage!=='none'||css.position==='fixed'||css.position==='sticky')return;"
        "const c=css.backgroundColor;"
        "if(c.startsWith('rgb(')){base=c;layers.push(el)}"
        "if(el===root){visit(body,1);return}"
        "for(const child of Array.from(el.children).slice(0,24)){"
        "if(!child.matches('div,main,section,article,ytd-app,ytd-page-manager,ytd-browse,shreddit-app'))continue;"
        "const r=child.getBoundingClientRect();"
        "if(r.width>=innerWidth*.60&&r.height>=innerHeight*.65)visit(child,depth+1)}}"
        "visit(root,0);"
        "if(!base)base=getComputedStyle(body).colorScheme==='dark'?'rgb(25, 27, 35)':'rgb(255, 255, 255)';"
        "const target=layers.at(-1)||root;"
        "for(const el of layers)if(el!==target)tint(el,'transparent');"
        "tint(target,base.replace('rgb(','rgba(').replace(')',','+(%d/100)+')'));})();",
        website_opacity);
    wk.web_view_evaluate_javascript(web,enabled?script:reset,-1,"kaze-glass",NULL,NULL,NULL,NULL);
}
static void page_glass_load(WebKitWebView *web,WebKitLoadEvent stage,gpointer unused){
    if(stage==WEBKIT_LOAD_COMMITTED || stage==WEBKIT_LOAD_FINISHED)page_background(web);
}
static const char *workspace_accent_css(void);
static void apply_palette(void) {
    static GtkCssProvider *provider;
    if (!provider) {
        provider=gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),
            GTK_STYLE_PROVIDER(provider),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION+1);
    }
    char opacity[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_dtostr(opacity,sizeof opacity,glass_enabled()?chrome_opacity/100.:1.);
    g_autofree char *css=g_strconcat(light ?
        "@define-color bg #dce5ef; @define-color fg #25334b; @define-color tint #d7cdec;"
        "@define-color field #f4f8ff; @define-color selected #ffffff; @define-color accent #5450a3;"
        "@define-color muted #53617a;" :
        "@define-color bg #23283b; @define-color fg #eef0fc; @define-color tint #403656;"
        "@define-color field #333a51; @define-color selected #494f71; @define-color accent #c1bcff;"
        "@define-color muted #c0c7df;",
        workspace_accent_css(),
        "@define-color line alpha(@fg,0.14); @define-color hover alpha(@accent,0.14);"
        "window,dialog,menu,popover,treeview,list,viewport,toolbar,headerbar,#kaze-tabs,#kaze-top,#kaze-toolbar,drawingarea "
        "{background:@bg;color:@fg;box-shadow:none;}"
        "label,image {color:inherit;text-shadow:none;-gtk-icon-shadow:none;}"
        "button,entry,menuitem,row {background:@bg;color:@fg;border:0;box-shadow:none;text-shadow:none;"
        "border-radius:22px;transition:background-color 150ms ease-out,color 150ms ease-out,box-shadow 150ms ease-out;}"
        "entry {background:@field;caret-color:@accent;border:1px solid @line;}"
        "entry placeholder {color:@muted;}"
        "entry:focus {box-shadow:inset 0 0 0 1px @accent;}"
        "selection {background:@accent;color:@bg;}"
        "treeview:selected,menuitem:hover,row:selected,button.current,button:checked {background:@selected;color:@fg;}"
        "button:hover,row:hover {background:@hover;}"
        "menu {padding:8px;border-radius:20px;border:1px solid @line;} menuitem {padding:9px 14px;}"
        "#kaze-top {padding:6px 10px;}"
        "#kaze-top button {padding:3px;min-height:26px;min-width:26px;border-radius:50%;}"
        "#kaze-address {background:@field;border:1px solid @line;border-radius:17px;padding:0 4px;}"
        "#kaze-address button,#kaze-address entry {background:transparent;}"
        "#kaze-address button:hover {background:@hover;}"
        "#kaze-address entry {min-height:30px;padding:0 9px;border:0;box-shadow:none;}"
        "#kaze-tabs button {padding:5px 9px;min-height:24px;min-width:24px;border-radius:17px;}"
        "#kaze-tabs .tile {font-weight:bold;border:0;box-shadow:none;}"
        "#kaze-tabs {background:linear-gradient(to bottom,@bg,@tint 68%,@bg);}"
        "#kaze-tabs button:not(:hover):not(.current):not(:checked) {background:transparent;}"
        "#kaze-tabs #new-tab {border:1px solid @line;padding:4px 8px;}"
        "#kaze-tabs viewport,#kaze-tabs scrolledwindow {background:transparent;}"
        "#kaze-tabs.floating {border-radius:24px;padding:6px 0 16px;border:1px solid @line;}"
        "#kaze-menu {background:@bg;border:1px solid @line;border-radius:24px;padding:8px;box-shadow:none;}"
        "#kaze-menu button {padding:8px 14px;border-radius:18px;}"
        "#kaze-menu button label {padding:0 4px;}"
        "#kaze-settings #settings-title {font-size:19px;font-weight:600;margin-bottom:8px;}"
        "#kaze-settings #settings-note {color:@muted;}"
        "#kaze-settings stackswitcher button,#kaze-settings row {padding:10px 14px;}"
        "#kaze-settings row:selected {color:@accent;background:@selected;}"
        "#kaze-settings checkbutton {color:@fg;padding:5px 0;}"
        "#kaze-settings button {padding:6px 14px;}"
        "#kaze-settings button.suggested-action {background:@accent;color:@bg;}"
        "#kaze-tabs button.current {background:@selected;font-weight:600;box-shadow:0 2px 5px alpha(#141b36,0.12);}"
        "#kaze-tabs button.current .tile {color:@accent;}"
        "#kaze-split > separator {min-width:6px;background:@bg;box-shadow:none;}"
        "#kaze-split > separator:hover {background:@accent;border-radius:3px;}"
        "#kaze-corner {background:transparent;}"
        "#kaze-shade {background:alpha(@bg,0.72);}"
        "#kaze-launch {background:@bg;color:@fg;border:1px solid @line;padding:16px;border-radius:30px;}"
        "#kaze-launch entry {font-size:18px;padding:10px 14px;border:0;box-shadow:none;}"
        "#kaze-launch list {border-top:1px solid @line;padding-top:6px;}"
        "#kaze-launch row {padding:11px 16px;border-radius:20px;}"
        "#kaze-launch > label {font-size:12px;}"
        "#kaze-home label {color:#26344b;}"
        "#kaze-home entry,#kaze-home button {background:alpha(@field,0.96);box-shadow:0 3px 12px alpha(#182037,0.15);}"
        "#kaze-home entry:focus {border-color:@accent;}"
        "#kaze-home button:hover {background:@selected;color:@accent;}"
        "scrollbar,scrollbar trough {background:transparent;} scrollbar slider {background:alpha(@fg,0.35);}"
        "window#kaze-window {background:alpha(@bg,",opacity,");}"
        "#kaze-toolbar,#kaze-top,#kaze-split > separator {background:transparent;}"
        "#kaze-toolbar button:not(:hover):not(:checked) {background:transparent;}"
        "#kaze-tabs {background:linear-gradient(to bottom,transparent,alpha(@tint,0.46) 65%,transparent);}"
        "#kaze-tabs.floating,#kaze-floating-top {background:alpha(@bg,",glass_enabled()?"0.94":"1",");}"
        "#kaze-address {background:alpha(@field,0.78);}"
        "#kaze-tabs button.current {background:alpha(@selected,0.86);}"
        "#kaze-split > separator:hover {background:@accent;}",NULL);
    g_autoptr(GError) error=NULL;
    if (!gtk_css_provider_load_from_data(provider,css,-1,&error)) g_warning("%s",error->message);
    gtk_widget_queue_draw(window);
    for(guint i=0;i<views->len;i++)
        if(views->pdata[i])page_background(views->pdata[i]);
}
static void compositor_changed(GtkWidget *widget,gpointer unused) {
    apply_palette();
}
static GtkWidget *theme_item,*block_item,*space_picker,*split_item;
static gboolean pair_next;
static GtkWidget *panes,*side_page;
static void transfer_page(GtkWidget *child,GtkWidget *parent) {
    g_object_ref(child);
    gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(child)),child);
    gtk_box_pack_start(GTK_BOX(parent),child,TRUE,TRUE,0);
    gtk_widget_show(child);
    g_object_unref(child);
}
#include "tools.h"
static void open_pair(void) {
    return_video();
    int width=gtk_widget_get_allocated_width(panes);
    gtk_widget_show(side_page);
    transfer_page(GTK_WIDGET(view),side_page);
    gtk_paned_set_position(GTK_PANED(panes),width/2);
}
static void end_pair(void) {
    pair_next=FALSE;
    if(companion) {
        GtkWidget *moved=gtk_widget_get_parent(GTK_WIDGET(companion))==side_page ?
            GTK_WIDGET(companion) : GTK_WIDGET(view);
        if (moved) transfer_page(moved,page);
        gtk_widget_hide(side_page);
        gtk_widget_hide(GTK_WIDGET(companion));
        g_object_set_data(G_OBJECT(companion),"idle",GSIZE_TO_POINTER(g_get_monotonic_time()));
        companion=NULL;
        schedule_sleep();
    }
    gtk_button_set_label(GTK_BUTTON(split_item),"Split with next tab");
}
void ui_command(int action);
static void toggle_pair(void) {
    if(companion) { end_pair(); if(saver) suspend_others(); }
    else if(view) send_event(33);
    else ui_command(34);
}
static void show_settings(void);
static void advanced_action(int id);
static void show_commands(void);
static void action(GtkWidget *widget, gpointer data) {
    int n = GPOINTER_TO_INT(data);
    switch (n) {
    case 22:case 23:case 24:case 25:case 26:case 27:case 28:case 29:case 35:
        advanced_action(n);break;
    case 36: show_commands();break;
    case 37: float_video();break;
    case 38: open_vault(FALSE);break;
    case 19: show_settings(); break;
    case 20: toggle_pair(); break;
    case 18:
        light=!light;
        apply_palette();
        gtk_button_set_label(GTK_BUTTON(widget),theme_switch_label());
        session_save();
        break;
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
    case 9: launch_mode("--guest"); break;
    case 21: privacy_panel(); break;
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
        saver = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));
        if (saver) {
            GtkWidget *confirm = gtk_message_dialog_new(
                GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
                GTK_BUTTONS_OK_CANCEL,
                "Unload idle background tabs when switching? Kaze protects detected edits and media, but other page state may be lost.");
            int response = gtk_dialog_run(GTK_DIALOG(confirm));
            gtk_widget_destroy(confirm);
            if (response != GTK_RESPONSE_OK) {
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(widget), FALSE);
                return;
            }
            suspend_others();
        }
        schedule_sleep();
        session_save();
        break;
    case 14:
        shield = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));
        refresh_scripts();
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
static void menu_action(GtkWidget *item,gpointer id) {
    gtk_popover_popdown(GTK_POPOVER(menu_popup));
    action(item,id);
}
static void menu_item(GtkWidget *menu, const char *label, int id) {
    gboolean toggle=id==13 || id==14;
    GtkWidget *item = toggle ? gtk_toggle_button_new_with_label(label) : gtk_button_new_with_label(label);
    if(id==18) theme_item=item;
    if(id==14) block_item=item;
    if(id==20) split_item=item;
    if (toggle)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(item), id == 13 ? saver : shield);
    g_signal_connect(item, toggle ? "toggled" : "clicked", G_CALLBACK(menu_action),
                     GINT_TO_POINTER(id));
    gtk_container_add(GTK_CONTAINER(menu),item);
}
static void add_menu(GtkWidget *bar) {
    GtkWidget *button = gtk_menu_button_new();
    gtk_button_set_image(GTK_BUTTON(button),
                         gtk_image_new_from_icon_name("open-menu-symbolic", GTK_ICON_SIZE_MENU));
    gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
    menu_popup=gtk_popover_new(button);
    gtk_widget_set_name(menu_popup,"kaze-menu");
    GtkWidget *menu = gtk_box_new(GTK_ORIENTATION_VERTICAL,2);
    GtkWidget *menu_scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(menu_scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(menu_scroll),410);
    gtk_container_add(GTK_CONTAINER(menu_popup),menu_scroll);
    gtk_container_add(GTK_CONTAINER(menu_scroll),menu);
    gtk_widget_show_all(menu_scroll);
    menu_item(menu,theme_switch_label(),18);
    menu_item(menu,"Privacy and windows",21);
    menu_item(menu,"Kaze Command    Ctrl+K",36);
    menu_item(menu,"Customize Kaze",35);
    menu_item(menu,"Task manager",22);
    menu_item(menu,"New workspace",23);
    menu_item(menu,"Settings    Ctrl+,",19);
    menu_item(menu,"Split with next tab",20);
    menu_item(menu,"Picture in picture    Ctrl+Shift+P",37);
    menu_item(menu,"Password manager",38);
    menu_item(menu, "New guest window    Ctrl+Shift+N", 9);
    menu_item(menu, "Pin / unpin tab", 6);
    menu_item(menu, "Reopen tab    Ctrl+Shift+T", 7);
    menu_item(menu, "Bookmarks    Ctrl+Shift+O", 2);
    menu_item(menu, "History    Ctrl+Y", 3);
    menu_item(menu, "Downloads    Ctrl+J", 4);
    menu_item(menu, "Find in page    Ctrl+F", 8);
    if (!private_mode)
        menu_item(menu, "Extensions", 5);
    menu_item(menu, "Block ads and trackers", 14);
    menu_item(menu, "Memory saver · unload other tabs", 13);
    gtk_widget_show_all(menu);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(button), menu_popup);
    gtk_container_add(GTK_CONTAINER(bar), button);
}
static void clicked(GtkWidget *w, gpointer data) { send_event(GPOINTER_TO_INT(data)); }
static void quit(GtkWidget *w, gpointer data) { send_event(0); }
static void changed(WebKitWebView *w, GParamSpec *p, gpointer data) {
    if(p && !strcmp(p->name,"uri")) set_filter(w);
    if (w != view)
        return;
    const char *uri = wk.web_view_get_uri(w);
    if (uri && !gtk_widget_has_focus(entry) && strcmp(gtk_entry_get_text(GTK_ENTRY(entry)),uri))
        gtk_entry_set_text(GTK_ENTRY(entry), uri);
    if (p && strcmp(p->name,"favicon")) {
        g_autofree char *url=tab_value(current,"url"), *title=tab_value(current,"title");
        const char *new_title=wk.web_view_get_title(w);
        if (!g_strcmp0(uri,url) && !g_strcmp0(new_title ? new_title : "",title)) return;
    }
    send_event(4);
}
static gboolean peek_link(gpointer data);
static WebKitWebView *preview;
static void finish_peek(GtkWidget *,gpointer);
static gboolean close_preview_idle(gpointer data){if(preview){finish_peek(NULL,NULL);send_event(8);}return FALSE;}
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
    gboolean auto_peek=FALSE;
    if(external_peek && w==view && ui_restore(current) && !wk.navigation_action_get_modifiers(a)){
        g_autofree char *host=site_host(w);
        g_autoptr(GUri) target=g_uri_parse(url,G_URI_FLAGS_ENCODED,NULL);
        auto_peek=target && host && g_uri_get_host(target) && g_ascii_strcasecmp(host,g_uri_get_host(target));
    }
    if (w==view && !preview && wk.navigation_action_is_user_gesture(a) &&
        wk.navigation_action_get_navigation_type(a)==WEBKIT_NAVIGATION_TYPE_LINK_CLICKED &&
        (auto_peek || (wk.navigation_action_get_modifiers(a)&peek_mask)) &&
        (g_str_has_prefix(url,"https://") || g_str_has_prefix(url,"http://"))) {
        g_idle_add_full(G_PRIORITY_DEFAULT_IDLE,peek_link,g_strdup(url),g_free);
        wk.policy_decision_ignore(d);
        return TRUE;
    }
    gboolean new_tab = kind == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION ||
                       wk.navigation_action_get_mouse_button(a) == 2 ||
                       (wk.navigation_action_get_mouse_button(a) == 1 &&
                        (wk.navigation_action_get_modifiers(a) & GDK_CONTROL_MASK));
    if (new_tab && wk.navigation_action_is_user_gesture(a) &&
        (g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://"))) {
        g_free(popup);
        popup = g_strdup(url);
        if(w==preview)g_idle_add(close_preview_idle,NULL);
        else send_event(8);
    }
    if (insecure(url) && !new_tab) {
        refused++;
        wk.policy_decision_ignore(d);
        return TRUE;
    }
    if (new_tab || !(g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://") ||
                     g_str_equal(url, "about:blank"))) {
        wk.policy_decision_ignore(d);
        return TRUE;
    }
    return FALSE;
}
static GtkWidget *top_slot, *toolbar, *top_slide, *top_edge, *top_panel;
static GtkWidget *corners[4],*second_bar;
static guint top_timer;
static gboolean top_hover;
static gboolean update_top(gpointer unused) {
    top_timer = 0;
    gtk_revealer_set_reveal_child(GTK_REVEALER(top_slide),
        auto_hide && (top_hover || gtk_widget_is_focus(entry) || gtk_widget_get_visible(menu_popup)));
    return G_SOURCE_REMOVE;
}
static void menu_hidden(GtkWidget *widget,gpointer unused) {
    if (auto_hide && !top_timer) top_timer=g_timeout_add(300,update_top,NULL);
}
static gboolean top_crossing(GtkWidget *widget, GdkEventCrossing *event, gpointer unused) {
    if (!auto_hide || event->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    top_hover = event->type == GDK_ENTER_NOTIFY;
    if (top_timer) g_source_remove(top_timer);
    top_timer = g_timeout_add(top_hover ? 85 : 300, update_top, NULL);
    return FALSE;
}
// Equal-width control groups leave a centered slot even with asymmetric buttons.
static gboolean place_address(GtkOverlay *slot,GtkWidget *child,GdkRectangle *rect,gpointer data) {
    int available=gtk_widget_get_allocated_width(GTK_WIDGET(slot));
    int target=MIN(640,gtk_widget_get_allocated_width(toolbar)/2);
    int inset=MAX(0,(available-target)/2);
    *rect=(GdkRectangle){inset,0,available-2*inset,gtk_widget_get_allocated_height(GTK_WIDGET(slot))};
    return TRUE;
}
static void address_focus(GObject *obj, GParamSpec *spec, gpointer unused) {
    gtk_entry_set_alignment(GTK_ENTRY(entry),gtk_widget_is_focus(entry)?0.0:0.5);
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
static GtkListBox *results;
static GtkWidget *result_scroll;
static gboolean commands, filling,editing_address;
static char *typed;
static void update_results(GtkEditable *field, gpointer unused);
static GWeakRef previous_focus;
static gboolean motion_enabled(void) {
    if(reduce_motion) return FALSE;
    gboolean enabled=TRUE;
    g_object_get(gtk_widget_get_settings(window),"gtk-enable-animations",&enabled,NULL);
    return enabled;
}
static gint64 launch_start;
static guint launch_tick;
static gboolean fade_in(GtkWidget *widget,GdkFrameClock *clock,gpointer unused) {
    double t=CLAMP((gdk_frame_clock_get_frame_time(clock)-launch_start)/(1850.*speed),0.,1.);
    double alpha=1-(1-t)*(1-t)*(1-t);
    gtk_widget_set_opacity(launcher,alpha);
    gtk_widget_set_opacity(shade,alpha);
    if(t>=1) launch_tick=0;
    return t<1;
}
static void close_launcher(void) {
    if(launch_tick) gtk_widget_remove_tick_callback(window,launch_tick);
    launch_tick=0;
    gtk_widget_hide(launcher);
    gtk_widget_hide(shade);
    g_autoptr(GtkWidget) target = g_weak_ref_get(&previous_focus);
    if (target && gtk_widget_get_mapped(target)) gtk_widget_grab_focus(target);
    gtk_entry_set_text(GTK_ENTRY(launch_field), "");
}
static void show_launcher(GtkWidget *button, gpointer unused) {
    editing_address=FALSE;
    if (!gtk_widget_get_visible(launcher)) {
        commands = FALSE;
        g_weak_ref_set(&previous_focus, gtk_window_get_focus(GTK_WINDOW(window)));
        gtk_widget_show(shade);
        gtk_widget_show_all(launcher);
        launch_start=g_get_monotonic_time();
        gboolean animate=motion_enabled();
        gtk_widget_set_opacity(launcher,animate ? 0 : 1);
        gtk_widget_set_opacity(shade,animate ? 0 : 1);
        if (animate) launch_tick=gtk_widget_add_tick_callback(window,fade_in,NULL,NULL);
        update_results(GTK_EDITABLE(launch_field),NULL);
    }
    gtk_widget_grab_focus(launch_field);
    gtk_editable_select_region(GTK_EDITABLE(launch_field),0,-1);
}
static void show_commands(void){
    show_launcher(NULL,NULL);
    commands=TRUE;
    update_results(GTK_EDITABLE(launch_field),NULL);
}
static gboolean cancel_launcher(GtkWidget *widget, GdkEventButton *e, gpointer unused) {
    close_launcher();
    return TRUE;
}
static void launch_tab(GtkEntry *field, gpointer unused) {
    GtkListBoxRow *row = gtk_list_box_get_selected_row(results);
    if (!row) return;
    int command = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row),"command"));
    g_autofree char *text = g_strdup(g_object_get_data(G_OBJECT(row),"value"));
    close_launcher();
    if(command>=100) send_event(command);
    else if (command) action(NULL,GINT_TO_POINTER(command));
    else if (editing_address && *g_strstrip(text)) {
        gtk_entry_set_text(GTK_ENTRY(entry),text);
        send_event(1);
    } else if (*g_strstrip(text)) open_url(text);
    else send_event(2);
}
static void add_result(const char *icon,const char *title,const char *detail,const char *value,int command) {
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,10);
    gtk_container_add(GTK_CONTAINER(row),line);
    gtk_container_add(GTK_CONTAINER(line),gtk_image_new_from_icon_name(icon,GTK_ICON_SIZE_MENU));
    GtkWidget *name = gtk_label_new(title);
    gtk_label_set_ellipsize(GTK_LABEL(name),PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(name),0);
    gtk_box_pack_start(GTK_BOX(line),name,TRUE,TRUE,0);
    GtkWidget *hint = gtk_label_new(detail);
    gtk_label_set_ellipsize(GTK_LABEL(hint),PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(hint),32);
    gtk_widget_set_opacity(hint,.68);
    gtk_container_add(GTK_CONTAINER(line),hint);
    g_object_set_data_full(G_OBJECT(row),"value",g_strdup(value),g_free);
    g_object_set_data(G_OBJECT(row),"command",GINT_TO_POINTER(command));
    gtk_container_add(GTK_CONTAINER(results),row);
}
static void clear_result(GtkWidget *row,gpointer unused) { gtk_widget_destroy(row); }
static void update_results(GtkEditable *field,gpointer unused) {
    if (filling || !gtk_widget_get_visible(launcher)) return;
    gtk_container_foreach(GTK_CONTAINER(results),clear_result,NULL);
    g_free(typed);
    typed = g_strdup(gtk_entry_get_text(GTK_ENTRY(field)));
    g_autofree char *term = g_utf8_casefold(typed,-1);
    g_strstrip(term);
    g_auto(GStrv) terms=search_terms(term);
    gtk_entry_set_placeholder_text(GTK_ENTRY(field),commands ? "Search commands" :
        private_mode ? "Private tab — Search or enter an address" : "Search or enter an address");
    gtk_entry_set_icon_from_icon_name(GTK_ENTRY(field),GTK_ENTRY_ICON_PRIMARY,
        commands ? "utilities-terminal-symbolic" : "edit-find-symbolic");
    if (commands) {
        const char *names[] = {"New blank tab","Bookmarks","History","Downloads","Extensions","Reopen closed tab","Task manager","New workspace","Rename workspace","Ghost workspace","Reader mode","Wind mode","Feather mode","Settings","Privacy","Split view","Group tabs by site","Customize Kaze"};
        int ids[] = {0,2,3,4,5,7,22,23,24,25,26,27,28,19,21,20,29,35};
        int shown=0;
        for (guint i=0;i<G_N_ELEMENTS(ids) && shown<6;i++) {
            g_autofree char *lower = g_utf8_casefold(names[i],-1);
            if (contains_terms(lower,terms)) {add_result("go-next-symbolic",names[i],"Command","",ids[i]);shown++;}
        }
    } else {
        int n=0;
        if (*term) {
            gboolean url = !strchr(term,' ') && (strchr(term,'.') || strstr(term,"://") || g_str_has_prefix(term,"localhost"));
            add_result(url ? "web-browser-symbolic":"edit-find-symbolic",typed,
                       url ? "Visit" : "Search Google",typed,0);
            n++;
        }
        for(int i=0;*term && i<recorded && n<4;i++){
            g_autofree char *url=tab_value(i,"url"),*title=tab_value(i,"title"),*alias=tab_value(i,"alias");
            const char *name=alias?alias:title && *title?title:url;
            if(!name)continue;
            g_autofree char *text=g_strconcat(name," ",url?url:"",NULL);
            g_autofree char *lower=g_utf8_casefold(text,-1);
            if(contains_terms(lower,terms)){add_result("go-next-symbolic",name,"Switch to tab","",100+i);n++;}
        }
        GtkTreeModel *model = GTK_TREE_MODEL(library);
        GtkTreeIter it;
        for (gboolean ok=gtk_tree_model_get_iter_first(model,&it);ok && n<6;ok=gtk_tree_model_iter_next(model,&it)) {
            if (!library_match(model,&it,terms)) continue;
            g_autofree char *url=NULL,*title=NULL;
            gboolean book;
            gtk_tree_model_get(model,&it,LIB_URL,&url,LIB_TITLE,&title,LIB_BOOK,&book,-1);
            add_result(book ? "starred-symbolic":"document-open-recent-symbolic",title,url,url,0);
            n++;
        }
        if (!*term) add_result("list-add-symbolic","New blank tab","Fuji","",0);
    }
    gtk_widget_show_all(GTK_WIDGET(results));
    GtkListBoxRow *first=gtk_list_box_get_row_at_index(results,0);
    if (first) gtk_list_box_select_row(results,first);
}
static void choose_result(GtkListBox *list,GtkListBoxRow *row,gpointer unused) {
    gtk_list_box_select_row(list,row);
    launch_tab(GTK_ENTRY(launch_field),NULL);
}
static void move_result(int step) {
    GtkListBoxRow *row=gtk_list_box_get_selected_row(results);
    if (!row) return;
    int index=gtk_list_box_row_get_index(row)+step;
    GtkListBoxRow *next=index<0 ? NULL : gtk_list_box_get_row_at_index(results,index);
    if (!next) {
        GList *items=gtk_container_get_children(GTK_CONTAINER(results));
        next=step>0 ? items->data : g_list_last(items)->data;
        g_list_free(items);
    }
    gtk_list_box_select_row(results,next);
    GtkAllocation pos;
    gtk_widget_get_allocation(GTK_WIDGET(next),&pos);
    gtk_adjustment_clamp_page(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(result_scroll)),
                              pos.y,pos.y+pos.height);
    if (!commands && *typed) {
        filling=TRUE;
        gtk_entry_set_text(GTK_ENTRY(launch_field),g_object_get_data(G_OBJECT(next),"value"));
        gtk_editable_set_position(GTK_EDITABLE(launch_field),-1);
        filling=FALSE;
    }
}
static void size_launcher(GtkWidget *widget, GtkAllocation *a, gpointer unused) {
    int width = CLAMP(a->width-40, 200, 720), old;
    gtk_widget_get_size_request(launcher,&old,NULL);
    if (width != old) gtk_widget_set_size_request(launcher,width,-1);
    int height=CLAMP(a->height-158,56,320);
    if (gtk_scrolled_window_get_max_content_height(GTK_SCROLLED_WINDOW(result_scroll))!=height)
        gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(result_scroll),height);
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
    results=GTK_LIST_BOX(gtk_list_box_new());
    GtkWidget *scroll=result_scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll),TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll),280);
    gtk_container_add(GTK_CONTAINER(scroll),GTK_WIDGET(results));
    gtk_list_box_set_placeholder(results,gtk_label_new("No matching commands"));
    gtk_container_add(GTK_CONTAINER(launcher),scroll);
    g_signal_connect(results,"row-activated",G_CALLBACK(choose_result),NULL);
    g_signal_connect(launch_field,"changed",G_CALLBACK(update_results),NULL);
    gtk_container_add(GTK_CONTAINER(launcher),gtk_label_new("Tab   Commands       ·       ↑ ↓   Navigate       ·       Esc   Close"));
}
static void toggle_tabs(GtkButton *, gpointer);
static void toggle_hide(GtkButton *, gpointer);
static gboolean key(GtkWidget *w, GdkEventKey *e, gpointer data) {
    guint k = gdk_keyval_to_lower(e->keyval);
    if(k==GDK_KEY_p && (e->state&gtk_accelerator_get_default_mod_mask())==(GDK_CONTROL_MASK|GDK_SHIFT_MASK)){
        float_video();
        return TRUE;
    }
    if(preview){
        if(k==GDK_KEY_Escape || (k==GDK_KEY_w && (e->state&GDK_CONTROL_MASK))){
            finish_peek(NULL,NULL);
            return TRUE;
        }
        return FALSE;
    }
    if(!gtk_widget_get_visible(launcher))for(int i=0;i<4;i++){
        if(!accelerators[i] || !*accelerators[i])continue;
        guint code; GdkModifierType mods;
        gtk_accelerator_parse(accelerators[i],&code,&mods);
        if(k==code && (e->state&gtk_accelerator_get_default_mod_mask())==mods){
            if(i==0)show_launcher(NULL,NULL);
            else if(i==1)toggle_pair();
            else advanced_action(i==2?27:26);
            return TRUE;
        }
    }
    if (gtk_widget_get_visible(launcher)) {
        if (k == GDK_KEY_Escape) { close_launcher(); return TRUE; }
        if (k == GDK_KEY_Up || k == GDK_KEY_Down) {
            move_result(k == GDK_KEY_Up ? -1 : 1);
            return TRUE;
        }
        if (k == GDK_KEY_Tab || k == GDK_KEY_ISO_Left_Tab) {
            commands=!commands;
            gtk_entry_set_text(GTK_ENTRY(launch_field),"");
            update_results(GTK_EDITABLE(launch_field),NULL);
            return TRUE;
        }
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
        case GDK_KEY_comma: show_settings(); break;
        case GDK_KEY_1: case GDK_KEY_2: case GDK_KEY_3:
            send_event(30+k-GDK_KEY_1);
            break;
        case GDK_KEY_s:
            if(e->state&GDK_SHIFT_MASK) toggle_pair();
            else if (e->state & GDK_MOD1_MASK) toggle_hide(NULL, NULL);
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
        case GDK_KEY_k:
            if(e->state&GDK_MOD1_MASK)open_vault(TRUE);
            else show_commands();
            break;
        case GDK_KEY_l:
            if(e->state&GDK_SHIFT_MASK){
                show_launcher(NULL,NULL);
                editing_address=TRUE;
                gtk_entry_set_text(GTK_ENTRY(launch_field),gtk_entry_get_text(GTK_ENTRY(entry)));
                gtk_editable_select_region(GTK_EDITABLE(launch_field),0,-1);
            } else focus_address();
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
static GtkWidget *rail_symbol;
static gboolean draw_layout(GtkWidget *icon, cairo_t *cr, gpointer data) {
    GdkRGBA ink;
    GtkWidget *button = gtk_widget_get_parent(icon);
    gtk_style_context_get_color(gtk_widget_get_style_context(button),
                                gtk_widget_get_state_flags(button), &ink);
    gdk_cairo_set_source_rgba(cr, &ink);
    cairo_translate(cr, (gtk_widget_get_allocated_width(icon)-18)/2,
                        (gtk_widget_get_allocated_height(icon)-18)/2);
    cairo_set_line_width(cr, 1.6);
    cairo_arc(cr, 13.5, 5.5, 3.5, -G_PI_2, 0);
    cairo_arc(cr, 13.5, 12.5, 3.5, 0, G_PI_2);
    cairo_arc(cr, 4.5, 12.5, 3.5, G_PI_2, G_PI);
    cairo_arc(cr, 4.5, 5.5, 3.5, G_PI, 3*G_PI_2);
    cairo_close_path(cr);
    double divider = icon == rail_symbol ? (right_rail ? 11.5 : 6.5) : 9;
    cairo_move_to(cr, divider, 2);
    cairo_line_to(cr, divider, 16);
    cairo_stroke(cr);
    return TRUE;
}
static void tool(GtkWidget *bar, const char *icon, const char *tip, GCallback cb, int id) {
    GtkWidget *b;
    if (g_str_equal(icon,"kaze-sidebar") || g_str_equal(icon,"kaze-split")) {
        b = gtk_button_new();
        GtkWidget *symbol = gtk_drawing_area_new();
        if (g_str_equal(icon,"kaze-sidebar")) rail_symbol = symbol;
        gtk_widget_set_size_request(symbol,18,18);
        gtk_widget_set_halign(symbol,GTK_ALIGN_CENTER);
        gtk_widget_set_valign(symbol,GTK_ALIGN_CENTER);
        g_signal_connect(symbol,"draw",G_CALLBACK(draw_layout),NULL);
        gtk_container_add(GTK_CONTAINER(b),symbol);
        atk_object_set_name(gtk_widget_get_accessible(b),tip);
    } else b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(b, tip);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    g_signal_connect(b, "clicked", cb, GINT_TO_POINTER(id));
    gtk_container_add(GTK_CONTAINER(bar), b);
}
#include "home.h"
static GtkWidget *split, *fold, *new_button, *compact_new;
static GtkWidget *rail, *edge, *panel;
#include "preferences.h"
#include "advanced.h"
#include "drawer.h"
static guint slide_tick;
static void sync_title(GtkWidget *button, gpointer unused) {
    GtkWidget *title = g_object_get_data(G_OBJECT(button), "title");
    if (title) {
        gtk_widget_set_visible(title, auto_hide || !compact);
        gtk_widget_set_halign(gtk_widget_get_parent(title),
            compact && !auto_hide ? GTK_ALIGN_CENTER : GTK_ALIGN_FILL);
        double fraction=(gtk_paned_get_position(GTK_PANED(split))-139)/60.;
        gtk_widget_set_opacity(title,auto_hide || !slide_tick ? 1 : CLAMP(fraction,0.,1.));
    }
}
static int slide_from,slide_to;
static gint64 slide_start,slide_duration;
static gboolean slide_frame(GtkWidget *widget,GdkFrameClock *clock,gpointer unused) {
    double t=CLAMP((gdk_frame_clock_get_frame_time(clock)-slide_start)/(double)slide_duration,0.,1.);
    double ease=1.-(1.-t)*(1.-t)*(1.-t);
    int width=(int)(slide_from+(slide_to-slide_from)*ease+.5);
    if(width!=gtk_paned_get_position(GTK_PANED(split)))
        gtk_paned_set_position(GTK_PANED(split),width);
    if (t<1) return G_SOURCE_CONTINUE;
    slide_tick=0;
    gtk_widget_set_opacity(space_picker,1);
    gtk_widget_set_opacity(new_button,1);
    gtk_container_foreach(GTK_CONTAINER(rows),sync_title,NULL);
    if (recorded) session_save();
    return G_SOURCE_REMOVE;
}
static void stop_slide(void) {
    if (!slide_tick)return;
    gtk_widget_remove_tick_callback(split,slide_tick);
    slide_tick=0;
    gtk_widget_set_opacity(space_picker,1);
    gtk_widget_set_opacity(new_button,1);
    gtk_container_foreach(GTK_CONTAINER(rows),sync_title,NULL);
}
static gboolean grab_divider(GtkWidget *widget,GdkEventButton *event,gpointer unused) {
    stop_slide();
    return FALSE;
}
static void resize_tabs(GObject *obj, GParamSpec *spec, gpointer unused) {
    if (auto_hide) return;
    int width = gtk_paned_get_position(GTK_PANED(split));
    if (width >= 140 && !slide_tick)
        expanded_width = width;
    gboolean old=compact;
    compact = width < 140;
    gtk_widget_set_visible(compact_new,compact);
    gtk_widget_set_visible(new_button,!compact);
    gtk_widget_set_visible(space_picker,!compact);
    double alpha=slide_tick ? CLAMP((width-140)/60.,0.,1.) : 1;
    gtk_widget_set_opacity(space_picker,alpha);
    gtk_widget_set_opacity(new_button,alpha);
    if(old==compact && (!slide_tick || compact))return;
    gtk_container_foreach(GTK_CONTAINER(rows), sync_title, NULL);
    if (old==compact) return;
    if (closed_folders) send_event(4);
    fold_indicator();
}
static void toggle_hide(GtkButton *button, gpointer unused) {
    stop_slide();
    cancel_hover();
    move_drawer(FALSE,FALSE);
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
    gtk_widget_set_visible(space_picker,hide || !compact);
    g_object_unref(rail);
    auto_hide = hide;
    position_rail();
    gtk_widget_set_margin_top(content_frame,hide ? 10 : 0);
    GtkStyleContext *style=gtk_widget_get_style_context(rail);
    if (hide) gtk_style_context_add_class(style,"floating");
    else gtk_style_context_remove_class(style,"floating");
    gtk_widget_set_visible(edge, hide);
    if(hide)gtk_widget_show(rail);
    gtk_widget_set_visible(compact_new,!hide && compact);

    gtk_widget_set_visible(new_button,hide || !compact);
    if (closed_folders) send_event(4);
    gtk_container_foreach(GTK_CONTAINER(rows), sync_title, NULL);
    if (!hide) gtk_paned_set_position(GTK_PANED(split), compact ? 60 : expanded_width);
    if (recorded) session_save();
}
static void toggle_tabs(GtkButton *button, gpointer unused) {
    if (auto_hide) {
        toggle_hide(NULL, NULL);
        return;
    }
    gboolean expand=slide_tick ? slide_to==60 : compact;
    slide_from=gtk_paned_get_position(GTK_PANED(split));
    slide_to=expand ? expanded_width : 60;
    if (slide_from!=slide_to && motion_enabled() && gtk_widget_get_mapped(split)) {
        // A direction reversal only has to travel the remaining distance.
        double distance=abs(slide_to-slide_from)/(double)MAX(1,expanded_width-60);
        slide_duration=(gint64)(2100.*speed*CLAMP(distance,.35,1.));
        slide_start=g_get_monotonic_time();
        // Reverse in place so labels and controls retain the last frame's alpha.
        if(!slide_tick)slide_tick=gtk_widget_add_tick_callback(split,slide_frame,NULL,NULL);
        return;
    }
    stop_slide();
    gtk_paned_set_position(GTK_PANED(split),slide_to);
    if (recorded) session_save();
}
// Small pass-through corner masks keep the WebKit surface rectangular for input.
// The toolbar overlays the page. Keep the mask windows fixed and draw the
// curve at the exposed edge, even while the revealer is reversing direction.
static int exposed_top(void) {
    int x,y;
    if (!auto_hide || !gtk_widget_get_mapped(top_slide) ||
        !gtk_widget_get_mapped(top_panel) ||
        !gtk_widget_translate_coordinates(top_slide,content_frame,0,
            gtk_widget_get_allocated_height(top_slide),&x,&y))
        return 0;
    return MAX(0,y);
}
static void invalidate_curves(GtkWidget *widget,gpointer unused) {
    for(int i=0;i<2;i++) gtk_widget_queue_draw(corners[i]);
}
static void toolbar_allocated(GtkWidget *widget,GtkAllocation *bounds,gpointer unused) {
    invalidate_curves(widget,NULL);
}
static gboolean paint_corner(GtkWidget *widget,cairo_t *cr,gpointer data) {
    int corner=GPOINTER_TO_INT(data);
    // A clear site already reveals the window. Painting a second surface
    // over it leaves a visible wedge on composited desktops.
    WebKitWebView *pane=view;
    if(companion && view) {
        gboolean left=gtk_widget_get_parent(GTK_WIDGET(view))==side_page;
        if(left==(corner&1))pane=companion;
    }
    if(pane && gtk_widget_get_visible(GTK_WIDGET(pane)) &&
       g_object_get_data(G_OBJECT(pane),"zen-sheet"))return FALSE;
    double r=gtk_widget_get_allocated_width(widget);
    if (corner<2) cairo_translate(cr,0,exposed_top());
    if (corner&1) { cairo_translate(cr,r,0); cairo_scale(cr,-1,1); }
    if (corner&2) { cairo_translate(cr,0,r); cairo_scale(cr,1,-1); }
    GdkRGBA chrome;
    if (!gtk_style_context_lookup_color(gtk_widget_get_style_context(widget),"bg",&chrome))
        return FALSE;
    // Replace the page pixels with the same translucent surface as the
    // window. Blending over the page would leave darker curved wedges.
    chrome.alpha=glass_enabled()?chrome_opacity/100.:1.;
    cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
    gdk_cairo_set_source_rgba(cr,&chrome);
    cairo_move_to(cr,0,0);
    cairo_arc(cr,r,r,r,G_PI,1.5*G_PI);
    cairo_close_path(cr);
    cairo_fill(cr);
    return FALSE;
}
// Replace the backing surface instead of fading WebKit. Text and video stay
// opaque, and an opaque toolbar can coexist with a translucent website.
static gboolean paint_website_backing(GtkWidget *frame,cairo_t *cr,gpointer data) {
    if(!view || website_opacity==chrome_opacity || !website_glass())return FALSE;
    GdkRGBA bg;
    if(!gtk_style_context_lookup_color(gtk_widget_get_style_context(frame),"bg",&bg))return FALSE;
    bg.alpha=website_opacity/100.;
    cairo_save(cr);
    cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
    gdk_cairo_set_source_rgba(cr,&bg);
    cairo_rectangle(cr,0,0,gtk_widget_get_allocated_width(frame),gtk_widget_get_allocated_height(frame));
    cairo_fill(cr);
    cairo_restore(cr);
    return FALSE;
}
static GtkWidget *page_frame(void) {
    GtkWidget *frame=gtk_overlay_new();
    g_signal_connect(frame,"draw",G_CALLBACK(paint_website_backing),NULL);
    panes=gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_name(panes,"kaze-split");
    gtk_paned_set_wide_handle(GTK_PANED(panes),TRUE);
    side_page=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    gtk_widget_set_no_show_all(side_page,TRUE);
    gtk_widget_set_size_request(side_page,240,-1);
    gtk_paned_pack1(GTK_PANED(panes),side_page,TRUE,FALSE);
    gtk_paned_pack2(GTK_PANED(panes),page,TRUE,FALSE);
    gtk_container_add(GTK_CONTAINER(frame),panes);
    gtk_widget_set_margin_end(frame,10);
    gtk_widget_set_margin_bottom(frame,10);
    for(int i=0;i<4;i++) {
        GtkWidget *corner=gtk_drawing_area_new();
        corners[i]=corner;
        gtk_widget_set_name(corner,"kaze-corner");
        gtk_widget_set_size_request(corner,26,26);
        gtk_widget_set_halign(corner,i&1 ? GTK_ALIGN_END : GTK_ALIGN_START);
        gtk_widget_set_valign(corner,i&2 ? GTK_ALIGN_END : GTK_ALIGN_FILL);
        gtk_overlay_add_overlay(GTK_OVERLAY(frame),corner);
        gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(frame),corner,TRUE);
        g_signal_connect(corner,"draw",G_CALLBACK(paint_corner),GINT_TO_POINTER(i));
    }
    return frame;
}
static cairo_status_t read_icon(void *data,unsigned char *out,unsigned int n) {
    unsigned int *pos=data;
    if(n>kaze_icon_png_len-*pos) return CAIRO_STATUS_READ_ERROR;
    memcpy(out,kaze_icon_png+*pos,n);
    *pos+=n;
    return CAIRO_STATUS_SUCCESS;
}
static void install_icon(void) {
    unsigned int pos=0;
    cairo_surface_t *image=cairo_image_surface_create_from_png_stream(read_icon,&pos);
    if(cairo_surface_status(image)==CAIRO_STATUS_SUCCESS) {
        g_autoptr(GdkPixbuf) icon=gdk_pixbuf_get_from_surface(image,0,0,
            cairo_image_surface_get_width(image),cairo_image_surface_get_height(image));
        if(icon) gtk_window_set_default_icon(icon);
    }
    cairo_surface_destroy(image);
}
void ui_start(int priv) {
    // Leave graphics selection to GTK and WebKit. Forcing software rendering
    // here caused the WebKit content process to abort during video playback.
    // Prefer libav for software VP9 playback. Keep primary-ranked hardware
    // decoders ahead of both, retain libvpx as fallback and respect overrides.
    g_setenv("GST_PLUGIN_FEATURE_RANK", "avdec_vp9:255,vp9dec:254", FALSE);
    // On small CPUs, leave capacity for the decoder and compositor. Keep
    // the baseline and DFG JITs, skip the most expensive compilation tier,
    // and reduce heap growth without imposing a hard cap or forcing GC.
    // Apply before GTK starts threads. Explicit runtime options win.
    if (g_get_num_processors() <= 4 && !g_getenv("KAZE_SYSTEM_JS")) {
        // Bound concurrent compiler and garbage collector workers on small
        // machines. Keep both concurrent subsystems available during playback.
        g_setenv("JSC_numberOfGCMarkers", "2", FALSE);
        g_setenv("JSC_numberOfBaselineCompilerThreads", "1", FALSE);
        g_setenv("JSC_numberOfDFGCompilerThreads", "1", FALSE);
        g_setenv("JSC_minNumberOfWorklistThreads", "1", FALSE);
        g_setenv("JSC_maxNumberOfWorklistThreads", "1", FALSE);
        g_setenv("JSC_useFTLJIT", "false", FALSE);
        g_setenv("JSC_smallHeapGrowthFactor", "1.6", FALSE);
        g_setenv("JSC_mediumHeapGrowthFactor", "1.4", FALSE);
    }
    select_mode(priv);
    g_autofree char *executable=g_file_read_link("/proc/self/exe",NULL);
    g_set_prgname(executable && g_str_has_suffix(executable,"/kaze-browser") ? "kaze-browser" : "kaze");
    g_set_application_name("Kaze");
    gtk_init(NULL, NULL);
    install_icon();
    session_init();
    prefer_avc=g_key_file_get_boolean(session,"window","youtubeAVC",NULL) ||
        !g_strcmp0(g_getenv("KAZE_YOUTUBE_H264"),"1");
    if(g_key_file_has_key(session,"window","sidebarDwell",NULL))
        edge_dwell=CLAMP(g_key_file_get_integer(session,"window","sidebarDwell",NULL),100,1000);
    website_opacity=g_key_file_has_key(session,"window","websiteOpacity",NULL)
        ? CLAMP(g_key_file_get_integer(session,"window","websiteOpacity",NULL),35,100)
        : chrome_opacity;
    extensions_init();
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_widget_set_name(window,"kaze-window");
    GdkVisual *visual=gdk_screen_get_rgba_visual(gtk_widget_get_screen(window));
    rgba_available=visual!=NULL;
    if(visual)gtk_widget_set_visual(window,visual);
    g_signal_connect(window,"composited-changed",G_CALLBACK(compositor_changed),NULL);
    gtk_window_set_default_size(GTK_WINDOW(window), 1100, 720);
    gtk_window_set_title(GTK_WINDOW(window), ghost ? "Kaze — Ghost" : private_mode ? "Kaze — Guest" : "Kaze");
    g_signal_connect(window, "delete-event", G_CALLBACK(prevent_quit), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(quit), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(key), NULL);
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *layer = gtk_overlay_new();
    gtk_container_add(GTK_CONTAINER(window), layer);
    gtk_container_add(GTK_CONTAINER(layer), root);
    top_slot = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(root), top_slot);
    toolbar=gtk_box_new(GTK_ORIENTATION_VERTICAL,2);
    gtk_widget_set_name(toolbar,"kaze-toolbar");
    GtkWidget *bar=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,3);
    gtk_container_add(GTK_CONTAINER(toolbar),bar);
    second_bar=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);
    gtk_container_add(GTK_CONTAINER(toolbar),second_bar);
    const char *quick_labels[]={"New workspace","Rename workspace","Reader","Split","Tasks","Privacy"};
    int quick_ids[]={23,24,26,20,22,21};
    for(guint i=0;i<G_N_ELEMENTS(quick_ids);i++){
        GtkWidget *b=gtk_button_new_with_label(quick_labels[i]);
        gtk_container_add(GTK_CONTAINER(second_bar),b);
        g_signal_connect(b,"clicked",G_CALLBACK(action),GINT_TO_POINTER(quick_ids[i]));
    }
    gtk_widget_set_name(bar, "kaze-top");
    gtk_container_add(GTK_CONTAINER(top_slot), toolbar);
    GtkWidget *left=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,3);
    GtkWidget *right=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,3);
    GtkSizeGroup *wings=gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
    gtk_size_group_add_widget(wings,left);
    gtk_size_group_add_widget(wings,right);
    g_object_unref(wings);
    gtk_box_pack_start(GTK_BOX(bar),left,FALSE,FALSE,0);
    gtk_box_pack_end(GTK_BOX(bar),right,FALSE,FALSE,0);
    tool(left, "kaze-sidebar", "Wind mode · auto-hide controls (Ctrl+Alt+S)", G_CALLBACK(toggle_hide), 0);
    tool(left, "go-previous-symbolic", "Back", G_CALLBACK(navigate), 1);
    tool(left, "go-next-symbolic", "Forward", G_CALLBACK(navigate), 2);
    tool(left, "view-refresh-symbolic", "Reload", G_CALLBACK(navigate), 3);
    entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 5);
    gtk_entry_set_alignment(GTK_ENTRY(entry),0.5);
    gtk_entry_set_icon_from_icon_name(GTK_ENTRY(entry), GTK_ENTRY_ICON_PRIMARY, "web-browser-symbolic");
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), private_mode ? "Private — Search or enter address"
                                                          : "Search or enter address");
    GtkWidget *address = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_name(address, "kaze-address");
    GtkWidget *slot=gtk_overlay_new();
    GtkWidget *spacer=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    gtk_widget_set_size_request(spacer,140,32);
    gtk_container_add(GTK_CONTAINER(slot),spacer);
    gtk_overlay_add_overlay(GTK_OVERLAY(slot),address);
    g_signal_connect(slot,"get-child-position",G_CALLBACK(place_address),NULL);
    gtk_box_pack_start(GTK_BOX(bar),slot,TRUE,TRUE,5);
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
    GtkWidget *gap=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    gtk_box_pack_start(GTK_BOX(right),gap,TRUE,TRUE,0);
    tool(right, "list-add-symbolic", "New tab (Ctrl+T)", G_CALLBACK(show_launcher), 0);
    tool(right, "window-close-symbolic", "Close tab (Ctrl+W)", G_CALLBACK(clicked), 3);
    add_menu(right);
    g_signal_connect(menu_popup,"hide",G_CALLBACK(menu_hidden),NULL);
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
    g_signal_connect(body,"button-press-event",G_CALLBACK(grab_divider),NULL);
    rail = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_name(rail, "kaze-tabs");
    GtkGesture *swipe=gtk_gesture_swipe_new(rail);
    gtk_gesture_single_set_touch_only(GTK_GESTURE_SINGLE(swipe),TRUE);
    g_signal_connect(swipe,"swipe",G_CALLBACK(swipe_space),NULL);
    g_object_set_data_full(G_OBJECT(rail),"swipe",swipe,g_object_unref);
    gtk_widget_set_size_request(rail, 60, -1);
    gtk_paned_pack1(GTK_PANED(body), rail, FALSE, FALSE);
    apply_palette();
    fold = gtk_button_new_from_icon_name("go-previous-symbolic", GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(fold, "Minimize sidebar");
    gtk_widget_set_halign(fold, GTK_ALIGN_END);
    GtkWidget *head=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,4);
    gtk_widget_set_margin_start(head,6);
    gtk_widget_set_margin_end(head,6);
    new_button=gtk_button_new_with_label("New tab");
    gtk_widget_set_name(new_button,"new-tab");
    gtk_label_set_ellipsize(GTK_LABEL(gtk_bin_get_child(GTK_BIN(new_button))),PANGO_ELLIPSIZE_END);
    gtk_button_set_image(GTK_BUTTON(new_button),gtk_image_new_from_icon_name("list-add-symbolic",GTK_ICON_SIZE_MENU));
    gtk_button_set_always_show_image(GTK_BUTTON(new_button),TRUE);
    gtk_widget_set_tooltip_text(new_button,"New tab (Ctrl+T)");
    g_signal_connect(new_button,"clicked",G_CALLBACK(show_launcher),NULL);
    gtk_box_pack_start(GTK_BOX(head),new_button,TRUE,TRUE,0);
    g_signal_connect(fold, "clicked", G_CALLBACK(toggle_tabs), NULL);
    gtk_box_pack_end(GTK_BOX(head),fold,FALSE,FALSE,0);
    gtk_container_add(GTK_CONTAINER(rail),head);
    compact_new=gtk_button_new_from_icon_name("list-add-symbolic",GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(compact_new,"New tab (Ctrl+T)");
    gtk_widget_set_halign(compact_new,GTK_ALIGN_CENTER);
    g_signal_connect(compact_new,"clicked",G_CALLBACK(show_launcher),NULL);
    gtk_container_add(GTK_CONTAINER(rail),compact_new);
    space_picker=gtk_combo_box_text_new();
    for(guint i=0;i<spaces->len;i++)gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(space_picker),spaces->pdata[i]);
    gtk_widget_set_margin_start(space_picker,6);
    gtk_widget_set_margin_end(space_picker,6);
    gtk_container_add(GTK_CONTAINER(rail),space_picker);
    g_signal_connect(space_picker,"changed",G_CALLBACK(select_space),NULL);
    schedule_sleep();
    GtkWidget *overlay = gtk_overlay_new();
    gtk_box_pack_start(GTK_BOX(root), overlay, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(overlay), body);
    edge = gtk_event_box_new();
    gtk_widget_set_size_request(edge, 8, -1);
    gtk_widget_set_halign(edge, GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), edge);
    panel=gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(panel),FALSE);
    gtk_widget_set_no_show_all(panel,TRUE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay),panel);
    g_signal_connect(overlay,"get-child-position",G_CALLBACK(place_drawer),NULL);
    top_edge = gtk_event_box_new();
    gtk_widget_set_size_request(top_edge, -1, 5);
    gtk_widget_set_valign(top_edge, GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), top_edge);
    top_slide = gtk_revealer_new();
    gtk_widget_set_valign(top_slide, GTK_ALIGN_START);
    gtk_revealer_set_transition_type(GTK_REVEALER(top_slide), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    gtk_revealer_set_transition_duration(GTK_REVEALER(top_slide), 210);
    top_panel = gtk_event_box_new();
    gtk_widget_set_name(top_panel,"kaze-floating-top");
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
    rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_container_set_border_width(GTK_CONTAINER(rows), 6);
    gtk_container_add(GTK_CONTAINER(scroll), rows);
    page = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_size_request(page, 260, -1);
    init_home();
    gtk_box_set_homogeneous(GTK_BOX(page),TRUE);
    content_frame=page_frame();
    g_signal_connect(top_slide,"size-allocate",G_CALLBACK(toolbar_allocated),NULL);
    g_signal_connect(top_panel,"unmap",G_CALLBACK(invalidate_curves),NULL);
    g_signal_connect(top_slide,"unmap",G_CALLBACK(invalidate_curves),NULL);
    gtk_paned_pack2(GTK_PANED(body), content_frame, TRUE, FALSE);
    gboolean restore_hide = auto_hide, restore_rail = compact;
    auto_hide = compact = FALSE;
    g_signal_connect(body, "notify::position", G_CALLBACK(resize_tabs), NULL);
    gtk_paned_set_position(GTK_PANED(body), restore_rail ? 60 : expanded_width);
    position_rail();
    gtk_widget_show_all(window);
    apply_layout();
    gtk_widget_set_visible(compact_new,compact);
    gtk_widget_set_visible(space_picker,!compact);
    gtk_widget_set_visible(new_button,!compact);
    gtk_widget_hide(launcher);
    gtk_widget_hide(shade);
    gtk_widget_hide(edge);
    gtk_widget_hide(panel);
    gtk_widget_hide(top_slide);
    gtk_widget_hide(top_edge);
    if (restore_hide) toggle_hide(NULL, NULL);
    gtk_widget_hide(findbar);
}
int ui_next(void) {
    while (event == -1)
        gtk_main_iteration_do(TRUE);
    int result = event;
    if(result==3 && companion) end_pair();
    if (result == 0 && recorded) session_save();
    event = -1;
    return result;
}
const unsigned char *ui_text(int kind) {
    if (kind==4) return (const unsigned char *)(folder_input ? folder_input : "");
    if(kind>=20000){
        g_free(restored);
        restored=tab_value(kind%10000,kind>=30000?"original":"alias");
        return (const unsigned char *)(restored?restored:"");
    }
    if (kind>=10000) {
        g_free(restored);
        restored=folder_path(kind-10000);
        return (const unsigned char *)(restored ? restored : "");
    }
    if (kind >= 100)
        return (const unsigned char *)restore_field(kind);
    const char *s = kind == 0   ? gtk_entry_get_text(GTK_ENTRY(entry))
                    : kind == 3 ? popup
                    : !view     ? NULL
                    : kind == 1 ? wk.web_view_get_uri(view)
                                : wk.web_view_get_title(view);
    return (const unsigned char *)(s ? s : "");
}
static void configure_web(WebKitWebView *view) {
    page_background(view);
    g_signal_connect(view,"load-changed",G_CALLBACK(page_glass_load),NULL);
    set_filter(view);
    playback_script(wk.web_view_get_user_content_manager(view));
    youtube_script(wk.web_view_get_user_content_manager(view));
    privacy_script(wk.web_view_get_user_content_manager(view));
    extensions_apply(wk.web_view_get_user_content_manager(view));
    WebKitSettings *settings = wk.web_view_get_settings(view);
    if(ghost || strict_surface)wk.settings_set_enable_webgl(settings,FALSE);
    g_signal_connect(view,"permission-request",G_CALLBACK(reject_permission),NULL);
    wk.settings_set_enable_back_forward_navigation_gestures(settings,TRUE);
    wk.settings_set_enable_page_cache(settings, FALSE);
    wk.settings_set_media_playback_requires_user_gesture(settings, TRUE);
    wk.settings_set_javascript_can_open_windows_automatically(settings, FALSE);
    g_signal_connect(view,"decide-policy",G_CALLBACK(policy),NULL);
}
static void preview_address(WebKitWebView *web,GParamSpec *p,GtkEntry *address) {
    const char *uri=wk.web_view_get_uri(web);
    gtk_entry_set_text(address,uri ? uri : "");
    set_filter(web);
}
static GtkWidget *peek_card,*peek_back;
static void finish_peek(GtkWidget *button,gpointer data){
    if(!preview)return;
    int command=GPOINTER_TO_INT(data);
    const char *uri=wk.web_view_get_uri(preview);
    if(command && uri && (g_str_has_prefix(uri,"https://") || g_str_has_prefix(uri,"http://"))){
        g_free(popup);
        popup=g_strdup(uri);
        if(command==54 && companion)end_pair();
        send_event(command);
    }
    preview=NULL;
    gtk_widget_destroy(peek_card);
    gtk_widget_destroy(peek_back);
    if(view)gtk_widget_grab_focus(GTK_WIDGET(view));
    schedule_trim();
}
static gboolean outside_peek(GtkWidget *w,GdkEventButton *e,gpointer data){
    finish_peek(NULL,NULL);
    return TRUE;
}
static gboolean peek_link(gpointer data) {
    if (preview || !context || !gtk_widget_get_visible(window)) return G_SOURCE_REMOVE;
    g_autofree char *url=protect_url(data);
    GtkOverlay *layer=GTK_OVERLAY(gtk_bin_get_child(GTK_BIN(window)));
    peek_back=gtk_event_box_new();
    gtk_widget_set_name(peek_back,"kaze-shade");
    gtk_overlay_add_overlay(layer,peek_back);
    g_signal_connect(peek_back,"button-press-event",G_CALLBACK(outside_peek),NULL);
    peek_card=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_widget_set_name(peek_card,"kaze-launch");
    int inset=CLAMP(gtk_widget_get_allocated_width(window)/12,16,112);
    gtk_widget_set_margin_start(peek_card,inset);
    gtk_widget_set_margin_end(peek_card,inset);
    gtk_widget_set_margin_top(peek_card,44);
    gtk_widget_set_margin_bottom(peek_card,44);
    gtk_overlay_add_overlay(layer,peek_card);
    GtkWidget *bar=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,4);
    gtk_container_add(GTK_CONTAINER(peek_card),bar);
    tool(bar,"window-close-symbolic","Close preview",G_CALLBACK(finish_peek),0);
    tool(bar,"window-new-symbolic","Open as tab",G_CALLBACK(finish_peek),8);
    tool(bar,"kaze-split","Open in split",G_CALLBACK(finish_peek),54);
    GtkWidget *address=gtk_entry_new();
    gtk_editable_set_editable(GTK_EDITABLE(address),FALSE);
    gtk_entry_set_text(GTK_ENTRY(address),url);
    gtk_box_pack_start(GTK_BOX(bar),address,TRUE,TRUE,0);
    preview=(WebKitWebView *)wk.web_view_new_with_context(context);
    configure_web(preview);
    g_signal_connect_object(preview,"notify::uri",G_CALLBACK(preview_address),address,0);
    gtk_box_pack_start(GTK_BOX(peek_card),GTK_WIDGET(preview),TRUE,TRUE,0);
    gtk_widget_show_all(peek_back);
    gtk_widget_show_all(peek_card);
    gtk_widget_grab_focus(GTK_WIDGET(preview));
    wk.web_view_load_uri(preview,url);
    return G_SOURCE_REMOVE;
}
static void create_view(void) {
    if (!context) {
        if(!g_hash_table_size(contexts))load_engine();
        g_autofree char *scope=active_space?g_strdup_printf("SearchLite/containers/%d",active_space):g_strdup("SearchLite");
        if (private_mode)
            context = lean_context(NULL);
        else {
            char *dir = g_build_filename(g_get_user_data_dir(), scope, NULL);
            char *cache = g_build_filename(g_get_user_cache_dir(), scope, NULL);
            g_mkdir_with_parents(dir,0700);
            WebKitWebsiteDataManager *manager = wk.website_data_manager_new(
                "base-data-directory", dir, "base-cache-directory", cache, NULL);
            context = lean_context(manager);
            g_object_unref(manager);
            g_free(dir);
            g_free(cache);
        }
        wk.cookie_manager_set_accept_policy(wk.web_context_get_cookie_manager(context), WEBKIT_COOKIE_POLICY_ACCEPT_NO_THIRD_PARTY);
        g_hash_table_insert(contexts,GINT_TO_POINTER(active_space),context);
        downloads_init();
        if(!private_mode) {
            g_autofree char *icons=g_build_filename(g_get_user_cache_dir(),scope,"icons",NULL);
            wk.web_context_set_favicon_database_directory(context,icons);
        }
        if (!private_mode) {
            g_autofree char *cookie_file =
                g_build_filename(g_get_user_data_dir(), scope, "cookies.sqlite", NULL);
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
    configure_web(view);
    watch_media(view);
    watch_recovery(view);
    g_signal_connect(view, "load-changed", G_CALLBACK(loaded), NULL);
    g_signal_connect(view, "notify::title", G_CALLBACK(changed), NULL);
    g_signal_connect(view,"notify::favicon",G_CALLBACK(changed),NULL);
    g_signal_connect(view,"focus-in-event",G_CALLBACK(focus_pane),NULL);
    g_signal_connect(view, "notify::uri", G_CALLBACK(changed), NULL);

    gtk_box_pack_start(GTK_BOX(page), GTK_WIDGET(view), TRUE, TRUE, 0);
    gtk_widget_show(GTK_WIDGET(view));
}
static guint tab_tick;
static gint64 tab_start;
static double tab_from;
static gboolean tab_entrance(GtkWidget *widget,GdkFrameClock *clock,gpointer data) {
    double t=CLAMP((gdk_frame_clock_get_frame_time(clock)-tab_start)/(1450.*speed),0.,1.);
    gtk_widget_set_opacity(widget,1-(1-tab_from)*(1-t)*(1-t));
    if(t>=1)tab_tick=0;
    return t<1;
}
void ui_show(int index, const unsigned char *url, size_t len, int reset) {
    if ((guint)index<views->len && views->pdata[index] &&
        wk.web_view_get_context(views->pdata[index])!=context) {
        if(companion)end_pair();
        discard(index);
    }
    gboolean switching=index!=current;
    gtk_widget_set_visible(home, !len);
    end_find();
    if(index!=current) {
        WebKitWebView *target=(guint)index<views->len ? views->pdata[index] : NULL;
        if(view && (pair_next || (target && target==companion))) {
            if (pair_next) open_pair();
            companion=view;
            gtk_button_set_label(GTK_BUTTON(split_item),"Exit split view");
        } else {
            end_pair();
            if(view) {
                if(view!=floating_view)gtk_widget_hide(GTK_WIDGET(view));
                g_object_set_data(G_OBJECT(view),"idle",GSIZE_TO_POINTER(g_get_monotonic_time()));
            }
        }
        pair_next=FALSE;
    }
    current = index;
    if (views->len <= (guint)index)
        g_ptr_array_set_size(views, index + 1);
    view = views->pdata[index];
    if(view && view==floating_view)return_video();
    if(view) g_object_set_data(G_OBJECT(view),"idle",NULL);
    if (saver)
        suspend_others();
    schedule_sleep();
    g_autofree char *s = len ? g_strndup((const char *)url, len) : g_strdup("");
    if (len && !(view && reset)) {
        char *safe = protect_url(s);
        g_free(s);
        s = safe;
    }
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
            // During refresh the previous compiled filter remains active.
            if (preparing && shield && !filter)
                g_object_set_data_full(G_OBJECT(view), "pending", g_strdup(s), g_free);
            else {
                g_object_set_data(G_OBJECT(view), "pending", NULL);
                wk.web_view_load_uri(view, s);
            }
        }
    }
    if(switching) {
        // Never stack fades when cycling through tabs with Ctrl+Tab.
        tab_from=tab_tick ? gtk_widget_get_opacity(page) : .82;
        if(tab_tick)gtk_widget_remove_tick_callback(page,tab_tick);
        tab_tick=0;
        if(motion_enabled() && !companion) {
            tab_start=g_get_monotonic_time();
            gtk_widget_set_opacity(page,tab_from);
            tab_tick=gtk_widget_add_tick_callback(page,tab_entrance,NULL,NULL);
        } else gtk_widget_set_opacity(page,1);
    }
    gtk_widget_queue_draw(content_frame);
    refresh_star();
}
static void mark_unloaded(GtkWidget *web,GtkWidget *row) {
    g_autofree char *name=gtk_widget_get_tooltip_text(row);
    g_autofree char *tip=g_strdup_printf("%s — Opens on selection",name ? name : "");
    gtk_widget_set_tooltip_text(row,tip);
    gtk_widget_set_opacity(row,.65);
    GtkWidget *tile=g_object_get_data(G_OBJECT(row),"tile");
    if(GTK_IS_IMAGE(tile))
        gtk_image_set_from_icon_name(GTK_IMAGE(tile),"weather-clear-night-symbolic",GTK_ICON_SIZE_MENU);
    else
        gtk_label_set_text(GTK_LABEL(tile),"☾");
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
    GtkWidget *tile = !strcmp(s,"New tab") ?
        gtk_image_new_from_icon_name("go-home-symbolic",GTK_ICON_SIZE_MENU) :
        gtk_label_new(*initial ? initial : "•");
    WebKitWebView *web=(guint)i<views->len ? views->pdata[i] : NULL;
    cairo_surface_t *icon=web ? wk.web_view_get_favicon(web) : NULL;
    if(icon && cairo_surface_get_type(icon)==CAIRO_SURFACE_TYPE_IMAGE) {
        int w=cairo_image_surface_get_width(icon),h=cairo_image_surface_get_height(icon);
        if(w>0 && h>0 && w<=1024 && h<=1024) {
            g_autoptr(GdkPixbuf) src=gdk_pixbuf_get_from_surface(icon,0,0,w,h);
            if(src) {
                g_autoptr(GdkPixbuf) small=gdk_pixbuf_scale_simple(src,18,18,GDK_INTERP_BILINEAR);
                g_object_ref_sink(tile);
                g_object_unref(tile);
                tile=gtk_image_new_from_pixbuf(small);
            }
        }
    }
    gtk_widget_set_size_request(tile, 22, 22);
    gtk_widget_set_valign(tile,GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(tile), "tile");
    gtk_box_pack_start(GTK_BOX(line), tile, FALSE, FALSE, 0);
    gtk_widget_set_halign(line, GTK_ALIGN_FILL);
    GtkLabel *label = GTK_LABEL(gtk_label_new(!strcmp(s,"New tab") ? "Home" : s));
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
    g_object_set_data(G_OBJECT(b),"tile",tile);
    if(!selected && web)
        g_signal_connect_object(web,"destroy",G_CALLBACK(mark_unloaded),b,0);
    else if(!selected && strcmp(name,"New tab"))
        mark_unloaded(NULL,b);
    g_signal_connect(b, "clicked", G_CALLBACK(clicked), GINT_TO_POINTER(100 + i));
    attach_tab(b,i);
    g_free(s);
}
static void remove_row(GtkWidget *w, gpointer data) { gtk_widget_destroy(w); }
void ui_command(int action) {
    if(action>=1000) {
        const char *old_accent=workspace_accent_css();
        active_space=action-1000;
        if(old_accent!=workspace_accent_css())apply_palette();
        context=g_hash_table_lookup(contexts,GINT_TO_POINTER(active_space));
        g_signal_handlers_block_by_func(space_picker,select_space,NULL);
        gtk_combo_box_set_active(GTK_COMBO_BOX(space_picker),active_space);
        g_signal_handlers_unblock_by_func(space_picker,select_space,NULL);
    }
    if(action==33) pair_next=TRUE;
    if(action==21) {
        for(guint i=0;i<views->len;i++){
            WebKitWebView *w=views->pdata[i];
            if(w && wk.web_view_get_context(w)!=g_hash_table_lookup(contexts,GINT_TO_POINTER(ui_restore(-3-i)))){
                if(companion && (w==companion || w==view))end_pair();
                discard(i);
            }
        }
        if((live_limit || feather) && !saver)sleep_idle(NULL);
    }
    if(action==34) {
        GtkWidget *d=gtk_message_dialog_new(GTK_WINDOW(window),GTK_DIALOG_MODAL,GTK_MESSAGE_INFO,
            GTK_BUTTONS_CLOSE,"Open two websites in this workspace to use split view.");
        gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
    }
    if (action == 20) {
        g_key_file_unref(session);
        session = g_key_file_new();
        g_key_file_set_integer(session,"window","websiteOpacity",website_opacity);
        g_key_file_set_integer(session,"window","sidebarDwell",edge_dwell);
        recorded = 0;
        essentials=NULL;
        if (branches) g_hash_table_remove_all(branches);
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

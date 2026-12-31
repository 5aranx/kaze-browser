// Keep the original web view and media session when detaching a video.
static GtkWidget *floating_window;
static WebKitWebView *floating_view;

static void floating_destroyed(GtkWidget *child,gpointer unused) {
    if(child!=GTK_WIDGET(floating_view))return;
    floating_view=NULL;
    g_clear_pointer(&floating_window,gtk_widget_destroy);
}
static void return_video(void) {
    WebKitWebView *web=floating_view;
    if(!web)return;
    floating_view=NULL;
    g_signal_handlers_disconnect_by_func(web,floating_destroyed,NULL);
    g_object_set_data(G_OBJECT(web),"floating",NULL);
    wk.web_view_evaluate_javascript(web,"globalThis.restoreVideo?.()",-1,"kaze-video",NULL,NULL,NULL,NULL);
    transfer_page(GTK_WIDGET(web),page);
    gtk_widget_set_visible(GTK_WIDGET(web),web==view);
    g_clear_pointer(&floating_window,gtk_widget_destroy);
}
static gboolean close_video(GtkWidget *widget,GdkEvent *event,gpointer unused) {
    return_video();
    return TRUE;
}
enum { VIDEO_REWIND,VIDEO_TOGGLE,VIDEO_FORWARD,VIDEO_MUTE,VIDEO_RETURN };
static void video_action(GtkButton *button,gpointer data){
    int action=GPOINTER_TO_INT(data);
    if(!floating_view)return;
    if(action==VIDEO_RETURN){
        guint index;
        if(floating_view!=view && g_ptr_array_find(views,floating_view,&index))
            send_event(100+index);
        return_video();
        gtk_window_present(GTK_WINDOW(window));
        return;
    }
    if(action==VIDEO_MUTE){
        wk.web_view_set_is_muted(floating_view,!wk.web_view_get_is_muted(floating_view));
        return;
    }
    static const char *scripts[]={
        "globalThis.kazeVideo?.(-10)",
        "globalThis.kazeVideo?.(0)",
        "globalThis.kazeVideo?.(10)"
    };
    wk.web_view_evaluate_javascript(floating_view,scripts[action],-1,"kaze-video",NULL,NULL,NULL,NULL);
}
static gboolean video_key(GtkWidget *widget,GdkEventKey *event,gpointer data){
    if(event->state&(GDK_CONTROL_MASK|GDK_MOD1_MASK|GDK_SUPER_MASK))return FALSE;
    int action;
    switch(event->keyval){
        case GDK_KEY_Escape:action=VIDEO_RETURN;break;
        case GDK_KEY_Left:action=VIDEO_REWIND;break;
        case GDK_KEY_Right:action=VIDEO_FORWARD;break;
        case GDK_KEY_m:case GDK_KEY_M:action=VIDEO_MUTE;break;
        case GDK_KEY_space:
            if(GTK_IS_BUTTON(gtk_window_get_focus(GTK_WINDOW(widget))))return FALSE;
            action=VIDEO_TOGGLE;break;
        default:return FALSE;
    }
    video_action(NULL,GINT_TO_POINTER(action));
    return TRUE;
}
static void float_video(void) {
    if(floating_view){return_video();return;}
    if(!view || companion)return;
    floating_window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWindow *popup=GTK_WINDOW(floating_window);
    gtk_window_set_default_size(popup,480,310);
    gtk_window_set_title(popup,"Kaze · Picture in picture");
    gtk_window_set_transient_for(popup,GTK_WINDOW(window));
    gtk_window_set_keep_above(popup,TRUE);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,0);
    gtk_container_add(GTK_CONTAINER(popup),box);
    floating_view=view;
    g_object_set_data(G_OBJECT(view),"floating",GINT_TO_POINTER(1));
    g_signal_connect(view,"destroy",G_CALLBACK(floating_destroyed),NULL);
    g_signal_connect(popup,"delete-event",G_CALLBACK(close_video),NULL);
    transfer_page(GTK_WIDGET(view),box);
    // Keep the controls outside the page. No playback polling or extra web view.
    GtkWidget *bar=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,4);
    gtk_widget_set_halign(bar,GTK_ALIGN_CENTER);
    gtk_container_set_border_width(GTK_CONTAINER(bar),4);
    gtk_box_pack_end(GTK_BOX(box),bar,FALSE,FALSE,0);
    const char *icons[]={"media-seek-backward-symbolic","media-playback-start-symbolic",
        "media-seek-forward-symbolic","audio-volume-muted-symbolic","window-restore-symbolic"};
    const char *tips[]={"Back 10 seconds (Left)","Play or pause (Space)",
        "Forward 10 seconds (Right)","Mute or unmute tab (M)","Return to tab (Esc)"};
    for(guint i=0;i<G_N_ELEMENTS(icons);i++){
        GtkWidget *control=gtk_button_new_from_icon_name(icons[i],GTK_ICON_SIZE_MENU);
        gtk_widget_set_focus_on_click(control,FALSE);
        gtk_widget_set_tooltip_text(control,tips[i]);
        g_signal_connect(control,"clicked",G_CALLBACK(video_action),GUINT_TO_POINTER(i));
        gtk_container_add(GTK_CONTAINER(bar),control);
    }
    g_signal_connect(popup,"key-press-event",G_CALLBACK(video_key),NULL);
    gtk_widget_show_all(floating_window);
    gtk_widget_grab_focus(GTK_WIDGET(view));
    const char *script=
        "(()=>{const v=[...document.querySelectorAll('video')].find(v=>!v.paused)||document.querySelector('video');"
        "if(!v)return;const before=v.controls;v.controls=true;"
        "const style=document.createElement('style');style.textContent="
        "'body *{visibility:hidden!important} body *:has(video){transform:none!important;filter:none!important;contain:none!important;overflow:visible!important} "
        "video[data-kaze-video]{visibility:visible!important;position:fixed!important;inset:0!important;width:100vw!important;height:100vh!important;z-index:2147483647!important;background:black!important;object-fit:contain!important}';"
        "v.setAttribute('data-kaze-video','');document.head.append(style);"
        "globalThis.kazeVideo=d=>{if(!d){if(v.paused)v.play().catch(()=>{});else v.pause()}"
        "else if(v.seekable.length){const t=v.currentTime+d;v.currentTime=Math.max(v.seekable.start(0),Math.min(t,v.seekable.end(v.seekable.length-1)))}};"
        "globalThis.restoreVideo=()=>{delete globalThis.kazeVideo;style.remove();v.controls=before;v.removeAttribute('data-kaze-video');delete globalThis.restoreVideo}})()";
    wk.web_view_evaluate_javascript(view,script,-1,"kaze-video",NULL,NULL,NULL,NULL);
}

// Open the chosen vault through its registered desktop application. No page
// data or credentials cross the boundary.
static void open_vault(gboolean quick) {
    static const char *ids[]={"org.keepassxc.KeePassXC.desktop","org.gnome.World.Secrets.desktop",
        "com.bitwarden.desktop.desktop","bitwarden.desktop","1password.desktop",NULL};
    GList *apps=g_app_info_get_all();
    g_autofree char *preferred=g_key_file_get_string(session,"window","vaultApp",NULL);
    int selected=0;
    g_autoptr(GPtrArray) managers=g_ptr_array_new();
    for(GList *n=apps;n;n=n->next){
        const char *id=g_app_info_get_id(n->data);
        if(!id || !g_strv_contains(ids,id))continue;
        if(!g_strcmp0(id,preferred)){
            if(quick && g_app_info_launch(n->data,NULL,NULL,NULL)){
                g_list_free_full(apps,g_object_unref);
                return;
            }
            selected=managers->len;
        }
        g_ptr_array_add(managers,n->data);
    }
    GtkWidget *dialog=gtk_dialog_new_with_buttons("Password manager",GTK_WINDOW(window),
        GTK_DIALOG_MODAL,"Cancel",GTK_RESPONSE_CANCEL,NULL);
    GtkWidget *choices=gtk_combo_box_text_new();
    for(guint i=0;i<managers->len;i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(choices),g_app_info_get_display_name(managers->pdata[i]));
    GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(box),18);
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new(managers->len?
        "Ctrl+Alt+K opens your last choice. Kaze never reads your passwords.":
        "Install KeePassXC, Secrets, Bitwarden or 1Password to open it from Kaze."));
    gtk_container_add(GTK_CONTAINER(box),choices);
    gtk_widget_set_no_show_all(choices,!managers->len);
    if(managers->len){
        gtk_combo_box_set_active(GTK_COMBO_BOX(choices),selected);
        gtk_dialog_add_button(GTK_DIALOG(dialog),"Open",GTK_RESPONSE_ACCEPT);
    }
    gtk_widget_show_all(dialog);
    if(gtk_dialog_run(GTK_DIALOG(dialog))==GTK_RESPONSE_ACCEPT){
        guint i=gtk_combo_box_get_active(GTK_COMBO_BOX(choices));
        if(i<managers->len && g_app_info_launch(managers->pdata[i],NULL,NULL,NULL)){
            g_key_file_set_string(session,"window","vaultApp",g_app_info_get_id(managers->pdata[i]));
            session_save();
        }
    }
    gtk_widget_destroy(dialog);
    g_list_free_full(apps,g_object_unref);
}

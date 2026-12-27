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
static void float_video(void) {
    if(floating_view){return_video();return;}
    if(!view || companion)return;
    floating_window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWindow *popup=GTK_WINDOW(floating_window);
    gtk_window_set_default_size(popup,480,270);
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
    gtk_widget_show_all(floating_window);
    const char *script=
        "(()=>{const v=[...document.querySelectorAll('video')].find(v=>!v.paused)||document.querySelector('video');"
        "if(!v)return;const before=v.controls;v.controls=true;"
        "const style=document.createElement('style');style.textContent="
        "'body *{visibility:hidden!important} body *:has(video){transform:none!important;filter:none!important;contain:none!important;overflow:visible!important} "
        "video[data-kaze-video]{visibility:visible!important;position:fixed!important;inset:0!important;width:100vw!important;height:100vh!important;z-index:2147483647!important;background:black!important;object-fit:contain!important}';"
        "v.setAttribute('data-kaze-video','');document.head.append(style);"
        "globalThis.restoreVideo=()=>{style.remove();v.controls=before;v.removeAttribute('data-kaze-video');delete globalThis.restoreVideo}})()";
    wk.web_view_evaluate_javascript(view,script,-1,"kaze-video",NULL,NULL,NULL,NULL);
}

// Open the chosen vault through its registered desktop application. No page
// data or credentials cross the boundary.
static void open_vault(void) {
    static const char *ids[]={"org.keepassxc.KeePassXC.desktop","org.gnome.World.Secrets.desktop",
        "com.bitwarden.desktop.desktop","bitwarden.desktop","1password.desktop",NULL};
    GList *apps=g_app_info_get_all();
    GtkWidget *dialog=gtk_dialog_new_with_buttons("Password manager",GTK_WINDOW(window),
        GTK_DIALOG_MODAL,"Cancel",GTK_RESPONSE_CANCEL,NULL);
    GtkWidget *choices=gtk_combo_box_text_new();
    g_autoptr(GPtrArray) managers=g_ptr_array_new();
    for(GList *n=apps;n;n=n->next){
        const char *id=g_app_info_get_id(n->data);
        if(!id || !g_strv_contains(ids,id))continue;
        g_ptr_array_add(managers,n->data);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(choices),g_app_info_get_display_name(n->data));
    }
    GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(box),18);
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new(managers->len?
        "Open your vault. Kaze does not read your passwords.":
        "Install KeePassXC, Secrets, Bitwarden or 1Password to open it from Kaze."));
    gtk_container_add(GTK_CONTAINER(box),choices);
    gtk_widget_set_no_show_all(choices,!managers->len);
    if(managers->len){
        gtk_combo_box_set_active(GTK_COMBO_BOX(choices),0);
        gtk_dialog_add_button(GTK_DIALOG(dialog),"Open",GTK_RESPONSE_ACCEPT);
    }
    gtk_widget_show_all(dialog);
    if(gtk_dialog_run(GTK_DIALOG(dialog))==GTK_RESPONSE_ACCEPT){
        guint i=gtk_combo_box_get_active(GTK_COMBO_BOX(choices));
        if(i<managers->len)g_app_info_launch(managers->pdata[i],NULL,NULL,NULL);
    }
    gtk_widget_destroy(dialog);
    g_list_free_full(apps,g_object_unref);
}

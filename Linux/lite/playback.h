// The system GStreamer registry selects hardware decoders when supported.
// Codec preference stays independent of the ad shield and site exceptions.
static gboolean prefer_avc;
static void playback_script(WebKitUserContentManager *manager) {
    // Offscreen layout is independent of codec selection and shield status.
    static const char *desktop[]={"https://www.youtube.com/*",NULL};
    g_autofree char *css=g_strndup((const char *)youtube_render_css,youtube_render_css_len);
    WebKitUserStyleSheet *sheet=wk.user_style_sheet_new(css,WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_STYLE_LEVEL_USER,desktop,NULL);
    wk.user_content_manager_add_style_sheet(manager,sheet);
    wk.user_style_sheet_unref(sheet);
    if(!prefer_avc)return;
    static const char *sites[]={"https://www.youtube.com/*","https://youtube.com/*",
        "https://m.youtube.com/*","https://www.youtube-nocookie.com/*",NULL};
    g_autofree char *source=g_strndup((const char *)playback_js,playback_js_len);
    WebKitUserScript *script=wk.user_script_new(source,WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,sites,NULL);
    wk.user_content_manager_add_script(manager,script);
    wk.user_script_unref(script);
}

// Probe VA support only on request. gst-inspect runs outside the UI process
// so checking settings doesn't keep GStreamer or its driver mapped.
static void decoder_result(GObject *source,GAsyncResult *res,gpointer data){
    g_autoptr(GtkButton) button=data;
    g_autofree char *text=NULL;
    GSubprocess *probe=G_SUBPROCESS(source);
    gboolean ok=g_subprocess_communicate_utf8_finish(probe,res,&text,NULL,NULL) &&
        g_subprocess_get_successful(probe);
    if(!gtk_widget_get_parent(GTK_WIDGET(button)))return;
    g_autoptr(GString) result=g_string_new("VA decoders:");
    if(ok && text){
        if(strstr(text,"h264dec:"))g_string_append(result," H.264");
        if(strstr(text,"h265dec:"))g_string_append(result," H.265");
        if(strstr(text,"vp9dec:"))g_string_append(result," VP9");
        if(strstr(text,"av1dec:"))g_string_append(result," AV1");
    }
    gtk_button_set_label(button,result->len>strlen("VA decoders:")?result->str:"No VA decoder found · check driver");
    gtk_widget_set_sensitive(GTK_WIDGET(button),TRUE);
}
static void check_decoders(GtkButton *button,gpointer unused){
    g_autoptr(GSubprocess) probe=g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE |
        G_SUBPROCESS_FLAGS_STDERR_SILENCE,NULL,"timeout","10","gst-inspect-1.0","va",NULL);
    if(!probe){gtk_button_set_label(button,"Could not start decoder check");return;}
    gtk_widget_set_sensitive(GTK_WIDGET(button),FALSE);
    gtk_button_set_label(button,"Checking VA decoders…");
    g_subprocess_communicate_utf8_async(probe,NULL,NULL,decoder_result,g_object_ref(button));
}
static void decoder_status(GtkWidget *box){
    GtkWidget *button=gtk_button_new_with_label("Check VA hardware decoders");
    gtk_widget_set_tooltip_text(button,"Available GStreamer codecs, not the decoder in use by a specific video");
    g_signal_connect(button,"clicked",G_CALLBACK(check_decoders),NULL);
    gtk_container_add(GTK_CONTAINER(box),button);
}

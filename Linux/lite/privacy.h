// Per-process state. Guest and Ghost never open the persistent profile.
static gboolean ghost, quiet_prompts = TRUE;
static void refresh_scripts(void);
static guint stripped, upgraded, refused, denied;
static const char *mode_name(void) {
    return ghost ? "Ghost" : private_mode ? "Guest" : "Standard";
}
static void select_mode(int mode) {
    if (mode < 0) {
        g_autofree char *path = g_build_filename(g_get_user_data_dir(), "SearchLite", "session.ini", NULL);
        mode = g_file_test(path, G_FILE_TEST_IS_REGULAR) ? 0 : 1;
    }
    private_mode = mode != 0;
    ghost = mode == 2;
}
static gboolean insecure(const char *url) {
    if (!ghost || g_ascii_strncasecmp(url,"http://",7)) return FALSE;
    g_autoptr(GUri) uri = g_uri_parse(url,G_URI_FLAGS_ENCODED,NULL);
    const char *host = uri ? g_uri_get_host(uri) : NULL;
    return !host || (g_ascii_strcasecmp(host,"localhost") &&
                     strcmp(host,"127.0.0.1") && strcmp(host,"::1"));
}
// Only change browser-initiated loads. Never replay forms or reconstruct signed queries.
static char *protect_url(const char *url) {
    gboolean upgrade = insecure(url);
    if (upgrade) upgraded++;
    char *result = upgrade ? g_strconcat("https",url+4,NULL) : g_strdup(url);
    char *query = strchr(result,'?'), *hash = strchr(result,'#');
    if (!private_mode || !query || (hash && hash < query)) return result;
    g_autofree char *raw = g_strndup(query+1, hash ? (size_t)(hash-query-1) : strlen(query+1));
    g_auto(GStrv) pairs = g_strsplit(raw,"&",-1);
    for (char **p=pairs; *p; p++) {
        g_autofree char *key = g_ascii_strdown(*p,strcspn(*p,"="));
        if (strstr(key,"sign") || strstr(key,"token") || !strcmp(key,"sig") ||
            !strcmp(key,"code") || !strcmp(key,"state")) return result;
    }
    GString *out = g_string_new_len(result,query-result);
    gboolean first = TRUE;
    for (char **p=pairs; *p; p++) {
        if (!g_ascii_strncasecmp(*p,"utm_",4) || !g_ascii_strncasecmp(*p,"fbclid=",7) ||
            !g_ascii_strncasecmp(*p,"gclid=",6) || !g_ascii_strncasecmp(*p,"msclkid=",8)) {
            stripped++;
            continue;
        }
        g_string_append_c(out,first ? '?' : '&');
        first = FALSE;
        g_string_append(out,*p);
    }
    if (hash) g_string_append(out,hash);
    g_free(result);
    return g_string_free(out,FALSE);
}
static gboolean reject_permission(WebKitWebView *w, WebKitPermissionRequest *request, gpointer data) {
    g_autofree char *host=site_host(w);
    if(!ghost && !(host && g_hash_table_contains(denied_hosts,host)))return FALSE;
    denied++;
    wk.permission_request_deny(request);
    return TRUE;
}
static void privacy_script(WebKitUserContentManager *manager) {
    if (!private_mode || !quiet_prompts) return;
    // Avoid permanent observers on busy pages. Restrict clicks to known CMP controls.
    const char *src =
        "(()=>{function check(){"
        "document.querySelectorAll('iframe[src^=\"https://accounts.google.com/gsi/iframe/select\"]').forEach(f=>f.style.setProperty('display','none','important'));"
        "const b=document.querySelector('#onetrust-banner-sdk button#onetrust-reject-all-handler, #CybotCookiebotDialog button#CybotCookiebotDialogBodyButtonDecline');"
        "if(b && !b.form && getComputedStyle(b).visibility==='visible' && !b.disabled && b.getClientRects().length && "
        "/^(reject all|decline all|deny all|only necessary)$/i.test(b.innerText.trim())){b.click();return true}}"
        "if(!check())setTimeout(()=>{if(!check())setTimeout(check,2000)},500)})();";
    WebKitUserScript *script = wk.user_script_new_for_world(src,WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_END,"kaze-privacy",NULL,NULL);
    wk.user_content_manager_add_script(manager,script);
    wk.user_script_unref(script);
}
static void launch_mode(char *flag) {
    g_autofree char *exe = g_file_read_link("/proc/self/exe",NULL);
    char *args[] = {exe,flag,NULL};
    if (exe) g_spawn_async(NULL,args,NULL,0,NULL,NULL,NULL,NULL);
}
static void privacy_panel(void) {
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window),GTK_DIALOG_MODAL,
        GTK_MESSAGE_INFO,GTK_BUTTONS_CLOSE,"Privacy · %s",mode_name());
    const char *blocking = !shield ? "Off" : failed ? "Unavailable" : !view ? "On for new pages" :
        preparing ? "Loading" : g_object_get_data(G_OBJECT(view),"blocking") ? "Active" : "Off on this site";
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
        "%s\nDownloads stay on disk.\n\nThird-party cookies blocked\nAd and tracker filter · %s\nBundled lists · EasyList and uBlock Origin uAssets subsets\n"
        "Tracking parameters removed · %u\n%s\n\nNew Standard windows enable saving and become the startup default.",
        private_mode ? "Temporary session. Close this window to clear it." : "Standard saves browsing data and tabs.",
        blocking,stripped,ghost ? "WebGL off · Site permissions denied" : "Ghost restricts HTTP navigation and permissions.");
    GtkWidget *quiet = NULL;
    if (private_mode) {
        quiet = gtk_check_button_new_with_label("Hide Google One Tap and reject supported cookies on reload");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(quiet),quiet_prompts);
        gtk_container_add(GTK_CONTAINER(gtk_message_dialog_get_message_area(GTK_MESSAGE_DIALOG(dialog))),quiet);
        gtk_widget_show(quiet);
    }
    if (ghost) {
        GtkWidget *box = gtk_message_dialog_get_message_area(GTK_MESSAGE_DIALOG(dialog));
        g_autofree char *stats = g_strdup_printf("HTTPS upgrades %u · HTTP blocked %u · Permissions denied %u",upgraded,refused,denied);
        GtkWidget *label = gtk_label_new(stats);
        gtk_container_add(GTK_CONTAINER(box),label);
        gtk_widget_show(label);
    }
    if (private_mode) gtk_dialog_add_button(GTK_DIALOG(dialog),"Standard (sets default)",1);
    gtk_dialog_add_button(GTK_DIALOG(dialog),"Guest",2);
    gtk_dialog_add_button(GTK_DIALOG(dialog),"Ghost",3);
    int choice = gtk_dialog_run(GTK_DIALOG(dialog));
    if (quiet && quiet_prompts != gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(quiet))) {
        quiet_prompts = !quiet_prompts;
        refresh_scripts();
    }
    gtk_widget_destroy(dialog);
    if (choice>0) launch_mode(choice==1 ? "--standard" : choice==2 ? "--guest" : "--ghost");
}

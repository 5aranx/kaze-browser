// No network or polling at startup. Only an explicit check contacts GitHub.
// The installed timer, when requested, handles EasyList outside the browser.
static gboolean release_version(const char *value,guint64 parts[3]) {
    if(!value || strlen(value)>20)return FALSE;
    g_auto(GStrv) fields=g_strsplit(value,".",4);
    if(g_strv_length(fields)!=3)return FALSE;
    for(int i=0;i<3;i++)
        if(!g_ascii_string_to_unsigned(fields[i],10,0,999999,&parts[i],NULL))return FALSE;
    return TRUE;
}
static char *release_notice(const char *response,const char *current) {
    g_autoptr(JsonParser) parser=json_parser_new();
    if(!response || !json_parser_load_from_data(parser,response,-1,NULL))return NULL;
    JsonNode *root=json_parser_get_root(parser);
    if(!root || !JSON_NODE_HOLDS_OBJECT(root))return NULL;
    JsonObject *obj=json_node_get_object(root);
    if(json_object_get_boolean_member_with_default(obj,"draft",TRUE) ||
       json_object_get_boolean_member_with_default(obj,"prerelease",TRUE))return NULL;
    const char *tag=json_object_get_string_member_with_default(obj,"tag_name",NULL);
    guint64 latest[3],installed[3];
    if(!tag || tag[0]!='v' || !release_version(tag+1,latest) ||
       !release_version(current,installed))return NULL;
    for(int i=0;i<3;i++) {
        if(latest[i]>installed[i])return g_strdup_printf("Kaze %s is available",tag+1);
        if(latest[i]<installed[i])break;
    }
    return g_strdup("Kaze is up to date");
}

enum UpdateAction { CHECK_RELEASE, TIMER_STATUS, TIMER_ENABLE, TIMER_DISABLE };
static void update_action(GtkButton *button,enum UpdateAction action) {
    g_object_set_data(G_OBJECT(button),"action",GINT_TO_POINTER(action));
}
static void update_result(GObject *source,GAsyncResult *result,gpointer data) {
    // The settings dialog may already have closed.
    GWeakRef *weak=data;
    g_autoptr(GtkButton) button=g_weak_ref_get(weak);
    g_weak_ref_clear(weak);
    g_free(weak);
    GSubprocess *child=G_SUBPROCESS(source);
    g_autofree char *output=NULL;
    gboolean read_ok=g_subprocess_communicate_utf8_finish(child,result,&output,NULL,NULL);
    if(!button)return;
    gboolean ok=read_ok && g_subprocess_get_successful(child);
    enum UpdateAction action=GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button),"action"));
    if(action==CHECK_RELEASE) {
        g_autofree char *notice=ok ? release_notice(output,KAZE_VERSION) : NULL;
        GtkLabel *status=g_object_get_data(G_OBJECT(button),"release-status");
        gtk_label_set_text(status,notice ? notice : "Could not check GitHub. Try again later.");
        gtk_button_set_label(button,"Check again");
    } else {
        if(output)g_strstrip(output);
        gboolean enabled=action==TIMER_STATUS ? !g_strcmp0(output,"enabled") : action==TIMER_ENABLE;
        // is-enabled returns nonzero for a disabled but installed timer.
        if(action==TIMER_STATUS && read_ok && !g_strcmp0(output,"disabled"))ok=TRUE;
        else if(action==TIMER_STATUS && !enabled)ok=FALSE;
        if(!ok) {
            gtk_button_set_label(button,"Schedule unavailable · Retry");
            update_action(button,TIMER_STATUS);
        } else {
            gtk_button_set_label(button,enabled ? "Disable weekly updates" : "Enable weekly updates");
            update_action(button,enabled ? TIMER_DISABLE : TIMER_ENABLE);
        }
    }
    gtk_widget_set_sensitive(GTK_WIDGET(button),TRUE);
}
static void run_update(GtkButton *button,gpointer unused) {
    enum UpdateAction action=GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button),"action"));
    GSubprocessFlags flags=G_SUBPROCESS_FLAGS_STDOUT_PIPE|G_SUBPROCESS_FLAGS_STDERR_SILENCE;
    g_autoptr(GSubprocess) child=NULL;
    if(action==CHECK_RELEASE) {
        child=g_subprocess_new(flags,NULL,"curl","--disable","--silent","--fail","--max-time","12",
            "--max-filesize","1048576","https://api.github.com/repos/5aranx/kaze-browser/releases/latest",NULL);
    } else {
        if(private_mode)return;
        const char *timer=g_object_get_data(G_OBJECT(button),"timer");
        if(action==TIMER_STATUS)
            child=g_subprocess_new(flags,NULL,"systemctl","--user","is-enabled",timer,NULL);
        else
            child=g_subprocess_new(flags,NULL,"systemctl","--user","--now",
                action==TIMER_ENABLE ? "enable" : "disable",timer,NULL);
    }
    if(!child) {
        gtk_button_set_label(button,action==CHECK_RELEASE ? "Install curl to check" : "Requires systemd");
        return;
    }
    if(action==CHECK_RELEASE)
        gtk_label_set_text(g_object_get_data(G_OBJECT(button),"release-status"),"Contacting GitHub…");
    gtk_widget_set_sensitive(GTK_WIDGET(button),FALSE);
    gtk_button_set_label(button,action<=TIMER_STATUS ? "Checking…" : "Updating schedule…");
    GWeakRef *weak=g_new(GWeakRef,1);
    g_weak_ref_init(weak,button);
    g_subprocess_communicate_utf8_async(child,NULL,NULL,update_result,weak);
}
static void schedule_mapped(GtkWidget *button,gpointer unused) {
    if(!g_object_get_data(G_OBJECT(button),"queried")) {
        g_object_set_data(G_OBJECT(button),"queried",GINT_TO_POINTER(1));
        run_update(GTK_BUTTON(button),NULL);
    }
}
static void update_settings(GtkWidget *stack) {
    GtkWidget *box=settings_page(stack,"Updates","Kaze " KAZE_VERSION);
    GtkWidget *status=gtk_label_new("Check GitHub for a stable release. This sends no browsing history and installs nothing.");
    gtk_label_set_xalign(GTK_LABEL(status),0);
    gtk_label_set_line_wrap(GTK_LABEL(status),TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(status),44);
    gtk_widget_set_name(status,"settings-note");
    gtk_container_add(GTK_CONTAINER(box),status);
    GtkWidget *check=gtk_button_new_with_label("Check for updates");
    g_object_set_data_full(G_OBJECT(check),"release-status",g_object_ref(status),g_object_unref);
    g_signal_connect(check,"clicked",G_CALLBACK(run_update),NULL);
    gtk_container_add(GTK_CONTAINER(box),check);
    GtkWidget *link=gtk_link_button_new_with_label("https://github.com/5aranx/kaze-browser/releases/latest","Open release in default browser");
    gtk_container_add(GTK_CONTAINER(box),link);
    if(private_mode) {
        settings_note(box,"Open a Standard window to manage weekly EasyList updates.");
        return;
    }
    settings_note(box,"Weekly EasyList updates use Python 3 and a systemd user timer to download ad domains from GitHub, even when Kaze is closed. Schedule changes apply immediately. Manage site exceptions in Privacy.");
    g_autofree char *exe=g_file_read_link("/proc/self/exe",NULL);
    gboolean arch=exe && g_str_has_suffix(exe,"/kaze-browser");
    GtkWidget *schedule=gtk_button_new_with_label("Check schedule");
    g_object_set_data(G_OBJECT(schedule),"timer",arch ? "kaze-browser-filters.timer" : "kaze-filters.timer");
    update_action(GTK_BUTTON(schedule),TIMER_STATUS);
    g_signal_connect(schedule,"map",G_CALLBACK(schedule_mapped),NULL);
    g_signal_connect(schedule,"clicked",G_CALLBACK(run_update),NULL);
    gtk_container_add(GTK_CONTAINER(box),schedule);
}

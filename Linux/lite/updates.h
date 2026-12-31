// No network or polling at startup. Only an explicit check contacts GitHub.
// Only explicitly enabled systemd user timers download updates in the background.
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
static void update_action(GtkWidget *button,enum UpdateAction action) {
    g_object_set_data(G_OBJECT(button),"action",GINT_TO_POINTER(action));
}
static void update_result(GObject *source,GAsyncResult *result,gpointer data) {
    // The settings dialog may already have closed.
    GWeakRef *weak=data;
    g_autoptr(GtkWidget) button=g_weak_ref_get(weak);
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
        gtk_button_set_label(GTK_BUTTON(button),"Check again");
    } else {
        if(output)g_strstrip(output);
        gboolean enabled=action==TIMER_STATUS ? !g_strcmp0(output,"enabled") : action==TIMER_ENABLE;
        // is-enabled returns nonzero for a disabled but installed timer.
        if(action==TIMER_STATUS && read_ok && !g_strcmp0(output,"disabled"))ok=TRUE;
        else if(action==TIMER_STATUS && !enabled)ok=FALSE;
        GtkLabel *label=g_object_get_data(G_OBJECT(button),"timer-label");
        const char *title=g_object_get_data(G_OBJECT(button),"title");
        if(!ok) {
            g_autofree char *message=g_strdup_printf("%s unavailable. Reopen to retry.",title);
            gtk_label_set_text(label,message);
            gtk_switch_set_active(GTK_SWITCH(button),gtk_switch_get_state(GTK_SWITCH(button)));
            return;
        }
        // Ignore state changes while restoring the actual systemd state.
        gtk_switch_set_state(GTK_SWITCH(button),enabled);
        gtk_label_set_text(label,title);
    }
    gtk_widget_set_sensitive(button,TRUE);
}
static void run_update(GtkWidget *button,gpointer unused) {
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
    if(action==CHECK_RELEASE) {
        if(!child) {
            gtk_button_set_label(GTK_BUTTON(button),"Install curl to check");
            return;
        }
        gtk_label_set_text(g_object_get_data(G_OBJECT(button),"release-status"),"Contacting GitHub…");
        gtk_widget_set_sensitive(button,FALSE);
        gtk_button_set_label(GTK_BUTTON(button),"Checking…");
    } else {
        GtkLabel *label=g_object_get_data(G_OBJECT(button),"timer-label");
        gtk_widget_set_sensitive(button,FALSE);
        gtk_label_set_text(label,!child ? "Requires systemd" :
            action==TIMER_STATUS ? "Checking schedule…" : "Updating schedule…");
        if(!child)return;
    }
    GWeakRef *weak=g_new(GWeakRef,1);
    g_weak_ref_init(weak,button);
    g_subprocess_communicate_utf8_async(child,NULL,NULL,update_result,weak);
}
static void schedule_mapped(GtkWidget *button,gpointer unused) {
    if(!g_object_get_data(G_OBJECT(button),"queried")) {
        g_object_set_data(G_OBJECT(button),"queried",GINT_TO_POINTER(1));
        run_update(button,NULL);
    }
}
static gboolean change_schedule(GtkSwitch *control,gboolean enabled,gpointer unused) {
    GtkWidget *widget=GTK_WIDGET(control);
    if(!gtk_widget_get_sensitive(widget))return FALSE;
    update_action(widget,enabled ? TIMER_ENABLE : TIMER_DISABLE);
    run_update(widget,NULL);
    return TRUE; // Wait for systemd before committing the switch state.
}
static void timer_row(GtkWidget *box,const char *title,const char *timer) {
    GtkWidget *row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,10);
    GtkWidget *label=gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(label),0);
    gtk_label_set_line_wrap(GTK_LABEL(label),TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(label),30);
    gtk_box_pack_start(GTK_BOX(row),label,TRUE,TRUE,0);
    GtkWidget *control=gtk_switch_new();
    gtk_widget_set_valign(control,GTK_ALIGN_CENTER);
    gtk_widget_set_sensitive(control,FALSE);
    atk_object_set_name(gtk_widget_get_accessible(control),title);
    g_object_set_data_full(G_OBJECT(control),"timer-label",g_object_ref(label),g_object_unref);
    g_object_set_data_full(G_OBJECT(control),"title",g_strdup(title),g_free);
    g_object_set_data_full(G_OBJECT(control),"timer",g_strdup(timer),g_free);
    update_action(control,TIMER_STATUS);
    g_signal_connect(control,"map",G_CALLBACK(schedule_mapped),NULL);
    g_signal_connect(control,"state-set",G_CALLBACK(change_schedule),NULL);
    gtk_box_pack_end(GTK_BOX(row),control,FALSE,FALSE,0);
    gtk_container_add(GTK_CONTAINER(box),row);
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
        settings_note(box,"Open a Standard window to manage automatic updates.");
        return;
    }
    g_autofree char *exe=g_file_read_link("/proc/self/exe",NULL);
    gboolean arch=!g_strcmp0(exe,"/usr/bin/kaze-browser");
    if(arch) {
        settings_note(box,"Pacman manages this installation. Use the signed Arch installer to update Kaze.");
        gtk_container_add(GTK_CONTAINER(box),gtk_link_button_new_with_label(
            "https://github.com/5aranx/kaze-browser#arch-linux","Arch update instructions"));
    } else {
        // Only the per-user installer owns this link and daily timer. A
        // portable copy must not silently schedule updates for another build.
        g_autofree char *link=g_build_filename(g_get_home_dir(),".local","bin","kaze",NULL);
        g_autofree char *target=g_file_read_link(link,NULL);
        g_autofree char *release=g_build_filename(g_get_user_data_dir(),"kaze","releases",
            "kaze-" KAZE_VERSION,NULL);
        if(!exe || g_strcmp0(exe,target) || g_strcmp0(exe,release)) {
            settings_note(box,"Install the portable archive with ./install.sh to manage automatic updates.");
            return;
        }
        timer_row(box,"Daily browser updates","kaze-browser.timer");
        settings_note(box,"Download and install stable GitHub releases for this user. Restart Kaze to use a new version.");
    }
    timer_row(box,"Weekly EasyList updates",arch ? "kaze-browser-filters.timer" : "kaze-filters.timer");
    settings_note(box,"Schedules apply immediately and use Python 3 and systemd to contact GitHub even when Kaze is closed. Manage site exceptions in Privacy.");
}

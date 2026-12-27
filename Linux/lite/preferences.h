static void select_space(GtkComboBox *picker,gpointer unused) {
    int n=gtk_combo_box_get_active(picker);
    if(n>=0 && (guint)n<spaces->len) {wanted_space=n;send_event(52);}
}
static gboolean focus_pane(GtkWidget *widget,GdkEventFocus *event,gpointer unused) {
    guint i;
    if(companion && widget==GTK_WIDGET(companion) && g_ptr_array_find(views,companion,&i))
        send_event(100+i);
    return FALSE;
}
static void position_rail(void) {
    gtk_widget_queue_draw(rail_symbol);
    gtk_widget_set_direction(split,right_rail ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR);
    gtk_widget_set_halign(edge,right_rail ? GTK_ALIGN_END : GTK_ALIGN_START);
    gtk_widget_set_margin_start(rail,auto_hide && !right_rail ? 8 : 0);
    gtk_widget_set_margin_end(rail,auto_hide && right_rail ? 8 : 0);
    gtk_widget_set_margin_start(content_frame,auto_hide || right_rail ? 10 : 0);
    gtk_widget_set_margin_end(content_frame,auto_hide || !right_rail ? 10 : 0);
    gtk_button_set_image(GTK_BUTTON(fold),gtk_image_new_from_icon_name(
        compact != right_rail ? "go-next-symbolic" : "go-previous-symbolic",GTK_ICON_SIZE_MENU));
}
static void configure_motion(void) {
    gboolean enabled=motion_enabled();
    gtk_revealer_set_transition_duration(GTK_REVEALER(top_slide),enabled ? 180*speed/100 : 0);
    gtk_widget_set_opacity(launcher,1);
}
static GtkWidget *option(GtkWidget *box,const char *title,gboolean state) {
    GtkWidget *check=gtk_check_button_new_with_label(title);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check),state);
    gtk_container_add(GTK_CONTAINER(box),check);
    return check;
}
static void show_settings(void) {
    GtkWidget *dialog=gtk_dialog_new_with_buttons("Kaze Settings",GTK_WINDOW(window),
        GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT,"Cancel",GTK_RESPONSE_CANCEL,
        "Save",GTK_RESPONSE_ACCEPT,NULL);
    GtkWidget *scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_window_set_default_size(GTK_WINDOW(dialog),440,560);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),scroll,TRUE,TRUE,0);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,9);
    gtk_container_add(GTK_CONTAINER(scroll),box);
    gtk_container_set_border_width(GTK_CONTAINER(box),18);
    GtkWidget *theme=option(box,"Use Mist (light) instead of Dusk (dark)",light);
    gboolean supported=supports_glass();
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new(supported?
        "Toolbar and sidebar opacity (%)":"Transparency requires a composited display"));
    GtkWidget *opacity=gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,35,100,1);
    gtk_scale_set_digits(GTK_SCALE(opacity),0);
    gtk_range_set_value(GTK_RANGE(opacity),chrome_opacity);
    gtk_widget_set_sensitive(opacity,supported);
    gtk_container_add(GTK_CONTAINER(box),opacity);
    g_autofree char *host=site_host(view);
    GtkWidget *pages=option(box,"Make website backgrounds translucent",transparent_sites);
    gtk_widget_set_sensitive(pages,supported);
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new("Website backdrop opacity (%) · 100 is solid"));
    GtkWidget *backdrop=gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,35,100,1);
    gtk_scale_set_digits(GTK_SCALE(backdrop),0);
    gtk_range_set_value(GTK_RANGE(backdrop),website_opacity);
    if(supported)g_object_bind_property(pages,"active",backdrop,"sensitive",G_BINDING_SYNC_CREATE);
    else gtk_widget_set_sensitive(backdrop,FALSE);
    gtk_container_add(GTK_CONTAINER(box),backdrop);
    GtkWidget *solid=NULL;
    if(host){
        g_autofree char *name=g_strdup_printf("Keep %.80s opaque",host);
        solid=option(box,name,g_hash_table_contains(solid_hosts,host));
    }
    GtkWidget *side=option(box,"Place sidebar on the right",right_rail);
    GtkWidget *motion=option(box,"Reduce motion",reduce_motion);
    GtkWidget *blocking=option(box,"Block ads and trackers",shield);
    GtkWidget *exception=NULL;
    if(host) {
        g_autofree char *label=g_strdup_printf("Allow ads on %.96s",host);
        exception=option(box,label,g_hash_table_contains(allowed,host));
    }
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new("Reload open pages after changing blocking."));
    gtk_container_add(GTK_CONTAINER(box),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new("Sleep inactive tabs after (minutes, 0 = off)"));
    GtkWidget *delay=gtk_spin_button_new_with_range(0,1440,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(delay),sleep_minutes);
    gtk_container_add(GTK_CONTAINER(box),delay);
    gtk_container_add(GTK_CONTAINER(box),gtk_label_new("Maximum live tabs (0 = unlimited)"));
    GtkWidget *limit=gtk_spin_button_new_with_range(0,100,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(limit),live_limit);
    gtk_container_add(GTK_CONTAINER(box),limit);
    GtkWidget *note=gtk_label_new("Sleeping tabs reload from their URLs. Active media, detected edits, loading pages and split tabs stay awake. Immediate Memory Saver can unload pinned tabs. Save work before switching.");
    gtk_label_set_line_wrap(GTK_LABEL(note),TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(note),44);
    gtk_container_add(GTK_CONTAINER(box),note);
    gtk_widget_show_all(dialog);
    if(gtk_dialog_run(GTK_DIALOG(dialog))==GTK_RESPONSE_ACCEPT) {
        light=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(theme));
        chrome_opacity=(int)gtk_range_get_value(GTK_RANGE(opacity));
        website_opacity=(int)gtk_range_get_value(GTK_RANGE(backdrop));
        g_key_file_set_integer(session,"window","websiteOpacity",website_opacity);
        transparent_sites=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pages));
        if(solid){
            if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(solid)))
                g_hash_table_add(solid_hosts,g_strdup(host));
            else g_hash_table_remove(solid_hosts,host);
        }
        reduce_motion=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(motion));
        right_rail=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(side));
        position_rail();
        configure_motion();
        apply_palette();
        gtk_button_set_label(GTK_BUTTON(theme_item),theme_switch_label());
        sleep_minutes=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(delay));
        live_limit=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(limit));
        schedule_sleep();
        if(exception) {
            if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(exception)))
                g_hash_table_add(allowed,g_strdup(host));
            else g_hash_table_remove(allowed,host);
            refresh_scripts();
        }
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(block_item),
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(blocking)));
        for(guint i=0;i<views->len;i++) if(views->pdata[i]) set_filter(views->pdata[i]);
        session_save();
    }
    gtk_widget_destroy(dialog);
}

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
enum { EDGE_DWELL_MS=300 };
static guint edge_dwell=EDGE_DWELL_MS;
static void fold_indicator(void){
    const char *icon=auto_hide ? "view-pin-symbolic" :
        (compact != right_rail ? "go-next-symbolic" : "go-previous-symbolic");
    if(auto_hide && !gtk_icon_theme_has_icon(gtk_icon_theme_get_default(),icon))
        icon="sidebar-show-symbolic";
    if(auto_hide && !gtk_icon_theme_has_icon(gtk_icon_theme_get_default(),icon))
        icon="emblem-favorite-symbolic";
    gtk_button_set_image(GTK_BUTTON(fold),gtk_image_new_from_icon_name(icon,GTK_ICON_SIZE_MENU));
    gtk_widget_set_tooltip_text(fold,auto_hide ? "Keep controls visible" :
        (compact ? "Expand sidebar" : "Minimize sidebar"));
}
static void position_rail(void) {
    gtk_widget_queue_draw(rail_symbol);
    gtk_widget_set_direction(split,right_rail ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR);
    gtk_widget_set_halign(edge,right_rail ? GTK_ALIGN_END : GTK_ALIGN_START);
    gtk_widget_set_margin_start(rail,auto_hide && !right_rail ? 8 : 0);
    gtk_widget_set_margin_end(rail,auto_hide && right_rail ? 8 : 0);
    gtk_widget_set_margin_start(content_frame,auto_hide || right_rail ? 10 : 0);
    gtk_widget_set_margin_end(content_frame,auto_hide || !right_rail ? 10 : 0);
    fold_indicator();
}
static void configure_motion(void) {
    gboolean enabled=motion_enabled();
    gtk_revealer_set_transition_duration(GTK_REVEALER(top_slide),enabled ? 180*speed/100 : 0);
    gtk_widget_set_opacity(launcher,1);
}
static GtkWidget *option(GtkWidget *box,const char *title,gboolean state) {
    GtkWidget *check=gtk_check_button_new_with_label(title);
    GtkLabel *label=GTK_LABEL(gtk_bin_get_child(GTK_BIN(check)));
    gtk_label_set_line_wrap(label,TRUE);
    gtk_label_set_line_wrap_mode(label,PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(label,45);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check),state);
    gtk_container_add(GTK_CONTAINER(box),check);
    return check;
}
static GtkWidget *settings_page(GtkWidget *stack,const char *name,const char *title) {
    GtkWidget *scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_stack_add_titled(GTK_STACK(stack),scroll,name,name);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_container_add(GTK_CONTAINER(scroll),box);
    gtk_container_set_border_width(GTK_CONTAINER(box),20);
    GtkWidget *heading=gtk_label_new(title);
    gtk_widget_set_name(heading,"settings-title");
    gtk_label_set_xalign(GTK_LABEL(heading),0);
    gtk_container_add(GTK_CONTAINER(box),heading);
    return box;
}
static void settings_note(GtkWidget *box,const char *text) {
    GtkWidget *note=gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(note),0);
    gtk_label_set_line_wrap(GTK_LABEL(note),TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(note),44);
    gtk_widget_set_name(note,"settings-note");
    gtk_container_add(GTK_CONTAINER(box),note);
}
// Index by the same stable workspace slot as the storage container. A rename
// keeps its colors, and private sessions never write these keys to disk.
static const struct { const char *name, *mist, *dusk; } accents[]={
    {"Iris · default","",""},
    {"Pine","@define-color accent #18634f; @define-color tint #aedcc8;",
            "@define-color accent #88e1be; @define-color tint #22504b;"},
    {"Ocean","@define-color accent #1b5e95; @define-color tint #acd5ed;",
             "@define-color accent #9cd7ff; @define-color tint #234666;"},
    {"Sakura","@define-color accent #963e63; @define-color tint #f3cbd8;",
              "@define-color accent #ffb5d0; @define-color tint #603a55;"},
    {"Maple","@define-color accent #8c4a21; @define-color tint #f3d0ac;",
             "@define-color accent #ffc08c; @define-color tint #5e4338;"}
};
static guint space_accent(guint space) {
    char key[32];
    g_snprintf(key,sizeof key,"accent%u",space);
    guint index=g_key_file_get_integer(session,"workspaces",key,NULL);
    return index<G_N_ELEMENTS(accents)?index:0;
}
static const char *workspace_accent_css(void) {
    guint index=space_accent(active_space);
    return light ? accents[index].mist : accents[index].dusk;
}
static GtkWidget *accent_picker(GtkWidget *box,guint space) {
    GtkWidget *picker=gtk_combo_box_text_new();
    for(guint i=0;i<G_N_ELEMENTS(accents);i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(picker),accents[i].name);
    gtk_combo_box_set_active(GTK_COMBO_BOX(picker),space_accent(space));
    gtk_container_add(GTK_CONTAINER(box),picker);
    return picker;
}
static void save_accent(GtkWidget *picker,guint space) {
    char key[32];
    g_snprintf(key,sizeof key,"accent%u",space);
    g_key_file_set_integer(session,"workspaces",key,gtk_combo_box_get_active(GTK_COMBO_BOX(picker)));
}
#include "updates.h"
static void show_settings(void) {
    GtkWidget *dialog=gtk_dialog_new_with_buttons("Kaze Settings",GTK_WINDOW(window),
        GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT,"Cancel",GTK_RESPONSE_CANCEL,
        "Save",GTK_RESPONSE_ACCEPT,NULL);
    gtk_widget_set_name(dialog,"kaze-settings");
    gtk_window_set_default_size(GTK_WINDOW(dialog),610,530);
    GtkWidget *layout=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),layout,TRUE,TRUE,0);
    GtkWidget *stack=gtk_stack_new(),*navigation=gtk_stack_sidebar_new();
    gtk_stack_set_transition_type(GTK_STACK(stack),motion_enabled() ?
        GTK_STACK_TRANSITION_TYPE_CROSSFADE : GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_stack_set_transition_duration(GTK_STACK(stack),140);
    gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(navigation),GTK_STACK(stack));
    gtk_box_pack_start(GTK_BOX(layout),navigation,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(layout),stack,TRUE,TRUE,0);
    GtkWidget *box=settings_page(stack,"Appearance","Theme and transparency");
    GtkWidget *theme=option(box,"Use the light Mist theme",light);
    settings_note(box,"Accent for this workspace");
    GtkWidget *accent=accent_picker(box,active_space);
    gboolean supported=supports_glass();
    settings_note(box,supported?"Toolbar and sidebar opacity (%)":"Transparency requires a composited display");
    GtkWidget *opacity=gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,35,100,1);
    gtk_scale_set_digits(GTK_SCALE(opacity),0);
    gtk_range_set_value(GTK_RANGE(opacity),chrome_opacity);
    gtk_widget_set_sensitive(opacity,supported);
    gtk_container_add(GTK_CONTAINER(box),opacity);
    g_autofree char *host=site_host(view);
    GtkWidget *pages=option(box,"Make website backgrounds translucent",transparent_sites);
    gtk_widget_set_sensitive(pages,supported);
    settings_note(box,"Website backdrop opacity (%) · 100 is solid");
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
    box=settings_page(stack,"Layout","Sidebar and controls");
    GtkWidget *mode=gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode),"Expanded sidebar");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode),"Compact icon rail");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode),"Wind · floating controls");
    gtk_combo_box_set_active(GTK_COMBO_BOX(mode),auto_hide?2:(compact?1:0));
    gtk_container_add(GTK_CONTAINER(box),mode);
    GtkWidget *side=option(box,"Place sidebar on the right",right_rail);
    GtkWidget *motion=option(box,"Reduce motion",reduce_motion);
    settings_note(box,"Wind mode waits at the screen edge before revealing the sidebar. Adjust this delay in milliseconds.");
    GtkWidget *dwell=gtk_spin_button_new_with_range(100,1000,25);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(dwell),edge_dwell);
    gtk_container_add(GTK_CONTAINER(box),dwell);
    settings_note(box,"Ctrl+S toggles the compact rail. Ctrl+Alt+S toggles Wind mode.");
    box=settings_page(stack,"Privacy","Content blocking");
    GtkWidget *blocking=option(box,"Block ads and trackers",shield);
    GtkWidget *exception=NULL;
    if(host) {
        g_autofree char *label=g_strdup_printf("Allow ads on %.96s",host);
        exception=option(box,label,g_hash_table_contains(allowed,host));
        g_object_bind_property(blocking,"active",exception,"sensitive",G_BINDING_SYNC_CREATE);
    }
    settings_note(box,"Reload open pages after changing blocking. Open a website to change its individual permissions.");
    GtkWidget *strict=option(box,"Limit WebGL fingerprinting on new pages",strict_surface);
    if(private_mode)settings_note(box,"These settings apply to this private session only.");
    box=settings_page(stack,"Memory","Sleeping tabs");
    GtkWidget *low=option(box,"Sleep idle tabs under memory pressure or during playback",adaptive);
    settings_note(box,"Sleep inactive tabs after (minutes, 0 = off)");
    GtkWidget *delay=gtk_spin_button_new_with_range(0,1440,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(delay),sleep_minutes);
    gtk_container_add(GTK_CONTAINER(box),delay);
    settings_note(box,"Maximum live tabs (2 recommended, 0 = unlimited)");
    GtkWidget *limit=gtk_spin_button_new_with_range(0,100,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(limit),live_limit);
    gtk_container_add(GTK_CONTAINER(box),limit);
    settings_note(box,"Sleeping tabs reload from their URLs. Active media, detected edits, loading pages and split tabs stay awake. Immediate Memory Saver can unload pinned tabs. Save work before switching.");
    GtkWidget *avc=option(box,"Prefer H.264 on YouTube",prefer_avc);
    settings_note(box,"Use this if your GPU decodes H.264 but not VP9. Higher resolutions or some streams may be unavailable. Reload YouTube after saving.");
    decoder_status(box);
    update_settings(stack);
    gtk_widget_show_all(dialog);
    if(gtk_dialog_run(GTK_DIALOG(dialog))==GTK_RESPONSE_ACCEPT) {
        save_accent(accent,active_space);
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
        edge_dwell=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(dwell));
        g_key_file_set_integer(session,"window","sidebarDwell",edge_dwell);
        adaptive=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(low));
        strict_surface=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(strict));
        int layout_mode=gtk_combo_box_get_active(GTK_COMBO_BOX(mode));
        if(auto_hide!=(layout_mode==2))toggle_hide(NULL,NULL);
        if(!auto_hide && compact!=(layout_mode==1))toggle_tabs(NULL,NULL);
        position_rail();
        configure_motion();
        apply_palette();
        gtk_button_set_label(GTK_BUTTON(theme_item),theme_switch_label());
        sleep_minutes=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(delay));
        guint previous_limit=live_limit;
        live_limit=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(limit));
        if(live_limit && live_limit!=previous_limit && !saver)sleep_idle(NULL);
        schedule_sleep();
        gboolean changed_codec=prefer_avc!=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(avc));
        prefer_avc=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(avc));
        g_key_file_set_boolean(session,"window","youtubeAVC",prefer_avc);
        if(exception) {
            if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(exception)))
                g_hash_table_add(allowed,g_strdup(host));
            else g_hash_table_remove(allowed,host);
        }
        if(exception || changed_codec)refresh_scripts();
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(block_item),
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(blocking)));
        for(guint i=0;i<views->len;i++) if(views->pdata[i]) set_filter(views->pdata[i]);
        session_save();
    }
    gtk_widget_destroy(dialog);
}

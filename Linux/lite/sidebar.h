// The tab vector owns order. Keep WebKit views aligned without reloading pages.
static int source_index, dest_index;
static char *folder_input;
static GtkWidget *essentials;
static GHashTable *branches, *closed_folders;
int ui_target(int which) {
    if(which==3)return spaces->len;
    if(which==2)return wanted_space;
    return which ? dest_index : source_index;
}
void ui_meta(int index,int field,const unsigned char *text,size_t length) {
    if(!length)return;
    g_autofree char *group=g_strdup_printf("tab%d",index);
    g_autofree char *value=g_strndup((const char *)text,length);
    g_key_file_set_string(session,group,field?"original":"alias",value);
}
static char *tab_value(int index,const char *key) {
    g_autofree char *group=g_strdup_printf("tab%d",index);
    return g_key_file_get_string(session,group,key,NULL);
}
static void move_to_space(GtkMenuItem *item,gpointer data) {
    wanted_space=GPOINTER_TO_INT(data);
    if(wanted_space!=ui_restore(-3-source_index)) send_event(53);
}
static void drop_folder(GtkWidget *widget,GdkDragContext *ctx,gint x,gint y,GtkSelectionData *sel,
                        guint info,guint time,gpointer data) {
    if(gtk_selection_data_get_length(sel)!=sizeof source_index)return;
    memcpy(&source_index,gtk_selection_data_get_data(sel),sizeof source_index);
    g_free(folder_input);
    folder_input=g_strdup(strchr(data,'/')+1);
    send_event(41);
}
void ui_move(int from, int to) {
    g_ptr_array_set_size(views,MAX(views->len,(guint)MAX(from,to)+1));
    gpointer item=g_ptr_array_remove_index(views,from);
    g_ptr_array_insert(views,to,item);
    if (current==from) current=to;
    else if (from<current && current<=to) current--;
    else if (to<=current && current<from) current++;
}
void ui_folder(int index,const unsigned char *path,size_t length) {
    if (!length) return;
    g_autofree char *group=g_strdup_printf("tab%d",index);
    g_autofree char *value=g_strndup((const char *)path,length);
    g_key_file_set_string(session,group,"folder",value);
}
static char *folder_path(int index) {
    g_autofree char *group=g_strdup_printf("tab%d",index);
    return g_key_file_get_string(session,group,"folder",NULL);
}
static void organize(GtkMenuItem *item,gpointer data) {
    int action=GPOINTER_TO_INT(data);
    WebKitWebView *web=(guint)source_index<views->len?views->pdata[source_index]:NULL;
    if(action==55){
        if(web)wk.web_view_set_is_muted(web,!wk.web_view_get_is_muted(web));
        return;
    }
    if(action==56){
        if(!protected_tab(web) && reloadable_page(web)){discard(source_index);schedule_trim();}
        return;
    }
    if (action==41 || action==49 || action==50) {
        gboolean rename=action==49;
        GtkWidget *dlg=gtk_dialog_new_with_buttons(rename?"Rename tab":action==50?"Rename folder":"Move to folder",GTK_WINDOW(window),GTK_DIALOG_MODAL,
            "Cancel",GTK_RESPONSE_CANCEL,"Save",GTK_RESPONSE_ACCEPT,NULL);
        GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dlg));
        gtk_container_set_border_width(GTK_CONTAINER(box),16);
        gtk_box_set_spacing(GTK_BOX(box),10);
        gtk_container_add(GTK_CONTAINER(box),gtk_label_new(rename?"Leave blank for the page title.":"Use / for subfolders. Leave blank to remove from folder."));
        GtkWidget *field=gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(field),rename?"Tab name":"Projects / Research");
        gtk_entry_set_max_length(GTK_ENTRY(field),120);
        g_autofree char *path=rename?tab_value(source_index,"alias"):folder_path(source_index);
        if (path) gtk_entry_set_text(GTK_ENTRY(field),path);
        gtk_container_add(GTK_CONTAINER(box),field);
        gtk_dialog_set_default_response(GTK_DIALOG(dlg),GTK_RESPONSE_ACCEPT);
        gtk_entry_set_activates_default(GTK_ENTRY(field),TRUE);
        gtk_widget_show_all(dlg);
        int response=gtk_dialog_run(GTK_DIALOG(dlg));
        g_auto(GStrv) parts=g_strsplit(gtk_entry_get_text(GTK_ENTRY(field)),rename?"\n":"/",6);
        gtk_widget_destroy(dlg);
        if (response!=GTK_RESPONSE_ACCEPT) return;
        g_autoptr(GString) clean=g_string_new(NULL);
        for (char **p=parts; *p; p++) {
            if (!*g_strstrip(*p)) continue;
            if (clean->len) g_string_append_c(clean,'/');
            g_string_append(clean,*p);
        }
        g_free(folder_input);
        folder_input=g_strdup(clean->str);
    }
    send_event(action);
}
static gboolean row_press(GtkWidget *button,GdkEventButton *e,gpointer data) {
    if (e->button!=3 || e->type!=GDK_BUTTON_PRESS) return FALSE;
    source_index=GPOINTER_TO_INT(data);
    int rank=ui_restore(source_index);
    WebKitWebView *web=(guint)source_index<views->len?views->pdata[source_index]:NULL;
    g_autofree char *folder=folder_path(source_index);
    const char *labels[]={rank==2?"Remove from Essentials":"Add to Essentials",
        "Move to folder…",rank==1?"Unpin tab":"Pin tab","Rename tab…","Duplicate tab",
        "Reset to pinned address","Rename folder…","Group workspace by site",
        web && wk.web_view_get_is_muted(web)?"Unmute tab":"Mute tab","Unload tab"};
    int ids[]={40,41,42,49,47,48,50,51,55,56};
    GtkWidget *menu=gtk_menu_new();
    for (guint i=0;i<G_N_ELEMENTS(ids);i++) {
        if((ids[i]==48 && !rank) || (ids[i]==50 && !folder) ||
           (ids[i]==55 && !web) || (ids[i]==56 && (protected_tab(web) || !reloadable_page(web))))continue;
        GtkWidget *item=labels[i]?gtk_menu_item_new_with_label(labels[i]):gtk_separator_menu_item_new();
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
        if (labels[i]) g_signal_connect(item,"activate",G_CALLBACK(organize),GINT_TO_POINTER(ids[i]));
    }
    GtkWidget *move=gtk_menu_item_new_with_label("Move to workspace");
    GtkWidget *sub=gtk_menu_new();
    for(guint i=0;i<spaces->len;i++){
        GtkWidget *item=gtk_menu_item_new_with_label(spaces->pdata[i]);
        gtk_menu_shell_append(GTK_MENU_SHELL(sub),item);
        g_signal_connect(item,"activate",G_CALLBACK(move_to_space),GINT_TO_POINTER(i));
    }
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(move),sub);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu),move);
    g_signal_connect_swapped(menu,"selection-done",G_CALLBACK(gtk_widget_destroy),menu);
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu),(GdkEvent *)e);
    return TRUE;
}
static void drag_tab(GtkWidget *button,GdkDragContext *ctx,GtkSelectionData *sel,
                     guint info,guint time,gpointer data) {
    gint index=GPOINTER_TO_INT(data);
    gtk_selection_data_set(sel,gtk_selection_data_get_target(sel),8,(guchar *)&index,sizeof index);
}
static void drop_tab(GtkWidget *button,GdkDragContext *ctx,gint x,gint y,GtkSelectionData *sel,
                     guint info,guint time,gpointer data) {
    gboolean valid=gtk_selection_data_get_length(sel)==sizeof(gint);
    if (valid) {
        memcpy(&source_index,gtk_selection_data_get_data(sel),sizeof source_index);
        dest_index=GPOINTER_TO_INT(data);
        send_event(43);
    }
    // GTK_DEST_DEFAULT_DROP completes the operation after this signal.
}
static void folder_toggle(GtkExpander *exp,GParamSpec *p,gpointer key) {
    if (gtk_expander_get_expanded(exp)) g_hash_table_remove(closed_folders,key);
    else g_hash_table_add(closed_folders,g_strdup(key));
}
static GtkWidget *folder_parent(int index) {
    g_autofree char *path=folder_path(index);
    if (!path || !*path || (compact && !auto_hide)) return rows;
    if (!branches) branches=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    if (!closed_folders) closed_folders=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    GtkWidget *parent=rows;
    g_auto(GStrv) parts=g_strsplit(path,"/",6);
    g_autoptr(GString) key=g_string_new(NULL);
    g_string_append_printf(key,"%d",ui_restore(-3-index));
    for (char **p=parts; *p; p++) {
        g_string_append_printf(key,"/%s",*p);
        GtkWidget *child=g_hash_table_lookup(branches,key->str);
        if (!child) {
            GtkWidget *exp=gtk_expander_new(*p);
            GtkLabel *title=GTK_LABEL(gtk_expander_get_label_widget(GTK_EXPANDER(exp)));
            gtk_label_set_ellipsize(title,PANGO_ELLIPSIZE_END);
            gtk_widget_set_margin_start(exp,6);
            gtk_expander_set_expanded(GTK_EXPANDER(exp),!g_hash_table_contains(closed_folders,key->str));
            char *id=g_strdup(key->str);
            g_object_set_data_full(G_OBJECT(exp),"path",id,g_free);
            GtkTargetEntry target={"application/x-kaze-tab",GTK_TARGET_SAME_APP,0};
            gtk_drag_dest_set(exp,GTK_DEST_DEFAULT_ALL,&target,1,GDK_ACTION_MOVE);
            g_signal_connect(exp,"drag-data-received",G_CALLBACK(drop_folder),id);
            g_signal_connect(exp,"notify::expanded",G_CALLBACK(folder_toggle),id);
            child=gtk_box_new(GTK_ORIENTATION_VERTICAL,3);
            gtk_container_add(GTK_CONTAINER(exp),child);
            gtk_container_add(GTK_CONTAINER(parent),exp);
            g_hash_table_insert(branches,g_strdup(key->str),child);
        }
        parent=child;
    }
    return parent;
}
static void attach_tab(GtkWidget *button,int i) {
    GtkTargetEntry target={"application/x-kaze-tab",GTK_TARGET_SAME_APP,0};
    gpointer data=GINT_TO_POINTER(i);
    g_signal_connect(button,"button-press-event",G_CALLBACK(row_press),data);
    gtk_drag_source_set(button,GDK_BUTTON1_MASK,&target,1,GDK_ACTION_MOVE);
    gtk_drag_dest_set(button,GTK_DEST_DEFAULT_ALL,&target,1,GDK_ACTION_MOVE);
    g_signal_connect(button,"drag-data-get",G_CALLBACK(drag_tab),data);
    g_signal_connect(button,"drag-data-received",G_CALLBACK(drop_tab),data);
    if (ui_restore(i)!=2) {
        gtk_container_add(GTK_CONTAINER(folder_parent(i)),button);
        return;
    }
    if (!essentials) {
        essentials=gtk_flow_box_new();
        gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(essentials),GTK_SELECTION_NONE);
        gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(essentials),TRUE);
        gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(essentials),1);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(essentials),5);
        gtk_container_add(GTK_CONTAINER(rows),essentials);
        gtk_container_add(GTK_CONTAINER(rows),gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    }
    gtk_widget_hide(g_object_get_data(G_OBJECT(button),"title"));
    gtk_widget_set_halign(gtk_bin_get_child(GTK_BIN(button)),GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(essentials),button);
}

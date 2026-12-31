static void workspace_dialog(gboolean rename) {
    GtkWidget *dlg=gtk_dialog_new_with_buttons(rename?"Rename workspace":"New isolated workspace",
        GTK_WINDOW(window),GTK_DIALOG_MODAL,"Cancel",GTK_RESPONSE_CANCEL,"Save",GTK_RESPONSE_ACCEPT,NULL);
    GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    gtk_container_set_border_width(GTK_CONTAINER(box),16);
    GtkWidget *field=gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(field),48);
    gtk_entry_set_placeholder_text(GTK_ENTRY(field),"Icon and name, e.g. ◇ Research");
    gtk_entry_set_width_chars(GTK_ENTRY(field),32);
    gtk_entry_set_activates_default(GTK_ENTRY(field),TRUE);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg),GTK_RESPONSE_ACCEPT);
    if(rename)gtk_entry_set_text(GTK_ENTRY(field),spaces->pdata[active_space]);
    gtk_container_add(GTK_CONTAINER(box),field);
    settings_note(box,"Workspace accent");
    GtkWidget *accent=accent_picker(box,rename?(guint)active_space:spaces->len);
    gtk_widget_show_all(dlg);
    if(gtk_dialog_run(GTK_DIALOG(dlg))==GTK_RESPONSE_ACCEPT){
        g_autofree char *name=g_strdup(gtk_entry_get_text(GTK_ENTRY(field)));
        if(*g_strstrip(name)){
            g_signal_handlers_block_by_func(space_picker,select_space,NULL);
            save_accent(accent,rename?(guint)active_space:spaces->len);
            if(rename){
                apply_palette();
                g_free(spaces->pdata[active_space]);
                spaces->pdata[active_space]=g_strdup(name);
                gtk_combo_box_text_remove(GTK_COMBO_BOX_TEXT(space_picker),active_space);
                gtk_combo_box_text_insert_text(GTK_COMBO_BOX_TEXT(space_picker),active_space,name);
                gtk_combo_box_set_active(GTK_COMBO_BOX(space_picker),active_space);
            } else {
                g_ptr_array_add(spaces,g_strdup(name));
                gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(space_picker),name);
                wanted_space=spaces->len-1;
                send_event(52);
            }
            g_signal_handlers_unblock_by_func(space_picker,select_space,NULL);
            session_save();
        }
    }
    gtk_widget_destroy(dlg);
}
static void swipe_space(GtkGestureSwipe *gesture,double vx,double vy,gpointer data) {
    if(fabs(vx)<180 || fabs(vx)<2*fabs(vy))return;
    wanted_space=(active_space+(vx<0?1:-1)+(int)spaces->len)%spaces->len;
    send_event(52);
}
static void sample_free(gpointer data){
    TaskSample *sample=data;
    g_hash_table_unref(sample->previous);
    g_free(sample);
}
// Read rollups away from GTK. Only one job may run per open dialog.
// The task retains the label (and therefore its sample) until completion.
static void sample_worker(GTask *task,gpointer label,gpointer data,GCancellable *cancel){
    TaskSample *sample=data;
    sample->now=g_get_monotonic_time();
    sample->current=g_hash_table_new_full(g_direct_hash,g_direct_equal,NULL,g_free);
    sample->delta=0;
    sample->partial=FALSE;
    sample->pss=tree_pss(getpid(),0,sample);
    g_hash_table_unref(sample->previous);
    sample->previous=sample->current;
    g_task_return_boolean(task,TRUE);
}
static void sample_ready(GObject *label,GAsyncResult *result,gpointer data){
    TaskSample *sample=data;
    sample->busy=FALSE;
    if(!gtk_widget_get_parent(GTK_WIDGET(label)))return;
    long hz=sysconf(_SC_CLK_TCK);
    g_autofree char *cpu=sample->last && sample->now>sample->last && hz>0 ?
        g_strdup_printf("%.1f%%",100.*sample->delta*G_USEC_PER_SEC/hz/(sample->now-sample->last)):
        g_strdup("…");
    sample->last=sample->now;
    guint sleeping=0;
    GtkListBox *list=g_object_get_data(label,"list");
    for(int i=0;i<recorded;i++){
        GtkListBoxRow *row=gtk_list_box_get_row_at_index(list,i);
        if(!row)break;
        GtkWidget *item=gtk_bin_get_child(GTK_BIN(row));
        WebKitWebView *w=(guint)i<views->len?views->pdata[i]:NULL;
        const char *state;
        if(!w){
            g_autofree char *url=tab_value(i,"url");
            state=url && *url?"Sleeping":"Home";
            if(url && *url)sleeping++;
        }else state=w==floating_view?"Floating":playing(w)?"Playing":w==view || w==companion?
            "Visible":wk.web_view_is_loading(w)?"Loading":"Background";
        g_autofree char *line=g_strdup_printf("%s  ·  %s",state,(char *)g_object_get_data(G_OBJECT(item),"title"));
        gtk_label_set_text(GTK_LABEL(item),line);
    }
    g_autofree char *summary=g_strdup_printf("CPU %s   ·   RAM %.1f MiB%s   ·   %u of %d tabs sleeping",
        cpu,sample->pss/1024.,sample->partial?"*":"",sleeping,recorded);
    gtk_label_set_text(GTK_LABEL(label),summary);
}
static gboolean sample_start(gpointer label){
    TaskSample *sample=g_object_get_data(label,"sample");
    if(!sample->busy){
        sample->busy=TRUE;
        GTask *task=g_task_new(label,NULL,sample_ready,sample);
        g_task_set_task_data(task,sample,NULL);
        g_task_run_in_thread(task,sample_worker);
        g_object_unref(task);
    }
    return G_SOURCE_CONTINUE;
}
static void task_manager(void) {
    GtkWidget *dlg=gtk_dialog_new_with_buttons("Kaze tasks",GTK_WINDOW(window),GTK_DIALOG_MODAL,
        "Close",GTK_RESPONSE_CLOSE,"Switch",1,"Unload selected",2,NULL);
    GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    gtk_container_set_border_width(GTK_CONTAINER(box),16);
    GtkWidget *summary=gtk_label_new("Measuring browser processes…");
    gtk_widget_set_margin_bottom(summary,12);
    gtk_widget_set_tooltip_text(summary,"CPU uses 100% per core. RAM is process-tree PSS. An asterisk indicates incomplete readings.");
    gtk_container_add(GTK_CONTAINER(box),summary);
    GtkWidget *scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_widget_set_size_request(scroll,480,300);
    gtk_container_add(GTK_CONTAINER(box),scroll);
    GtkWidget *list=gtk_list_box_new();
    gtk_container_add(GTK_CONTAINER(scroll),list);
    for(int i=0;i<recorded;i++){
        g_autofree char *title=tab_value(i,"title"), *alias=tab_value(i,"alias"), *url=tab_value(i,"url");
        char *line=g_strdup_printf("%s  ·  %s",(char *)spaces->pdata[ui_restore(-3-i)],
            alias?alias:title&&*title?title:url&&*url?url:"Home");
        GtkWidget *label=gtk_label_new(line);
        g_object_set_data_full(G_OBJECT(label),"title",line,g_free);
        gtk_label_set_ellipsize(GTK_LABEL(label),PANGO_ELLIPSIZE_END);
        gtk_label_set_xalign(GTK_LABEL(label),0);
        gtk_widget_set_margin_top(label,7);
        gtk_widget_set_margin_bottom(label,7);
        gtk_container_add(GTK_CONTAINER(list),label);
    }
    TaskSample *sample=g_new0(TaskSample,1);
    sample->previous=g_hash_table_new_full(g_direct_hash,g_direct_equal,NULL,g_free);
    g_object_set_data_full(G_OBJECT(summary),"sample",sample,sample_free);
    g_object_set_data(G_OBJECT(summary),"list",list);
    gtk_widget_show_all(dlg);
    sample_start(summary);
    guint timer=g_timeout_add(2000,sample_start,summary);
    int answer=gtk_dialog_run(GTK_DIALOG(dlg));
    g_source_remove(timer);
    GtkListBoxRow *row=gtk_list_box_get_selected_row(GTK_LIST_BOX(list));
    if(row){
        int i=gtk_list_box_row_get_index(row);
        if(answer==1)send_event(100+i);
        if(answer==2 && (guint)i<views->len){
            WebKitWebView *w=views->pdata[i];
            if(!protected_tab(w) && reloadable_page(w)){
                discard(i);schedule_trim();
            } else gtk_widget_error_bell(window);
        }
    }
    gtk_widget_destroy(dlg);
}
static void reader(void){
    if(!view)return;
    const char *js="(()=>{if(globalThis.kazeStyle){globalThis.kazeStyle.remove();globalThis.kazeStyle=null;return}"
        "let s=globalThis.kazeStyle=document.createElement('style');s.textContent='body{max-width:72ch!important;margin:3rem auto!important;padding:0 1.4rem!important;font:20px/1.75 serif!important}article,main,p{font:inherit!important}aside,nav,footer,[role=banner],article~*{display:none!important}img,video{max-width:100%!important;height:auto!important}';document.head.append(s)})();";
    wk.web_view_evaluate_javascript(view,js,-1,"kaze-reader",NULL,NULL,NULL,NULL);
}
static void apply_layout(void){
    for(int i=0;i<4;i++){
        gtk_widget_set_size_request(corners[i],curve,curve);
        gtk_widget_set_visible(corners[i],curve!=0);
    }
    gtk_widget_set_visible(second_bar,dual_toolbar);
    configure_motion();
}
static void customize(void) {
    GtkWidget *dlg=gtk_dialog_new_with_buttons("Customize Kaze",GTK_WINDOW(window),GTK_DIALOG_MODAL,
        "Cancel",GTK_RESPONSE_CANCEL,"Apply",GTK_RESPONSE_ACCEPT,NULL);
    GtkWidget *box=gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    gtk_container_set_border_width(GTK_CONTAINER(box),16);
    gtk_box_set_spacing(GTK_BOX(box),6);
    GtkWidget *dual=option(box,"Show a second toolbar for quick actions",dual_toolbar);
    GtkWidget *external=option(box,"Preview external links from pinned tabs and Essentials",external_peek);
    GtkWidget *low=option(box,"Sleep idle tabs under memory pressure or during playback",adaptive);
    GtkWidget *lean=option(box,"Feather mode · keep one eligible page live",feather);
    GtkWidget *strict=option(box,"Limit WebGL fingerprinting on new pages",strict_surface);
    g_autofree char *host=site_host(view);
    GtkWidget *deny=NULL;
    if(host){
        g_autofree char *label=g_strdup_printf("Deny permission requests on %.90s",host);
        deny=option(box,label,g_hash_table_contains(denied_hosts,host));
    }
    GtkWidget *grid=gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid),16);
    gtk_grid_set_row_spacing(GTK_GRID(grid),5);
    gtk_container_add(GTK_CONTAINER(box),grid);
    GtkWidget *radius=gtk_spin_button_new_with_range(0,42,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(radius),curve);
    GtkWidget *duration=gtk_spin_button_new_with_range(50,200,10);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(duration),speed);
    GtkWidget *trigger=gtk_combo_box_text_new();
    const char *triggers[]={"Alt + click","Ctrl + click","Shift + click"};
    for(int i=0;i<3;i++)gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(trigger),triggers[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(trigger),peek_mask==GDK_SHIFT_MASK?2:peek_mask==GDK_CONTROL_MASK?1:0);
    GtkWidget *controls[]={radius,duration,trigger,NULL,NULL,NULL,NULL};
    const char *names[]={"Page corner radius","Motion duration (%)","Peek trigger","Launcher","Split view","Wind mode","Reader mode"};
    for(int i=0;i<7;i++){
        if(i>=3){
            controls[i]=gtk_entry_new();
            gtk_entry_set_placeholder_text(GTK_ENTRY(controls[i]),"e.g. <Alt>r");
            if(accelerators[i-3])gtk_entry_set_text(GTK_ENTRY(controls[i]),accelerators[i-3]);
        }
        GtkWidget *label=gtk_label_new(names[i]);
        gtk_label_set_xalign(GTK_LABEL(label),0);
        gtk_grid_attach(GTK_GRID(grid),label,0,i,1,1);
        gtk_grid_attach(GTK_GRID(grid),controls[i],1,i,1,1);
    }
    GtkWidget *note=gtk_label_new("Optional shortcuts use GTK syntax. Sleeping can discard edits.");
    gtk_container_add(GTK_CONTAINER(box),note);
    gtk_widget_show_all(dlg);
    while(gtk_dialog_run(GTK_DIALOG(dlg))==GTK_RESPONSE_ACCEPT){
        gboolean ok=TRUE;
        guint keys[4];GdkModifierType mods[4];
        for(int i=0;i<4;i++){
            const char *text=gtk_entry_get_text(GTK_ENTRY(controls[i+3]));
            gtk_accelerator_parse(text,&keys[i],&mods[i]);
            if(!*text)continue;
            if(!keys[i] || !(mods[i]&(GDK_CONTROL_MASK|GDK_MOD1_MASK|GDK_SUPER_MASK)))ok=FALSE;
            for(int j=0;j<i;j++)if(keys[i]==keys[j] && mods[i]==mods[j])ok=FALSE;
        }
        if(!ok){gtk_label_set_text(GTK_LABEL(note),"Use different shortcuts with Ctrl, Alt or Super.");continue;}
        for(int i=0;i<4;i++){
            g_free(accelerators[i]);
            accelerators[i]=g_strdup(gtk_entry_get_text(GTK_ENTRY(controls[i+3])));
        }
        dual_toolbar=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(dual));
        external_peek=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(external));
        adaptive=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(low));
        feather=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(lean));
        strict_surface=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(strict));
        if(deny){
            if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(deny)))g_hash_table_add(denied_hosts,g_strdup(host));
            else g_hash_table_remove(denied_hosts,host);
        }
        curve=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(radius));
        speed=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(duration));
        int masks[]={GDK_MOD1_MASK,GDK_CONTROL_MASK,GDK_SHIFT_MASK};
        peek_mask=masks[gtk_combo_box_get_active(GTK_COMBO_BOX(trigger))];
        apply_layout();schedule_sleep();session_save();
        break;
    }
    gtk_widget_destroy(dlg);
}
static void advanced_action(int id){
    switch(id){
        case 22:task_manager();break;
        case 23:case 24:workspace_dialog(id==24);break;
        case 25:launch_mode("--ghost");break;
        case 26:reader();break;
        case 27:toggle_hide(NULL,NULL);break;
        case 28:feather=!feather;schedule_sleep();sleep_idle(NULL);session_save();break;
        case 29:source_index=current;send_event(51);break;
        case 35:customize();break;
    }
}

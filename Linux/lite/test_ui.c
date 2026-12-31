// Integration driver linked to the same event loop as the browser, never shipped in the executable.
#define ui_start start_browser
#define KAZE_TEST_DRIVER
#include "ui.c"
#undef ui_start

static int stage;
static WebKitWebView *first;
static void check_sustained_media(WebKitWebView *web) {
    media_event(NULL,NULL,web);
    gint64 start=GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(web),"media-start"));
    g_assert(!sustained_media(web,start+19LL*G_USEC_PER_SEC));
    g_assert(sustained_media(web,start+20LL*G_USEC_PER_SEC));
    // A second embed joining and leaving doesn't stop the first one.
    media_event(NULL,NULL,web);
    media_stop(NULL,NULL,web);
    g_assert(sustained_media(web,start+31LL*G_USEC_PER_SEC));
    media_stop(NULL,NULL,web);
    g_assert(!sustained_media(web,start+31LL*G_USEC_PER_SEC));
    g_print("Sustained playback grace and pause OK\n");
}
static gboolean search_dialog(gpointer unused) {
    GList *windows = gtk_window_list_toplevels();
    gboolean tested = FALSE;
    for (GList *n = windows; n; n = n->next) {
        if (!GTK_IS_DIALOG(n->data) || !gtk_widget_get_visible(n->data)) continue;
        GtkWidget *field = gtk_window_get_focus(GTK_WINDOW(n->data));
        g_assert(GTK_IS_SEARCH_ENTRY(field));
        GtkWidget *open = gtk_dialog_get_widget_for_response(n->data, GTK_RESPONSE_ACCEPT);
        gtk_entry_set_text(GTK_ENTRY(field), "missing-kaze-record");
        g_assert(!gtk_widget_get_sensitive(open));
        gtk_entry_set_text(GTK_ENTRY(field), "example fuji");
        g_assert(gtk_widget_get_sensitive(open));
        g_signal_emit_by_name(field, "activate");
        tested = TRUE;
        break;
    }
    g_list_free(windows);
    g_assert(tested);
    return G_SOURCE_REMOVE;
}
static gboolean close_dialog(gpointer unused) {
    GList *windows = gtk_window_list_toplevels();
    for (GList *n = windows; n; n = n->next)
        if (GTK_IS_DIALOG(n->data) && gtk_widget_get_visible(n->data))
            gtk_dialog_response(n->data, GTK_RESPONSE_CLOSE);
    g_list_free(windows);
    return G_SOURCE_REMOVE;
}
static gboolean check_dashboard(gpointer unused){
    GList *windows=gtk_window_list_toplevels();
    GtkWidget *dlg=NULL;
    for(GList *n=windows;n;n=n->next)
        if(GTK_IS_DIALOG(n->data) && gtk_widget_get_visible(n->data) &&
                !g_strcmp0(gtk_window_get_title(n->data),"Kaze tasks"))dlg=n->data;
    g_list_free(windows);
    g_assert(dlg);
    GtkWidget *content=gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    GList *children=gtk_container_get_children(GTK_CONTAINER(content));
    GtkWidget *summary=children->data;
    g_list_free(children);
    g_assert(GTK_IS_LABEL(summary));
    const char *text=gtk_label_get_text(GTK_LABEL(summary));
    if(!strstr(text,"%"))return G_SOURCE_CONTINUE;
    g_assert(strstr(text,"CPU ") && strstr(text,"MiB") && strstr(text,"tabs sleeping"));
    g_print("Live dashboard OK: %s\n",text);
    gtk_dialog_response(GTK_DIALOG(dlg),GTK_RESPONSE_CLOSE);
    return G_SOURCE_REMOVE;
}
static gboolean drive(gpointer unused) {
    static int last = -1;
    if (stage != last) {
        g_print("Step %d, downloads %d\n", stage, dl_pending);
        last = stage;
    }
    const char *title = view ? wk.web_view_get_title(view) : NULL;
    if(g_getenv("CHECK_SPACES")){
        static WebKitWebContext *original;
        switch(stage){
        case 0:
            if(g_strcmp0(title,"clean"))return TRUE;
            g_assert(zen_profile("www.youtube.com") && zen_profile("music.youtube.com"));
            g_assert(zen_profile("www.youtube.com")!=zen_profile("music.youtube.com"));
            g_assert(zen_profile("en.wikipedia.org") && zen_profile("chatgpt.com"));
            g_assert(!zen_profile("fakechatgpt.com") && !zen_profile("github.com.example"));
            zen_sheet(view,"127.0.0.1",zen_profile("www.youtube.com"));
            wk.web_view_evaluate_javascript(view,
                "const probe=document.body.appendChild(document.createElement('ytd-app'));"
                "probe.style.background='red';"
                "document.title=getComputedStyle(probe).backgroundColor",
                -1,"zen-test",NULL,NULL,NULL,NULL);
            stage=100;
            return TRUE;
        case 100:
            if(g_strcmp0(title,"clean")==0)return TRUE;
            g_assert_cmpstr(title,==,"rgba(0, 0, 0, 0)");
            zen_sheet(view,NULL,NULL);
            wk.web_view_evaluate_javascript(view,
                "document.title='restored '+getComputedStyle(document.querySelector('ytd-app')).backgroundColor",
                -1,"zen-test",NULL,NULL,NULL,NULL);
            stage=101;
            return TRUE;
        case 101:
            if(!g_strcmp0(title,"rgba(0, 0, 0, 0)"))return TRUE;
            g_assert_cmpstr(title,==,"restored rgb(255, 0, 0)");
            g_print("YouTube transparency and restoration OK\n");
            float_video();
            g_assert(floating_view==view && gtk_widget_get_toplevel(GTK_WIDGET(view))==floating_window);
            g_assert(video_key(floating_window,&(GdkEventKey){.keyval=GDK_KEY_m},NULL));
            g_assert(wk.web_view_get_is_muted(view));
            g_assert(video_key(floating_window,&(GdkEventKey){.keyval=GDK_KEY_m},NULL));
            g_assert(!wk.web_view_get_is_muted(view));
            g_assert(video_key(floating_window,&(GdkEventKey){.keyval=GDK_KEY_Escape},NULL));
            g_assert(!floating_view && gtk_widget_get_parent(GTK_WIDGET(view))==page);
            g_print("Floating player window and return OK\n");
            stage=0;
            original=context;
            g_assert_cmpuint(live_limit,==,2);
            // Draft protection must already apply when the third live page opens.
            g_object_set_data(G_OBJECT(view),"draft",GINT_TO_POINTER(1));
            g_ptr_array_add(spaces,g_strdup("◇ Research"));
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(space_picker),"◇ Research");
            wanted_space=3;
            send_event(52);break;
        case 1:
            g_assert(active_space==3 && !view);
            open_url(g_getenv("CHECK_SPACES"));break;
        case 2:
            if(g_strcmp0(title,"clean"))return TRUE;
            g_assert(context!=original && wk.web_context_is_ephemeral(context));
            source_index=current;folder_input=g_strdup("Custom");
            send_event(49);break;
        case 3:{
            g_autofree char *alias=tab_value(current,"alias");
            g_assert_cmpstr(alias,==,"Custom");
            organize(NULL,GINT_TO_POINTER(55));
            g_assert(wk.web_view_get_is_muted(view));
            send_event(47);break;
        }
        case 4:
            if(g_strcmp0(title,"same"))return TRUE;
            g_assert(recorded==4);
            g_assert(views->pdata[0] && views->pdata[0]!=view);
            feather=TRUE;sleep_idle(NULL);
            g_assert(views->pdata[0]);
            g_object_set_data(G_OBJECT(views->pdata[0]),"draft",NULL);
            g_object_set_data(G_OBJECT(views->pdata[0]),"media",GINT_TO_POINTER(1));
            suspend_others();
            g_assert(views->pdata[0]);
            g_object_set_data(G_OBJECT(views->pdata[0]),"media",NULL);
            g_print("Background draft and media protection OK\n");
            Recovery *state=g_object_get_data(G_OBJECT(views->pdata[0]),"recovery");
            g_assert(state && state->committed_get);
            state->committed_get=FALSE;
            feather=TRUE;sleep_idle(NULL);
            g_assert(views->pdata[0]);
            state->committed_get=TRUE;
            sleep_idle(NULL);
            g_assert(!views->pdata[0]);
            send_event(30);break;
        case 5:
            if(g_strcmp0(title,"same"))return TRUE;
            g_assert(context==original && current==0);
            GdkEventKey floating={.state=GDK_CONTROL_MASK|GDK_SHIFT_MASK,.keyval=GDK_KEY_l};
            key(window,&floating,NULL);
            g_assert(editing_address && gtk_widget_get_visible(launcher));
            close_launcher();
            show_commands();
            gtk_entry_set_text(GTK_ENTRY(launch_field),"reader");
            g_assert(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(gtk_list_box_get_selected_row(results)),"command"))==26);
            close_launcher();
            reader(); reader();
            dual_toolbar=TRUE;
            apply_layout();
            g_assert(gtk_widget_get_visible(second_bar));
            g_timeout_add(100,check_dashboard,NULL);task_manager();
            g_timeout_add(100,close_dialog,NULL);customize();
            g_print("Container cookies, storage, rename, mute, duplicate, Feather and task manager OK\n");
            source_index=0;
            send_event(42);break;
        case 6:{
            g_autofree char *saved=tab_value(0,"original");
            g_assert_cmpstr(saved,==,g_getenv("CHECK_SPACES"));
            peek_link(saved);
            break;
        }
        case 7:
            if(!preview || g_strcmp0(wk.web_view_get_title(preview),"same"))return TRUE;
            finish_peek(NULL,GINT_TO_POINTER(54));
            break;
        case 8:
            g_assert(companion && !preview && recorded==5);
            end_pair();
            send_event(51);
            break;
        case 9:{
            g_autofree char *site=folder_path(current);
            g_assert(site && g_str_has_prefix(site,"127.0.0.1"));
            source_index=current;g_free(folder_input);folder_input=g_strdup("Docs");
            send_event(50);break;
        }
        case 10:{
            g_autofree char *folder=folder_path(current);
            g_assert_cmpstr(folder,==,"Docs");
            g_print("Floating address, Kaze Command, original pin, split from Peek and group rename OK\n");
            send_event(0);return FALSE;
        }
        }
        stage++;
        return TRUE;
    }
    if (g_getenv("CHECK_PRIVACY")) {
        g_assert(private_mode && !session_path && !ext_db);
        g_assert(ghost == !!g_getenv("EXPECT_GHOST"));
        if (g_strcmp0(title,"declined")) return TRUE;
        g_assert(wk.web_context_is_ephemeral(context));
        g_assert_cmpuint(stripped,==,2);
        g_assert(!insecure("http://[::1]:8080/"));
        g_assert(insecure("http://example.org/") == ghost);
        g_autofree char *safe = protect_url("http://example.org/?a=%20&utm_source=x#part");
        g_assert_cmpstr(safe,==,ghost ? "https://example.org/?a=%20#part" : "http://example.org/?a=%20#part");
        const char *signed_url = "https://example.org/?utm_source=a&X-Amz-Signature=abc";
        g_autofree char *same = protect_url(signed_url);
        g_assert_cmpstr(same,==,signed_url);
        if (ghost) g_assert(!wk.settings_get_enable_webgl(wk.web_view_get_settings(view)));
        g_print("%s privacy OK\n",mode_name());
        send_event(0);
        return FALSE;
    }
    if (private_mode) {
        g_assert(gtk_widget_get_visible(home) && landscape);
        if (g_getenv("KAZE_PREVIEW")) {
            cairo_surface_t *shot = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                gtk_widget_get_allocated_width(window),gtk_widget_get_allocated_height(window));
            cairo_t *cr = cairo_create(shot);
            gtk_widget_draw(window,cr);
            cairo_surface_write_to_png(shot,g_getenv("KAZE_PREVIEW"));
            cairo_destroy(cr);
            cairo_surface_destroy(shot);
        }
        gtk_entry_set_text(GTK_ENTRY(home_search),"kaze test");
        g_signal_emit_by_name(home_search,"activate");
        g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(entry)), ==, "kaze test");
        event = -1;
        g_assert(!view && !ext_db && recorded == 1);
        g_assert_cmpint(gtk_tree_model_iter_n_children(GTK_TREE_MODEL(library), NULL), ==, 0);
        g_print("Private profile isolation OK\n");
        send_event(0);
        return FALSE;
    }
    if (g_getenv("CHECK_RESTORE")) {
        g_assert(recorded == 3 && current == 1 && !views->pdata[0] && ui_restore(0));
        g_assert(ui_restore(0)==2 && essentials && right_rail);
        g_autofree char *path=folder_path(1);
        g_assert_cmpstr(path,==,"Research/Linux");
        g_assert(ui_restore(-5)==1 && sleep_minutes==5 && reduce_motion && live_limit==1);
        g_assert(g_hash_table_contains(allowed,"127.0.0.1"));
        g_assert_cmpint(gtk_tree_model_iter_n_children(GTK_TREE_MODEL(library), NULL), >, 0);
        g_print("Session and library restoration OK\n");
        send_event(0);
        return FALSE;
    }
    switch (stage) {
    case 0:
        if (!title || !g_str_equal(title, "injected:blocked"))
            return TRUE;
        g_assert(filter);
        g_assert(!gtk_widget_get_visible(home) && !home_search && !landscape);
        g_assert_cmpstr(wk.user_content_filter_get_identifier(filter), ==, FILTER_KEY);
        first = view;
        g_timeout_add(120,close_dialog,NULL);
        show_settings();
        {
            const char *release="{\"tag_name\":\"v1.10.0\",\"draft\":false,\"prerelease\":false}";
            g_autofree char *newer=release_notice(release,"1.9.5");
            g_autofree char *same=release_notice(release,"1.10.0");
            g_autofree char *older=release_notice(release,"2.0.0");
            g_assert_cmpstr(newer,==,"Kaze 1.10.0 is available");
            g_assert_cmpstr(same,==,"Kaze is up to date");
            g_assert_cmpstr(older,==,same);
            g_assert_null(release_notice("{\"tag_name\":\"v2.0.0\",\"draft\":false,\"prerelease\":true}","1.0.0"));
            g_assert_null(release_notice("{}",KAZE_VERSION));
            g_assert_null(release_notice("invalid",KAZE_VERSION));
            g_print("Stable release checks OK\n");
        }
        bookmark_toggle();
        g_assert(library_marked());
        {
            const char *url="https://example.org/kaze-search-test";
            library_add(url,"Mount Fuji",TRUE,FALSE,0);
            GtkTreeIter row;
            g_assert(library_find(url,&row));
            g_auto(GStrv) words=search_terms(" EXAMPLE  fuJi  mount ");
            g_auto(GStrv) missing=search_terms("fuji kyoto");
            g_auto(GStrv) empty=search_terms("");
            g_assert(library_match(GTK_TREE_MODEL(library),&row,words));
            g_assert(!library_match(GTK_TREE_MODEL(library),&row,missing));
            g_assert(library_match(GTK_TREE_MODEL(library),&row,empty));
            g_timeout_add(100, search_dialog, NULL);
            g_autofree char *chosen = library_choose(TRUE);
            g_assert_cmpstr(chosen, ==, url);
            gtk_list_store_remove(library,&row);
            g_print("Multi-word library search OK\n");
        }
        g_timeout_add(100, close_dialog, NULL);
        library_show(TRUE);
        g_timeout_add(100, close_dialog, NULL);
        library_show(FALSE);
        action(NULL, GINT_TO_POINTER(8));
        gtk_entry_set_text(GTK_ENTRY(query), "test");
        end_find();
        send_event(7);
        break;
    case 1:
        g_assert(ui_restore(0));
        {
            GdkEventKey shortcut = {.state=GDK_CONTROL_MASK,.keyval=GDK_KEY_t};
            key(window,&shortcut,NULL);
            g_assert(gtk_widget_is_focus(launch_field) && view==first);
            GdkEventKey down = {.keyval=GDK_KEY_Down}, tab = {.keyval=GDK_KEY_Tab};
            key(window,&down,NULL);
            g_assert(gtk_list_box_row_get_index(gtk_list_box_get_selected_row(results))==1);
            g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(launch_field)),==,"");
            key(window,&tab,NULL);
            gtk_entry_set_text(GTK_ENTRY(launch_field),"downl");
            g_assert(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(gtk_list_box_get_selected_row(results)),"command"))==4);
            GdkEventKey escape = {.keyval=GDK_KEY_Escape};
            key(window,&escape,NULL);
            g_assert(!gtk_widget_get_visible(launcher) && view==first);
            key(window,&shortcut,NULL);
            gtk_entry_set_text(GTK_ENTRY(launch_field),"  kaze search  ");
            g_signal_emit_by_name(launch_field,"activate");
            g_assert(event==8 && !strcmp(popup,"kaze search"));
            event = -1;
            key(window,&shortcut,NULL);
            key(window,&down,NULL);
            g_signal_emit_by_name(launch_field,"activate");
        }
        break;
    case 2:
        g_assert(!view && views->pdata[0] == first);
        send_event(100);
        break;
    case 3:
        g_assert(view == first && library_marked());
        {
            g_autofree char *download = g_strconcat(wk.web_view_get_uri(view), "download", NULL);
            wk.web_view_load_uri(view, download);
        }
        break;
    case 4: {
        gboolean chosen = FALSE;
        GList *windows = gtk_window_list_toplevels();
        for (GList *n = windows; n; n = n->next) {
            if (!GTK_IS_FILE_CHOOSER(n->data) || !gtk_widget_get_visible(n->data))
                continue;
            GtkFileChooser *c = GTK_FILE_CHOOSER(n->data);
            gtk_file_chooser_set_current_folder(c, g_getenv("FIXTURE"));
            gtk_file_chooser_set_current_name(c, "check.txt");
            chosen = TRUE;
            break;
        }
        g_list_free(windows);
        if (!chosen)
            return TRUE;
        break;
    }
    case 5: {
        GList *windows = gtk_window_list_toplevels();
        for (GList *n = windows; n; n = n->next) {
            if (!GTK_IS_FILE_CHOOSER(n->data) || !gtk_widget_get_visible(n->data))
                continue;
            g_autofree char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(n->data));
            g_autofree char *expected = g_build_filename(g_getenv("FIXTURE"), "check.txt", NULL);
            if (g_strcmp0(path, expected) != 0) {
                g_list_free(windows);
                return TRUE;
            }
            gtk_dialog_response(n->data, GTK_RESPONSE_ACCEPT);
            break;
        }
        g_list_free(windows);
        break;
    }
    case 6: {
        if (downloads_busy())
            return TRUE;
        g_autofree char *path = g_build_filename(g_getenv("FIXTURE"), "check.txt", NULL);
        g_autofree char *saved = NULL;
        g_assert(g_file_get_contents(path, &saved, NULL, NULL));
        g_assert_cmpstr(saved, ==, "saved");
        gtk_widget_hide(dl_dialog);
        g_assert(gtk_widget_get_sensitive(dl_clear));
        dl_clear_finished(NULL,NULL);
        g_assert(gtk_widget_get_visible(dl_empty) && g_file_test(path,G_FILE_TEST_EXISTS));
        g_print("Download saved OK\n");
        show_launcher(NULL,NULL);
        gtk_entry_set_text(GTK_ENTRY(launch_field),wk.web_view_get_uri(view));
        g_signal_emit_by_name(launch_field,"activate");
        break;
    }
    case 7:
        g_assert(current == 2 && view && view != first);
        if(wk.web_view_is_loading(view)) return TRUE;
        toggle_pair();
        break;
    case 8:
        g_assert(companion && view==first && gtk_widget_get_visible(GTK_WIDGET(companion)));
        g_assert(wk.web_view_get_favicon(first));
        g_assert(gtk_widget_get_visible(side_page));
        gtk_paned_set_position(GTK_PANED(panes),310);
        g_assert_cmpint(gtk_paned_get_position(GTK_PANED(panes)),==,310);
        g_assert(gtk_orientable_get_orientation(GTK_ORIENTABLE(page))==GTK_ORIENTATION_HORIZONTAL);
        sleep_minutes=5;
        g_object_set_data(G_OBJECT(companion),"idle",GSIZE_TO_POINTER(1));
        sleep_idle(NULL);
        g_assert(companion);
        check_sustained_media(companion);
        g_assert(!may_evict(TRUE,TRUE,2,2,19LL*G_USEC_PER_SEC));
        g_assert(may_evict(TRUE,TRUE,2,2,20LL*G_USEC_PER_SEC));
        g_assert(may_evict(TRUE,FALSE,3,2,G_USEC_PER_SEC));
        g_assert(!may_evict(TRUE,FALSE,2,2,G_USEC_PER_SEC));
        g_assert(!may_evict(TRUE,FALSE,2,0,59LL*G_USEC_PER_SEC));
        g_assert(may_evict(TRUE,FALSE,2,0,60LL*G_USEC_PER_SEC));
        schedule_trim();
        guint scheduled=trim_source;
        schedule_trim();
        g_assert(scheduled && scheduled==trim_source);
        live_limit=1;
        sleep_minutes=0;
        sleep_idle(NULL);
        g_assert(companion);
        toggle_pair();
        schedule_sleep();
        g_assert(sleep_timer);
        sleep_idle(NULL);
        g_assert(!views->pdata[2] && view==first);
        sleep_minutes=5;
        schedule_sleep();
        g_assert(!sleep_timer);
        send_event(102);
        break;
    case 9:
        g_assert(current==2 && view);
        send_event(3);
        break;
    case 10:
        g_assert(current == 1);
        gtk_combo_box_set_active(GTK_COMBO_BOX(space_picker),1);
        break;
    case 11:
        g_assert(current==2 && recorded==3 && ui_restore(-5)==1);
        g_assert(!view && !companion);
        send_event(30);
        break;
    case 12:
        g_assert(current==1 && gtk_combo_box_get_active(GTK_COMBO_BOX(space_picker))==0);
        right_rail=TRUE;
        position_rail();
        g_assert(gtk_widget_get_direction(split)==GTK_TEXT_DIR_RTL);
        reduce_motion=TRUE;
        g_hash_table_add(allowed,g_strdup("127.0.0.1"));
        set_filter(first);
        g_assert(!g_object_get_data(G_OBJECT(first),"blocking"));
        wk.web_view_reload(first);
        break;
    case 13:
        if(g_strcmp0(wk.web_view_get_title(first),"injected:visible")) return TRUE;
        source_index=0;
        send_event(40);
        break;
    case 14:
        g_assert(essentials && ui_restore(0)==2);
        source_index=1;
        folder_input=g_strdup("Research/Linux");
        send_event(41);
        break;
    case 15:
        g_assert(branches && g_hash_table_size(branches)==2);
        source_index=1;
        dest_index=0;
        send_event(43);
        break;
    case 16:
        g_assert(current==0 && views->pdata[1]==first);
        source_index=0;
        dest_index=1;
        send_event(43);
        break;
    case 17:
        g_assert(current==1 && views->pdata[0]==first);
        g_assert(ui_restore(1)==2);
        source_index=1;
        send_event(41);
        break;
    case 18:
        g_assert(ui_restore(1)==0);
        peek_link((gpointer)wk.web_view_get_uri(first));
        g_assert(preview && gtk_widget_get_visible(peek_card));
        finish_peek(NULL,NULL);
        g_assert(!preview && views->pdata[0]==first);
        g_print("Peek, Essentials, folders, tab reorder OK\n");
        g_print("Split, sleep, wake, workspaces and site exception OK\n");
        g_print("Ad filter, extension, bookmark, history, live tabs, pinning, close OK\n");
        send_event(0);
        return FALSE;
    }
    stage++;
    return TRUE;
}
static void check_toolbar_frames(GdkFrameClock *clock,gpointer data) {
    guint *frames=data;
    if(!gtk_widget_get_mapped(content_frame))return;
    if(curve==0)return;
    int offset=exposed_top();
    for(int i=0;i<4;i++){
        int start=i<2?offset:0;
        int x,y;
        g_assert(gtk_widget_translate_coordinates(corners[i],content_frame,0,0,&x,&y));
        g_assert_cmpint(y,==,i<2?0:gtk_widget_get_allocated_height(content_frame)-curve);
        cairo_surface_t *sample=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,curve,offset+curve+1);
        cairo_t *cr=cairo_create(sample);
        paint_corner(corners[i],cr,GINT_TO_POINTER(i));
        cairo_destroy(cr);
        cairo_surface_flush(sample);
        guint32 *pixels=(guint32 *)cairo_image_surface_get_data(sample);
        int column=(i&1)?curve-1:0;
        int row=i<2?start:curve-1;
        int expected=glass_enabled()?(chrome_opacity*255+50)/100:255;
        g_assert_cmpint(ABS((int)(pixels[row*curve+column]>>24)-expected),<=,1);
        if(start)g_assert_cmpuint(pixels[(start-1)*curve+column]>>24,==,0);
        g_assert_cmpuint(pixels[(start+curve)*curve+column]>>24,==,0);
        cairo_surface_destroy(sample);
        g_assert_cmpint(x,==,(i&1)?gtk_widget_get_allocated_width(content_frame)-curve:0);
    }
    (*frames)++;
}
void ui_start(int priv) {
    start_browser(priv);
    if (private_mode && g_getenv("KAZE_PREVIEW")) {
        gtk_window_resize(GTK_WINDOW(window),1100,720);
        light=g_getenv("KAZE_LIGHT")!=NULL;
        apply_palette();
    }
    if (auto_hide) toggle_hide(NULL, NULL);
    gtk_paned_set_position(GTK_PANED(split), 247);
    gtk_button_clicked(GTK_BUTTON(fold));
    while (slide_tick) g_main_context_iteration(NULL,TRUE);
    g_assert(compact);
    g_assert(gtk_widget_get_visible(compact_new));
    ui_row(4097, (const unsigned char *)"Test", 4, 1);
    gtk_widget_show_all(rows);
    GList *items = gtk_container_get_children(GTK_CONTAINER(rows));
    GtkWidget *title = g_object_get_data(items->data, "title");
    g_assert(!gtk_widget_get_visible(title));
    g_assert(gtk_widget_get_halign(gtk_widget_get_parent(title)) == GTK_ALIGN_CENTER);
    toggle_hide(NULL, NULL);
    g_assert_cmpint(gtk_widget_get_margin_start(content_frame),==,gtk_widget_get_margin_end(content_frame));
    g_assert_cmpint(gtk_widget_get_margin_top(content_frame),==,gtk_widget_get_margin_bottom(content_frame));
    g_assert(gtk_widget_get_visible(title));
    g_assert(gtk_widget_get_parent(rail) == panel);
    g_assert(gtk_widget_get_visible(fold) && !gtk_widget_get_visible(compact_new));
    GdkEventCrossing enter = {.type = GDK_ENTER_NOTIFY};
    GdkEventCrossing leave = {.type = GDK_LEAVE_NOTIFY};
    // Only synthetic crossings should drive this timer test on a live desktop.
    g_signal_handlers_block_by_func(edge,crossing,NULL);
    g_signal_handlers_block_by_func(panel,crossing,NULL);
    g_signal_handlers_block_by_func(top_edge,top_crossing,NULL);
    g_signal_handlers_block_by_func(top_panel,top_crossing,NULL);
    gtk_window_set_focus(GTK_WINDOW(window), NULL);
    guint frames=0;
    GdkFrameClock *clock=gtk_widget_get_frame_clock(window);
    gulong check=g_signal_connect(clock,"after-paint",G_CALLBACK(check_toolbar_frames),&frames);
    top_crossing(top_edge, &enter, NULL);
    while (top_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(gtk_revealer_get_reveal_child(GTK_REVEALER(top_slide)));
    while(!gtk_revealer_get_child_revealed(GTK_REVEALER(top_slide)))g_main_context_iteration(NULL,TRUE);
    // With Reduce motion, reveal state changes before GTK allocates the toolbar.
    guint prior=frames;
    gtk_widget_queue_resize(top_slide);
    gtk_widget_queue_draw(window);
    while(frames==prior)g_main_context_iteration(NULL,TRUE);
    g_assert_cmpint(exposed_top(),>,0);
    gtk_popover_popup(GTK_POPOVER(menu_popup));
    g_assert(gtk_widget_get_visible(menu_popup));
    gtk_popover_popdown(GTK_POPOVER(menu_popup));
    while(gtk_widget_get_visible(menu_popup)) g_main_context_iteration(NULL,TRUE);
    gtk_window_set_focus(GTK_WINDOW(window),NULL);
    top_crossing(top_panel, &leave, NULL);
    while (top_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(!gtk_revealer_get_reveal_child(GTK_REVEALER(top_slide)));
    GdkEventKey shortcut = {.state = GDK_CONTROL_MASK, .keyval = GDK_KEY_l};
    key(window, &shortcut, NULL);
    g_assert(gtk_widget_is_focus(entry));
    g_assert(gtk_revealer_get_reveal_child(GTK_REVEALER(top_slide)));
    gtk_window_set_focus(GTK_WINDOW(window), NULL);
    while (top_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(!gtk_revealer_get_reveal_child(GTK_REVEALER(top_slide)));
    while(gtk_revealer_get_child_revealed(GTK_REVEALER(top_slide)))g_main_context_iteration(NULL,TRUE);
    g_assert_cmpint(exposed_top(),==,0);
    g_signal_handler_disconnect(clock,check);
    g_print("Checked toolbar corners across %u frames\n",frames);
    gboolean original_side=right_rail;
    for(int side=0;side<2;side++){
        right_rail=side;
        position_rail();
        crossing(edge,&enter,NULL);
        g_assert(hover_timer && !drawer_open);
        crossing(edge,&leave,NULL);
        g_assert(!hover_timer && !drawer_open);
        gint64 start=g_get_monotonic_time();
        crossing(edge,&enter,NULL);
        while(hover_timer || drawer_tick)g_main_context_iteration(NULL,TRUE);
        g_assert(g_get_monotonic_time()-start>=EDGE_DWELL_MS*1000-2000);
        g_assert(drawer_open && drawer_fraction==1 && gtk_widget_get_visible(panel));
        GdkRectangle rect;
        GtkWidget *overlay=gtk_widget_get_parent(panel);
        place_drawer(GTK_OVERLAY(overlay),panel,&rect,NULL);
        g_assert_cmpint(rect.x,==,side?gtk_widget_get_allocated_width(overlay)-rect.width:0);
        for(int i=0;i<2;i++)g_assert_cmpint(gtk_widget_get_margin_top(corners[i]),==,0);
        crossing(panel,&leave,NULL);
        g_assert(hover_timer && drawer_open);
        crossing(panel,&enter,NULL);
        g_assert(!hover_timer && drawer_open);
        crossing(panel,&leave,NULL);
        while(hover_timer || drawer_tick)g_main_context_iteration(NULL,TRUE);
        g_assert(!drawer_open && !gtk_widget_get_visible(panel));
    }
    right_rail=original_side;
    position_rail();
    g_print("Fixed corners and both sidebar edges OK\n");
    g_signal_handlers_unblock_by_func(edge,crossing,NULL);
    g_signal_handlers_unblock_by_func(panel,crossing,NULL);
    g_signal_handlers_unblock_by_func(top_edge,top_crossing,NULL);
    g_signal_handlers_unblock_by_func(top_panel,top_crossing,NULL);
    toggle_hide(NULL, NULL);
    g_assert(gtk_widget_get_parent(rail) == split);
    g_assert(!gtk_widget_get_visible(title));
    gtk_button_clicked(GTK_BUTTON(fold));
    while (slide_tick) g_main_context_iteration(NULL,TRUE);
    g_assert(gtk_widget_get_visible(title));
    g_assert_cmpint(gtk_paned_get_position(GTK_PANED(split)), ==, 247);
    gtk_widget_destroy(items->data);
    g_list_free(items);
    if (!private_mode && !g_getenv("CHECK_RESTORE")) {
        g_autoptr(GString) scope = g_string_new(NULL);
        g_assert(ext_import(g_getenv("FIXTURE"), "fixture", scope));
        g_autofree char *localized=g_key_file_get_string(ext_db,"fixture","name",NULL);
        g_assert_cmpstr(localized,==,"Fixture");
    }
    g_timeout_add(150, drive, NULL);
}

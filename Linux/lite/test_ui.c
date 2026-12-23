// Integration driver linked to the same event loop as the browser, never shipped in the executable.
#define ui_start start_browser
#include "ui.c"
#undef ui_start

static int stage;
static WebKitWebView *first;
static gboolean close_dialog(gpointer unused) {
    GList *windows = gtk_window_list_toplevels();
    for (GList *n = windows; n; n = n->next)
        if (GTK_IS_DIALOG(n->data) && gtk_widget_get_visible(n->data))
            gtk_dialog_response(n->data, GTK_RESPONSE_CLOSE);
    g_list_free(windows);
    return G_SOURCE_REMOVE;
}
static gboolean drive(gpointer unused) {
    static int last = -1;
    if (stage != last) {
        g_print("Step %d, downloads %d\n", stage, dl_pending);
        last = stage;
    }
    const char *title = view ? wk.web_view_get_title(view) : NULL;
    if (private_mode) {
        g_assert(gtk_widget_get_visible(home) && landscape);
        if (g_getenv("KAZE_PREVIEW")) {
            cairo_surface_t *shot = cairo_image_surface_create(CAIRO_FORMAT_RGB24,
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
        g_assert(recorded == 2 && current == 1 && !views->pdata[0] && ui_restore(0));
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
        g_assert(!gtk_widget_get_visible(home));
        g_assert_cmpstr(wk.user_content_filter_get_identifier(filter), ==, FILTER_KEY);
        first = view;
        bookmark_toggle();
        g_assert(library_marked());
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
        g_print("Download saved OK\n");
        show_launcher(NULL,NULL);
        gtk_entry_set_text(GTK_ENTRY(launch_field),wk.web_view_get_uri(view));
        g_signal_emit_by_name(launch_field,"activate");
        break;
    }
    case 7:
        g_assert(current == 2 && view && view != first);
        send_event(3);
        break;
    case 8:
        g_assert(current == 1);
        g_print("Ad filter, extension, bookmark, history, live tabs, pinning, close OK\n");
        send_event(0);
        return FALSE;
    }
    stage++;
    return TRUE;
}
void ui_start(int priv) {
    start_browser(priv);
    if (priv && g_getenv("KAZE_PREVIEW")) {
        gtk_window_resize(GTK_WINDOW(window),1100,720);
        light=g_getenv("KAZE_LIGHT")!=NULL;
        apply_palette();
    }
    if (auto_hide) toggle_hide(NULL, NULL);
    gtk_paned_set_position(GTK_PANED(split), 247);
    gtk_button_clicked(GTK_BUTTON(fold));
    while (slide_tick) g_main_context_iteration(NULL,TRUE);
    g_assert(compact);
    ui_row(0, (const unsigned char *)"Test", 4, 1);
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
    GdkEventCrossing enter = {.type = GDK_ENTER_NOTIFY};
    GdkEventCrossing leave = {.type = GDK_LEAVE_NOTIFY};
    // Only synthetic crossings should drive this timer test on a live desktop.
    g_signal_handlers_block_by_func(edge,crossing,NULL);
    g_signal_handlers_block_by_func(panel,crossing,NULL);
    g_signal_handlers_block_by_func(top_edge,top_crossing,NULL);
    g_signal_handlers_block_by_func(top_panel,top_crossing,NULL);
    gtk_window_set_focus(GTK_WINDOW(window), NULL);
    top_crossing(top_edge, &enter, NULL);
    while (top_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(gtk_revealer_get_reveal_child(GTK_REVEALER(top_slide)));
    gtk_popover_popup(GTK_POPOVER(menu_popup));
    g_assert(gtk_widget_get_visible(menu_popup));
    gtk_popover_popdown(GTK_POPOVER(menu_popup));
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
    crossing(edge, &enter, NULL);
    while (hover_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(gtk_revealer_get_reveal_child(GTK_REVEALER(drawer)));
    crossing(panel, &leave, NULL);
    while (hover_timer) g_main_context_iteration(NULL, TRUE);
    g_assert(!gtk_revealer_get_reveal_child(GTK_REVEALER(drawer)));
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
    if (!priv && !g_getenv("CHECK_RESTORE")) {
        g_autoptr(GString) scope = g_string_new(NULL);
        g_assert(ext_import(g_getenv("FIXTURE"), "fixture", scope));
    }
    g_timeout_add(150, drive, NULL);
}

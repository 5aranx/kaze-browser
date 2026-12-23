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
        send_event(2);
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
        send_event(2);
        break;
    }
    case 7:
        g_assert(current == 2);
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
    if (!priv && !g_getenv("CHECK_RESTORE")) {
        g_autoptr(GString) scope = g_string_new(NULL);
        g_assert(ext_import(g_getenv("FIXTURE"), "fixture", scope));
    }
    g_timeout_add(150, drive, NULL);
}

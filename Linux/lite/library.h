/* One row per address, shared by completion, history and bookmarks. */
enum { LIB_URL, LIB_TITLE, LIB_KEY, LIB_BOOK, LIB_VISITED };
static GtkListStore *library;
static char *library_path;

static gboolean library_url(const char *url) {
    if (!url || strlen(url) > 8192 ||
        !(g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://")))
        return FALSE;
    g_autoptr(GUri) uri = g_uri_parse(url, G_URI_FLAGS_ENCODED, NULL);
    return uri && g_uri_get_host(uri) && *g_uri_get_host(uri) && !g_uri_get_userinfo(uri);
}
static gboolean library_find(const char *url, GtkTreeIter *it) {
    GtkTreeModel *m = GTK_TREE_MODEL(library);
    if (!url)
        return FALSE;
    for (gboolean ok = gtk_tree_model_get_iter_first(m, it); ok;
         ok = gtk_tree_model_iter_next(m, it)) {
        g_autofree char *item = NULL;
        gtk_tree_model_get(m, it, LIB_URL, &item, -1);
        if (g_str_equal(url, item))
            return TRUE;
    }
    return FALSE;
}
static void library_add(const char *url, const char *title, gboolean book, gboolean visited,
                        int pos) {
    if (!title || !*title || strlen(title) > 1024)
        title = url;
    g_autofree char *both = g_strconcat(title, " ", url, NULL);
    g_autofree char *key = g_utf8_casefold(both, -1);
    gtk_list_store_insert_with_values(library, NULL, pos, LIB_URL, url, LIB_TITLE, title, LIB_KEY,
                                      key, LIB_BOOK, book, LIB_VISITED, visited, -1);
}
static void library_save(void) {
    GtkTreeModel *m = GTK_TREE_MODEL(library);
    GtkTreeIter it;
    GVariantBuilder rows;
    g_variant_builder_init(&rows, G_VARIANT_TYPE("a(ssbb)"));
    int count = 0;
    for (gboolean ok = gtk_tree_model_get_iter_first(m, &it); ok;) {
        g_autofree char *url = NULL, *title = NULL;
        gboolean book, visited;
        gtk_tree_model_get(m, &it, LIB_URL, &url, LIB_TITLE, &title, LIB_BOOK, &book, LIB_VISITED,
                           &visited, -1);
        if (visited && ++count > 1000) {
            if (!book) {
                ok = gtk_list_store_remove(library, &it);
                continue;
            }
            visited = FALSE;
            gtk_list_store_set(library, &it, LIB_VISITED, FALSE, -1);
        }
        if (!private_mode)
            g_variant_builder_add(&rows, "(ssbb)", url, title, book, visited);
        ok = gtk_tree_model_iter_next(m, &it);
    }
    g_autoptr(GVariant) records = g_variant_ref_sink(g_variant_builder_end(&rows));
    if (private_mode)
        return;
    g_autofree char *text = g_variant_print(records, TRUE);
    g_autoptr(GError) error = NULL;
    if (!g_file_set_contents_full(library_path, text, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600,
                                  &error))
        g_warning("Could not save library: %s", error->message);
}
static void library_visit(WebKitWebView *w) {
    const char *url = wk.web_view_get_uri(w);
    if (!library_url(url))
        return;
    GtkTreeIter it;
    gboolean book = FALSE;
    if (library_find(url, &it)) {
        gtk_tree_model_get(GTK_TREE_MODEL(library), &it, LIB_BOOK, &book, -1);
        gtk_list_store_remove(library, &it);
    }
    library_add(url, wk.web_view_get_title(w), book, TRUE, 0);
    library_save();
}
static gboolean library_marked(void) {
    GtkTreeIter it;
    gboolean book = FALSE;
    if (view && library_find(wk.web_view_get_uri(view), &it))
        gtk_tree_model_get(GTK_TREE_MODEL(library), &it, LIB_BOOK, &book, -1);
    return book;
}
static void library_remove(GtkTreeIter *it, gboolean bookmarks) {
    gboolean keep;
    gtk_tree_model_get(GTK_TREE_MODEL(library), it, bookmarks ? LIB_VISITED : LIB_BOOK, &keep, -1);
    if (keep)
        gtk_list_store_set(library, it, bookmarks ? LIB_BOOK : LIB_VISITED, FALSE, -1);
    else
        gtk_list_store_remove(library, it);
    library_save();
}
static void bookmark_toggle(void) {
    const char *url = view ? wk.web_view_get_uri(view) : NULL;
    if (!library_url(url))
        return;
    GtkTreeIter it;
    if (library_find(url, &it)) {
        if (library_marked()) {
            library_remove(&it, TRUE);
            return;
        }
        gtk_list_store_set(library, &it, LIB_BOOK, TRUE, -1);
    } else
        library_add(url, wk.web_view_get_title(view), TRUE, FALSE, 0);
    library_save();
}
// Split once per query. The index already holds a case-folded title and URL.
static char **search_terms(const char *query) {
    g_autofree char *folded = g_utf8_casefold(query, -1);
    g_strdelimit(folded, "\t\r\n", ' ');
    return g_strsplit(folded, " ", -1);
}
static gboolean contains_terms(const char *text, char **terms) {
    for (; *terms; ++terms)
        if (**terms && !strstr(text, *terms)) return FALSE;
    return TRUE;
}
static gboolean library_match(GtkTreeModel *m, GtkTreeIter *it, char **terms) {
    g_autofree char *text = NULL;
    gtk_tree_model_get(m, it, LIB_KEY, &text, -1);
    return contains_terms(text, terms);
}
static gboolean library_complete(GtkEntryCompletion *c, const char *key, GtkTreeIter *it,
                                 gpointer data) {
    const char *previous = g_object_get_data(G_OBJECT(c), "query");
    if (g_strcmp0(key, previous)) {
        g_object_set_data_full(G_OBJECT(c), "query", g_strdup(key), g_free);
        g_object_set_data_full(G_OBJECT(c), "terms", search_terms(key), (GDestroyNotify)g_strfreev);
    }
    return library_match(gtk_entry_completion_get_model(c), it, g_object_get_data(G_OBJECT(c), "terms"));
}
static void library_init(void) {
    library = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_BOOLEAN,
                                 G_TYPE_BOOLEAN);
    if (!private_mode) {
        g_autofree char *dir = g_build_filename(g_get_user_data_dir(), "SearchLite", NULL);
        g_mkdir_with_parents(dir, 0700);
        library_path = g_build_filename(dir, "library", NULL);
        g_autofree char *data = NULL;
        if (g_file_get_contents(library_path, &data, NULL, NULL)) {
            g_autoptr(GVariant) records =
                g_variant_parse(G_VARIANT_TYPE("a(ssbb)"), data, NULL, NULL, NULL);
            if (records) {
                GVariantIter iter;
                const char *url, *title;
                gboolean book, visited;
                g_variant_iter_init(&iter, records);
                while (g_variant_iter_next(&iter, "(&s&sbb)", &url, &title, &book, &visited))
                    if (library_url(url) && (book || visited))
                        library_add(url, title, book, visited, -1);
            }
        }
    }
    g_autoptr(GtkEntryCompletion) c = gtk_entry_completion_new();
    gtk_entry_completion_set_model(c, GTK_TREE_MODEL(library));
    gtk_entry_completion_set_text_column(c, LIB_URL);
    gtk_entry_completion_set_match_func(c, library_complete, NULL, NULL);
    gtk_entry_set_completion(GTK_ENTRY(entry), c);
}
typedef struct {
    gboolean bookmarks;
    char **terms;
    GtkTreeModelFilter *filter;
    GtkStack *stack;
    GtkDialog *dialog;
} LibraryQuery;
static void library_refresh(LibraryQuery *q) {
    GtkTreeIter row;
    gboolean any = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(q->filter), &row);
    gtk_stack_set_visible_child_name(q->stack, any ? "list" : "empty");
    gtk_dialog_set_response_sensitive(q->dialog, GTK_RESPONSE_ACCEPT, any);
    gtk_dialog_set_response_sensitive(q->dialog, 1, any);
}
static gboolean library_visible(GtkTreeModel *m, GtkTreeIter *it, gpointer data) {
    LibraryQuery *q = data;
    gboolean visible;
    gtk_tree_model_get(m, it, q->bookmarks ? LIB_BOOK : LIB_VISITED, &visible, -1);
    return visible && library_match(m, it, q->terms);
}
static void library_search(GtkEntry *search, gpointer data) {
    LibraryQuery *q = data;
    g_strfreev(q->terms);
    q->terms = search_terms(gtk_entry_get_text(search));
    gtk_tree_model_filter_refilter(q->filter);
}
static void library_activate(GtkTreeView *tree, GtkTreePath *path, GtkTreeViewColumn *col,
                             gpointer dialog) {
    gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
}
static char *library_choose(gboolean bookmarks) {
    GtkWidget *dialog =
        gtk_dialog_new_with_buttons(bookmarks ? "Bookmarks" : "History", GTK_WINDOW(window),
                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, "Remove", 1,
                                    "Close", GTK_RESPONSE_CLOSE, "Open", GTK_RESPONSE_ACCEPT, NULL);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 640, 430);
    GtkWidget *box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    GtkWidget *search = gtk_search_entry_new();
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    gtk_entry_set_activates_default(GTK_ENTRY(search), TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(search), "Search titles and addresses in any order");
    gtk_box_pack_start(GTK_BOX(box), search, FALSE, FALSE, 4);
    g_autoptr(GtkTreeModel) model = gtk_tree_model_filter_new(GTK_TREE_MODEL(library), NULL);
    GtkWidget *stack = gtk_stack_new();
    LibraryQuery query = {bookmarks, search_terms(""), GTK_TREE_MODEL_FILTER(model),
                          GTK_STACK(stack), GTK_DIALOG(dialog)};
    gtk_tree_model_filter_set_visible_func(query.filter, library_visible, &query, NULL);
    g_signal_connect(search, "changed", G_CALLBACK(library_search), &query);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL),
              *tree = gtk_tree_view_new_with_model(model);
    gtk_box_pack_start(GTK_BOX(box), stack, TRUE, TRUE, 4);
    gtk_stack_add_named(query.stack, scroll, "list");
    GtkWidget *empty = gtk_label_new(bookmarks ? "No matching bookmarks" : "No matching history");
    gtk_stack_add_named(query.stack, empty, "empty");
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    for (int i = 1; i >= 0; i--) {
        GtkCellRenderer *cell = gtk_cell_renderer_text_new();
        g_object_set(cell, "ellipsize", PANGO_ELLIPSIZE_END, "width-chars", 28, NULL);
        gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tree), -1,
                                                    i ? "Title" : "Address", cell, "text", i, NULL);
    }
    g_signal_connect(tree, "row-activated", G_CALLBACK(library_activate), dialog);
    gtk_widget_show_all(dialog);
    gtk_widget_grab_focus(search);
    g_signal_connect_swapped(model, "row-inserted", G_CALLBACK(library_refresh), &query);
    g_signal_connect_swapped(model, "row-deleted", G_CALLBACK(library_refresh), &query);
    library_refresh(&query);
    char *url = NULL;
    for (;;) {
        int response = gtk_dialog_run(GTK_DIALOG(dialog));
        if (response == GTK_RESPONSE_NONE)
            break;
        if (response != 1 && response != GTK_RESPONSE_ACCEPT) {
            gtk_widget_destroy(dialog);
            break;
        }
        GtkTreeIter row, it;
        if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), NULL,
                                             &row) &&
            (response != GTK_RESPONSE_ACCEPT || !gtk_tree_model_get_iter_first(model, &row)))
            continue;
        gtk_tree_model_filter_convert_iter_to_child_iter(query.filter, &it, &row);
        if (response == 1)
            library_remove(&it, bookmarks);
        else {
            gtk_tree_model_get(model, &row, LIB_URL, &url, -1);
            gtk_widget_destroy(dialog);
            break;
        }
    }
    g_strfreev(query.terms);
    return url;
}
static void library_show(gboolean bookmarks) {
    g_autofree char *url = library_choose(bookmarks);
    if (url)
        open_url(url);
}

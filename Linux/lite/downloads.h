#pragma once

/* One session-only list per browser process. The list also works before WebKit loads. */
static GtkWidget *dl_dialog, *dl_list, *dl_empty, *dl_clear;
static guint dl_pending;

static gboolean downloads_busy(void) { return dl_pending != 0; }

static void dl_clear_finished(GtkButton *button,gpointer unused) {
    GList *rows=gtk_container_get_children(GTK_CONTAINER(dl_list));
    gboolean active=FALSE;
    for(GList *item=rows;item;item=item->next) {
        if(item->data==dl_empty)continue;
        if(g_object_get_data(G_OBJECT(item->data),"finished"))
            gtk_widget_destroy(item->data);
        else active=TRUE;
    }
    g_list_free(rows);
    gtk_widget_set_visible(dl_empty,!active);
    gtk_widget_set_sensitive(dl_clear,FALSE);
}

static void dl_open_folder(GtkButton *button,gpointer unused) {
    const char *path=g_object_get_data(G_OBJECT(button),"folder");
    g_autoptr(GError) error=NULL;
    g_autofree char *uri=g_filename_to_uri(path,NULL,&error);
    // Open only a local directory selected by the user, never the download.
    if(!uri || !g_file_test(path,G_FILE_TEST_IS_DIR) ||
       !gtk_show_uri_on_window(GTK_WINDOW(dl_dialog),uri,gtk_get_current_event_time(),&error)){
        GtkWidget *notice=gtk_message_dialog_new(GTK_WINDOW(dl_dialog),GTK_DIALOG_DESTROY_WITH_PARENT,
            GTK_MESSAGE_ERROR,GTK_BUTTONS_CLOSE,"%s",error ? error->message : "Folder no longer exists.");
        g_signal_connect_swapped(notice,"response",G_CALLBACK(gtk_widget_destroy),notice);
        gtk_widget_show(notice);
    }
}

static void downloads_show(void) {
    if (!dl_dialog) {
        dl_dialog = gtk_dialog_new_with_buttons("Downloads", GTK_WINDOW(window),
                                                GTK_DIALOG_DESTROY_WITH_PARENT,
                                                "_Close", GTK_RESPONSE_CLOSE, NULL);
        gtk_window_set_default_size(GTK_WINDOW(dl_dialog), 540, 300);
        dl_clear=gtk_button_new_with_label("Clear finished");
        gtk_widget_set_sensitive(dl_clear,FALSE);
        gtk_widget_set_tooltip_text(dl_clear,"Remove finished entries from this list and keep downloaded files");
        g_signal_connect(dl_clear,"clicked",G_CALLBACK(dl_clear_finished),NULL);
        gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dl_dialog))),dl_clear,FALSE,FALSE,0);
        g_signal_connect(dl_dialog, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), NULL);
        g_signal_connect_swapped(dl_dialog, "response", G_CALLBACK(gtk_widget_hide), dl_dialog);
        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dl_dialog))),
                           scroll, TRUE, TRUE, 0);
        dl_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
        gtk_container_set_border_width(GTK_CONTAINER(dl_list), 16);
        gtk_container_add(GTK_CONTAINER(scroll), dl_list);
        dl_empty = gtk_label_new("No downloads this session");
        gtk_container_add(GTK_CONTAINER(dl_list), dl_empty);
        gtk_widget_show_all(dl_dialog);
    }
    gtk_window_present(GTK_WINDOW(dl_dialog));
}

static void dl_progress(WebKitDownload *download, GParamSpec *spec, GtkProgressBar *bar) {
    (void)spec;
    g_autofree char *size = g_format_size(wk.download_get_received_data_length(download));
    if(g_object_get_data(G_OBJECT(bar),"failed"))return;
    double fraction=wk.download_get_estimated_progress(download);
    g_autofree char *progress=fraction>0 ? g_strdup_printf("%s · %.0f%%",size,fraction*100.) : NULL;
    gtk_progress_bar_set_text(bar,progress ? progress : size);
    gtk_progress_bar_set_fraction(bar,fraction);
}

static void dl_failed(WebKitDownload *download, GError *error, GtkProgressBar *bar) {
    (void)download;
    g_object_set_data(G_OBJECT(bar), "failed", GINT_TO_POINTER(1));
    gtk_progress_bar_set_text(bar, error->code == WEBKIT_DOWNLOAD_ERROR_CANCELLED_BY_USER
                                      ? "Cancelled" : "Failed");
    gtk_widget_set_tooltip_text(GTK_WIDGET(bar), error->message);
}

static void dl_saved(WebKitDownload *download, GtkProgressBar *bar) {
    GtkWidget *row=gtk_widget_get_parent(GTK_WIDGET(bar));
    if(!row)return;
    g_object_set_data(G_OBJECT(row),"finished",GINT_TO_POINTER(1));
    gtk_widget_set_sensitive(dl_clear,TRUE);
    if (!g_object_get_data(G_OBJECT(bar), "failed")) {
        gtk_progress_bar_set_fraction(bar, 1);
        g_autofree char *size=g_format_size(wk.download_get_received_data_length(download));
        g_autofree char *saved=g_strdup_printf("Saved · %s",size);
        gtk_progress_bar_set_text(bar,saved);
        GtkWidget *folder=gtk_button_new_with_label("Open folder");
        g_object_set_data_full(G_OBJECT(folder),"folder",g_object_steal_data(G_OBJECT(row),"folder"),g_free);
        g_signal_connect(folder,"clicked",G_CALLBACK(dl_open_folder),NULL);
        gtk_box_pack_end(GTK_BOX(row),folder,FALSE,FALSE,0);
        gtk_widget_show(folder);
    }
}

static void dl_cancel(GtkButton *button, WebKitDownload *download) {
    gtk_widget_set_sensitive(GTK_WIDGET(button), FALSE);
    wk.download_cancel(download);
}

static void dl_add_row(WebKitDownload *download, const char *filename) {
    downloads_show();
    gtk_widget_hide(dl_empty);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    g_object_set_data_full(G_OBJECT(row),"folder",g_path_get_dirname(filename),g_free);
    g_autofree char *name = g_filename_display_basename(filename);
    GtkWidget *label = gtk_label_new(name);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 26);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
    g_autofree char *path = g_filename_display_name(filename);
    gtk_widget_set_tooltip_text(label, path);
    GtkWidget *bar = gtk_progress_bar_new();
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(bar), TRUE);
    GtkWidget *cancel = gtk_button_new_with_label("Cancel");
    gtk_box_pack_start(GTK_BOX(row), label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), bar, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), cancel, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(dl_list), row, FALSE, FALSE, 0);
    gtk_box_reorder_child(GTK_BOX(dl_list), row, 0);
    gtk_widget_show_all(row);
    g_signal_connect_object(cancel, "clicked", G_CALLBACK(dl_cancel), download, 0);
    g_signal_connect_object(download, "notify::estimated-progress", G_CALLBACK(dl_progress), bar, 0);
    g_signal_connect_object(download, "failed", G_CALLBACK(dl_failed), bar, 0);
    g_signal_connect_object(download, "finished", G_CALLBACK(dl_saved), bar, 0);
    g_signal_connect_object(download, "finished", G_CALLBACK(gtk_widget_destroy), cancel,
                            G_CONNECT_SWAPPED);
}

static void dl_response(GtkDialog *dialog, gint response, WebKitDownload *download) {
    g_autofree char *path = response == GTK_RESPONSE_ACCEPT
                                ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog)) : NULL;
    g_autofree char *uri = path ? g_filename_to_uri(path, NULL, NULL) : NULL;
    gtk_widget_destroy(GTK_WIDGET(dialog));
    if (!uri) {
        wk.download_cancel(download);
        return;
    }
    dl_add_row(download, path);
    wk.download_set_allow_overwrite(download, g_file_test(path, G_FILE_TEST_EXISTS));
    wk.download_set_destination(download, uri);
}

/* WebKitGTK 2.40+ waits for an asynchronous destination without a nested GTK loop. */
static gboolean dl_choose(WebKitDownload *download, const char *suggested, gpointer data) {
    (void)data;
    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Save download", GTK_WINDOW(window), GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
    const char *folder = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    if (folder)
        gtk_file_chooser_set_current_folder(chooser, folder);
    g_autofree char *name = g_path_get_basename(suggested && *suggested ? suggested : "download");
    gtk_file_chooser_set_current_name(chooser, name[0] == '.' ? "download" : name);
    g_signal_connect_object(dialog, "response", G_CALLBACK(dl_response), download, 0);
    g_signal_connect_object(download, "finished", G_CALLBACK(gtk_widget_destroy), dialog,
                            G_CONNECT_SWAPPED);
    gtk_widget_show(dialog);
    return TRUE;
}

static void dl_finished(WebKitDownload *download, gpointer data) {
    (void)download;
    (void)data;
    dl_pending--;
}

static void dl_started(WebKitWebContext *source, WebKitDownload *download, gpointer data) {
    (void)source;
    (void)data;
    dl_pending++;
    g_signal_connect(download, "finished", G_CALLBACK(dl_finished), NULL);
    g_signal_connect(download, "decide-destination", G_CALLBACK(dl_choose), NULL);
}

static void downloads_init(void) {
    g_signal_connect(context, "download-started", G_CALLBACK(dl_started), NULL);
}

// Test-only GTK module. Advance only after each benchmark page has loaded.
#include <gtk/gtk.h>
static gboolean advance(gpointer unused) {
    static int index;
    const char *dir = g_getenv("KAZE_BENCH_DIR");
    if (!dir) return G_SOURCE_REMOVE;
    g_autofree char *path = g_strdup_printf("%s/ready%d",dir,index);
    if (!g_file_test(path,G_FILE_TEST_EXISTS)) return G_SOURCE_CONTINUE;
    GList *windows = gtk_window_list_toplevels();
    for (GList *p=windows; p; p=p->next) {
        if (!gtk_widget_get_visible(p->data) ||
            gtk_window_get_window_type(p->data)!=GTK_WINDOW_TOPLEVEL) continue;
        GdkEventKey key={.type=GDK_KEY_PRESS,.state=GDK_CONTROL_MASK,.keyval=GDK_KEY_Tab};
        gboolean handled=FALSE;
        g_signal_emit_by_name(p->data,"key-press-event",&key,&handled);
        if (handled) index++;
        break;
    }
    g_list_free(windows);
    return index<4;
}
G_MODULE_EXPORT void gtk_module_init(gint *argc,gchar ***argv) {
    if (g_getenv("KAZE_BENCH_DIR")) g_timeout_add(500,advance,NULL);
}

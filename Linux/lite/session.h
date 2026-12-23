#include <fcntl.h>
#include <sys/file.h>
static GPtrArray *views;
static GKeyFile *session;
static char *session_path, *restored;
static int current, recorded;
static gboolean saver, shield = TRUE;
static gboolean compact, auto_hide, light;
static int expanded_width = 224;
static void session_init(void) {
    views = g_ptr_array_new();
    session = g_key_file_new();
    if (private_mode)
        return;
    g_autofree char *dir = g_build_filename(g_get_user_data_dir(), "SearchLite", NULL);
    g_mkdir_with_parents(dir, 0700);
    g_autofree char *lock = g_build_filename(dir, "profile.lock", NULL);
    int fd = open(lock, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) < 0) {
        GtkWidget *dlg = gtk_message_dialog_new(
            NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_CLOSE,
            "Cannot open the Kaze profile. Close other regular windows or use --private.");
        gtk_dialog_run(GTK_DIALOG(dlg));
        exit(1);
    }
    session_path = g_build_filename(dir, "session.ini", NULL);
    g_key_file_load_from_file(session, session_path, G_KEY_FILE_NONE, NULL);
    saver = g_key_file_get_boolean(session, "window", "saver", NULL);
    light = g_key_file_get_boolean(session, "window", "offWhite", NULL);
    int width = g_key_file_get_integer(session, "window", "sidebarWidth", NULL);
    if (width >= 140 && width <= 4096) expanded_width = width;
    compact = g_key_file_get_boolean(session, "window", "rail", NULL);
    auto_hide = g_key_file_get_boolean(session, "window", "autoHide", NULL);
    shield = !g_key_file_get_boolean(session, "window", "allowAds", NULL);
}
static void session_save(void) {
    if (private_mode)
        return;
    g_key_file_set_boolean(session, "window", "saver", saver);
    g_key_file_set_boolean(session, "window", "offWhite", light);
    g_key_file_set_integer(session, "window", "sidebarWidth", expanded_width);
    g_key_file_set_boolean(session, "window", "rail", compact);
    g_key_file_set_boolean(session, "window", "autoHide", auto_hide);
    g_key_file_set_boolean(session, "window", "allowAds", !shield);
    g_key_file_set_integer(session, "window", "active", current);
    g_key_file_set_integer(session, "window", "count", recorded);
    g_autofree char *data = g_key_file_to_data(session, NULL, NULL);
    if (!g_file_set_contents_full(session_path, data, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600,
                                  NULL))
        g_warning("Could not save the session");
}
int ui_restore(int index) {
    if (index == -1)
        return CLAMP(g_key_file_get_integer(session, "window", "count", NULL), 0, 4096);
    if (index == -2)
        return MAX(0, g_key_file_get_integer(session, "window", "active", NULL));
    g_autofree char *group = g_strdup_printf("tab%d", index);
    return g_key_file_get_boolean(session, group, "pinned", NULL);
}
static const char *restore_field(int field) {
    g_autofree char *group = g_strdup_printf("tab%d", (field - 100) / 2);
    g_free(restored);
    restored = g_key_file_get_string(session, group, field % 2 ? "title" : "url", NULL);
    if (!(field % 2) && !library_url(restored))
        return "";
    return restored ? restored : "";
}
void ui_record(int index, const unsigned char *url, size_t len, const unsigned char *title,
               size_t length, int pinned) {
    recorded++;
    if (private_mode)
        return;
    g_autofree char *group = g_strdup_printf("tab%d", index);
    g_autofree char *s = len ? g_strndup((const char *)url, len) : g_strdup("");
    g_autofree char *t = length ? g_strndup((const char *)title, length) : g_strdup("");
    gboolean valid = library_url(s);
    g_key_file_set_string(session, group, "url", valid ? s : "");
    g_key_file_set_string(session, group, "title", valid && length <= 1024 ? t : "");
    g_key_file_set_boolean(session, group, "pinned", pinned);
}
static void discard(guint i) {
    WebKitWebView *w = views->pdata[i];
    views->pdata[i] = NULL;
    if (view == w)
        view = NULL;
    if (w)
        gtk_widget_destroy(GTK_WIDGET(w));
}
void ui_drop(int index) {
    if ((guint)index < views->len) {
        discard(index);
        g_ptr_array_remove_index(views, index);
    }
}
static void suspend_others(void) {
    for (guint i = 0; i < views->len; i++)
        if (i != (guint)current)
            discard(i);
}

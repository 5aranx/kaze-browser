#include <fcntl.h>
#include "resources.h"
#include <sys/file.h>
static GPtrArray *views;
static GKeyFile *session;
static char *session_path, *restored;
static int current, recorded, active_space, wanted_space;
static GPtrArray *spaces;
static GHashTable *contexts;
static gboolean adaptive=TRUE,feather,external_peek,dual_toolbar,strict_surface;
static int curve=26,speed=100,peek_mask=GDK_MOD1_MASK;
static char *accelerators[4];
static GHashTable *denied_hosts;
static GHashTable *solid_hosts;
static gboolean transparent_sites=TRUE;
static gboolean saver, shield = TRUE;
static gboolean compact, auto_hide, light;
static int chrome_opacity=72;
static gboolean rgba_available;
static int expanded_width = 224;
static int sleep_minutes;
// Keep the current page and one recent page on fresh profiles. An explicit
// zero in an existing profile still means unlimited.
enum { DEFAULT_LIVE_LIMIT = 2 };
static guint live_limit = DEFAULT_LIVE_LIMIT, sleep_timer;
#ifdef __GLIBC__
#include <malloc.h>
#endif
static guint trim_source;
static gboolean release_unused_memory(gpointer unused) {
    trim_source=0;
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    return G_SOURCE_REMOVE;
}
// Reclaim once per burst, after GTK and WebKit have processed widget destruction.
static void schedule_trim(void) {
    if(!trim_source)
        trim_source=g_timeout_add_full(G_PRIORITY_LOW,250,release_unused_memory,NULL,NULL);
}
static gboolean reduce_motion, right_rail;
static WebKitWebView *companion;
static GHashTable *allowed;
static void session_init(void) {
    views = g_ptr_array_new();
    contexts=g_hash_table_new(g_direct_hash,g_direct_equal);
    denied_hosts=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    solid_hosts=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    spaces=g_ptr_array_new_with_free_func(g_free);
    const char *defaults[]={"Personal","Work","Development"};
    for(int i=0;i<3;i++) g_ptr_array_add(spaces,g_strdup(defaults[i]));
    allowed=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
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
    gsize count=0;
    g_auto(GStrv) saved=g_key_file_get_string_list(session,"window","spaces",&count,NULL);
    if(count>=3) {
        g_ptr_array_set_size(spaces,0);
        for(gsize i=0;i<count;i++) g_ptr_array_add(spaces,g_strdup(saved[i]));
    }
    g_auto(GStrv) denied_list=g_key_file_get_string_list(session,"window","deny",NULL,NULL);
    transparent_sites=!g_key_file_get_boolean(session,"window","solidPages",NULL);
    g_auto(GStrv) solid=g_key_file_get_string_list(session,"window","solidHosts",NULL,NULL);
    for(int i=0;solid && solid[i];i++)g_hash_table_add(solid_hosts,g_strdup(solid[i]));
    for(int i=0;denied_list && denied_list[i];i++)g_hash_table_add(denied_hosts,g_strdup(denied_list[i]));
    if(g_key_file_has_key(session,"window","adaptive",NULL))
        adaptive=g_key_file_get_boolean(session,"window","adaptive",NULL);
    feather=g_key_file_get_boolean(session,"window","feather",NULL);
    external_peek=g_key_file_get_boolean(session,"window","externalPeek",NULL);
    dual_toolbar=g_key_file_get_boolean(session,"window","dual",NULL);
    strict_surface=g_key_file_get_boolean(session,"window","strictSurface",NULL);
    if(g_key_file_has_key(session,"window","curve",NULL)){
        curve=CLAMP(g_key_file_get_integer(session,"window","curve",NULL),0,42);
        speed=CLAMP(g_key_file_get_integer(session,"window","speed",NULL),50,200);
        int mask=g_key_file_get_integer(session,"window","peekMask",NULL);
        if(mask==GDK_CONTROL_MASK || mask==GDK_SHIFT_MASK) peek_mask=mask;
    }
    for(int i=0;i<4;i++){
        char name[16];g_snprintf(name,sizeof name,"shortcut%d",i);
        accelerators[i]=g_key_file_get_string(session,"window",name,NULL);
    }
    saver = g_key_file_get_boolean(session, "window", "saver", NULL);
    sleep_minutes=CLAMP(g_key_file_get_integer(session,"window","sleep",NULL),0,1440);
    if(g_key_file_has_key(session,"window","liveLimit",NULL))
        live_limit=CLAMP(g_key_file_get_integer(session,"window","liveLimit",NULL),0,100);
    right_rail=g_key_file_get_boolean(session,"window","rightRail",NULL);
    reduce_motion=g_key_file_get_boolean(session,"window","reduceMotion",NULL);
    g_auto(GStrv) hosts=g_key_file_get_string_list(session,"window","exceptions",NULL,NULL);
    for(int i=0;hosts && hosts[i];i++) g_hash_table_add(allowed,g_strdup(hosts[i]));
    light = g_key_file_get_boolean(session, "window", "offWhite", NULL);
    if(g_key_file_has_key(session,"window","chromeOpacity",NULL))
        chrome_opacity=CLAMP(g_key_file_get_integer(session,"window","chromeOpacity",NULL),35,100);
    int width = g_key_file_get_integer(session, "window", "sidebarWidth", NULL);
    if (width >= 140 && width <= 4096) expanded_width = width;
    compact = g_key_file_get_boolean(session, "window", "rail", NULL);
    auto_hide = g_key_file_get_boolean(session, "window", "autoHide", NULL);
    shield = !g_key_file_get_boolean(session, "window", "allowAds", NULL);
}
static void session_save(void) {
    if (private_mode)
        return;
    g_key_file_set_string_list(session,"window","spaces",(const char **)spaces->pdata,spaces->len);
    guint denied_n=0;
    g_autofree gpointer *denied_keys=g_hash_table_get_keys_as_array(denied_hosts,&denied_n);
    g_key_file_set_string_list(session,"window","deny",(const char **)denied_keys,denied_n);
    guint solid_n=0;
    g_autofree gpointer *solid_keys=g_hash_table_get_keys_as_array(solid_hosts,&solid_n);
    g_key_file_set_string_list(session,"window","solidHosts",(const char **)solid_keys,solid_n);
    g_key_file_set_boolean(session,"window","solidPages",!transparent_sites);
    g_key_file_set_boolean(session,"window","adaptive",adaptive);
    g_key_file_set_boolean(session,"window","feather",feather);
    g_key_file_set_boolean(session,"window","externalPeek",external_peek);
    g_key_file_set_boolean(session,"window","dual",dual_toolbar);
    g_key_file_set_boolean(session,"window","strictSurface",strict_surface);
    g_key_file_set_integer(session,"window","curve",curve);
    g_key_file_set_integer(session,"window","speed",speed);
    g_key_file_set_integer(session,"window","peekMask",peek_mask);
    for(int i=0;i<4;i++) if(accelerators[i]){
        char name[16];g_snprintf(name,sizeof name,"shortcut%d",i);
        g_key_file_set_string(session,"window",name,accelerators[i]);
    }
    g_key_file_set_boolean(session, "window", "saver", saver);
    g_key_file_set_integer(session,"window","sleep",sleep_minutes);
    g_key_file_set_integer(session,"window","liveLimit",live_limit);
    g_key_file_set_boolean(session,"window","rightRail",right_rail);
    g_key_file_set_boolean(session,"window","reduceMotion",reduce_motion);
    guint n=0;
    g_autofree gpointer *keys=g_hash_table_get_keys_as_array(allowed,&n);
    g_key_file_set_string_list(session,"window","exceptions",(const char **)keys,n);
    g_key_file_set_boolean(session, "window", "offWhite", light);
    g_key_file_set_integer(session,"window","chromeOpacity",chrome_opacity);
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
    if(index<=-3) {
        g_autofree char *name=g_strdup_printf("tab%d",-3-index);
        return g_key_file_get_integer(session,name,"space",NULL);
    }
    if (index == -1)
        return CLAMP(g_key_file_get_integer(session, "window", "count", NULL), 0, 4096);
    if (index == -2)
        return MAX(0, g_key_file_get_integer(session, "window", "active", NULL));
    g_autofree char *group = g_strdup_printf("tab%d", index);
    if (g_key_file_get_boolean(session,group,"essential",NULL)) return 2;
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
               size_t length, int pinned, int space) {
    recorded++;
    g_autofree char *group = g_strdup_printf("tab%d", index);
    g_autofree char *s = len ? g_strndup((const char *)url, len) : g_strdup("");
    g_autofree char *t = length ? g_strndup((const char *)title, length) : g_strdup("");
    gboolean valid = library_url(s);
    g_key_file_set_string(session, group, "url", valid ? s : "");
    g_key_file_set_string(session, group, "title", valid && length <= 1024 ? t : "");
    g_key_file_set_boolean(session,group,"essential",pinned==2);
    g_key_file_set_boolean(session, group, "pinned", pinned!=0);
    g_key_file_set_integer(session, group, "space", space);
}
static void discard(guint i) {
    WebKitWebView *w = views->pdata[i];
    if(w==companion) companion=NULL;
    views->pdata[i] = NULL;
    if (view == w)
        view = NULL;
    if (w)
        gtk_widget_destroy(GTK_WIDGET(w));
}
void ui_drop(int index) {
    if ((guint)index < views->len) {
        discard(index);
        schedule_trim();
        g_ptr_array_remove_index(views, index);
    }
}
static gboolean reloadable_page(WebKitWebView *w);
static gboolean protected_tab(WebKitWebView *w) {
    return !w || w==view || w==companion || g_object_get_data(G_OBJECT(w),"draft") ||
        g_object_get_data(G_OBJECT(w),"floating") ||
        g_object_get_data(G_OBJECT(w),"pending") || wk.web_view_is_loading(w) || playing(w);
}
static void suspend_others(void) {
    gboolean removed=FALSE;
    for (guint i = 0; i < views->len; i++) {
        if (i == (guint)current || protected_tab(views->pdata[i]))continue;
        discard(i);
        removed=TRUE;
    }
    if(removed)schedule_trim();
}
typedef struct {
    gint64 since;
    guint index;
} IdleTab;
static gint oldest_first(gconstpointer a,gconstpointer b) {
    const IdleTab *x=a,*y=b;
    return (x->since>y->since)-(x->since<y->since);
}
static gboolean may_evict(gboolean pressure,gboolean media,guint live,guint cap,gint64 age) {
    // Give media the next idle check, without a second timer or a forced GC.
    gint64 grace=(media?20LL:60LL)*G_USEC_PER_SEC;
    return !pressure || (cap && live>cap) || age>=grace;
}
static gboolean sleep_idle(gpointer unused) {
    if(saver){suspend_others();return TRUE;}
    gint64 now=g_get_monotonic_time();
    guint live=0, removed=0;
    for(guint i=0;i<views->len;i++) live+=views->pdata[i]!=NULL;
    if(!live || (live==1 && view))return TRUE;
    // Reclaim eligible idle renderers while the user watches or listens.
    // Keep the configured limit intact so normal tab behavior resumes on pause.
    gboolean media=adaptive && (sustained_media(view,now) || sustained_media(companion,now));
    gboolean pressure=!feather && adaptive && (media || memory_low(now));
    guint limit=(feather || pressure)?1:live_limit;
    if(!sleep_minutes && !limit)return TRUE;
    if(!sleep_minutes && live<=limit) return TRUE;
    g_autoptr(GArray) candidates=g_array_new(FALSE,FALSE,sizeof(IdleTab));
    for(guint i=0;i<views->len;i++) {
        WebKitWebView *w=views->pdata[i];
        if(protected_tab(w) || ui_restore(i) || !reloadable_page(w)) continue;
        gint64 since=GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(w),"idle"));
        if(!since) continue;
        if((feather && ui_restore(-3-i)!=active_space) || (sleep_minutes && now-since>=60LL*G_USEC_PER_SEC*sleep_minutes)) {
            discard(i);
            live--;
            removed++;
        } else if(limit && live>limit) {
            IdleTab tab={since,i};
            g_array_append_val(candidates,tab);
        }
    }
    if(limit && live>limit) {
        g_array_sort(candidates,oldest_first);
        for(guint i=0;i<candidates->len && live>limit;i++) {
            IdleTab tab=g_array_index(candidates,IdleTab,i);
            // Recheck the cap after each discard. Remaining candidates are younger.
            if(!may_evict(pressure,media,live,live_limit,now-tab.since))break;
            discard(tab.index);
            removed++;
            live--;
        }
    }
    if(removed) schedule_trim();
    return TRUE;
}
static gboolean has_background_view(void) {
    for(guint i=0;i<views->len;i++) {
        WebKitWebView *w=views->pdata[i];
        if(w && w!=view && w!=companion)return TRUE;
    }
    return FALSE;
}
static gboolean sleep_check(gpointer unused) {
    sleep_idle(NULL);
    if(has_background_view())return G_SOURCE_CONTINUE;
    sleep_timer=0;
    return G_SOURCE_REMOVE;
}
static void schedule_sleep(void) {
    gboolean needed=(saver || adaptive || feather || sleep_minutes || live_limit)
        && has_background_view();
    if(needed && !sleep_timer)
        sleep_timer=g_timeout_add_seconds(30,sleep_check,NULL);
    else if(!needed && sleep_timer){
        g_source_remove(sleep_timer);
        sleep_timer=0;
    }
}

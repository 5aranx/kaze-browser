// WebKitGTK can share processes. Report the process tree, never apportion it by tab.
#include <unistd.h>
// Track individual process deltas so closing a renderer cannot reset CPU
// usage for the whole tree. A reused PID starts a new baseline.
typedef struct {
    guint64 start, ticks;
} ProcessTicks;
typedef struct {
    GHashTable *previous, *current;
    gint64 last, now;
    guint64 pss, delta;
    gboolean busy, partial;
} TaskSample;
static void process_ticks(int pid,TaskSample *sample){
    char path[64];
    g_snprintf(path,sizeof path,"/proc/%d/stat",pid);
    g_autofree char *line=NULL;
    if(!g_file_get_contents(path,&line,NULL,NULL))return;
    // The command name is parenthesized and can contain spaces and ')'.
    const char *end=strrchr(line,')');
    if(!end || end[1]!=' ')return;
    g_auto(GStrv) fields=g_strsplit(end+2," ",21);
    if(g_strv_length(fields)<20)return;
    ProcessTicks *next=g_new(ProcessTicks,1);
    next->start=g_ascii_strtoull(fields[19],NULL,10);
    next->ticks=g_ascii_strtoull(fields[11],NULL,10)+g_ascii_strtoull(fields[12],NULL,10);
    ProcessTicks *old=g_hash_table_lookup(sample->previous,GINT_TO_POINTER(pid));
    if(old && old->start==next->start && next->ticks>=old->ticks)
        sample->delta+=next->ticks-old->ticks;
    g_hash_table_insert(sample->current,GINT_TO_POINTER(pid),next);
}
static guint64 tree_pss(int pid,int depth,TaskSample *sample) {
    if(depth>12 || g_hash_table_contains(sample->current,GINT_TO_POINTER(pid)))return 0;
    process_ticks(pid,sample);
    char path[128];
    g_autofree char *rollup=NULL,*children=NULL;
    g_snprintf(path,sizeof path,"/proc/%d/smaps_rollup",pid);
    guint64 total=0;
    if(g_file_get_contents(path,&rollup,NULL,NULL)){
        char *line=strstr(rollup,"\nPss:");
        if(line)total=g_ascii_strtoull(line+5,NULL,10);
    }
    if(!total)sample->partial=TRUE;
    g_snprintf(path,sizeof path,"/proc/%d/task",pid);
    g_autoptr(GDir) tasks=g_dir_open(path,0,NULL);
    if(!tasks)return total;
    const char *tid;
    while((tid=g_dir_read_name(tasks))){
        g_snprintf(path,sizeof path,"/proc/%d/task/%s/children",pid,tid);
        g_clear_pointer(&children,g_free);
        if(!g_file_get_contents(path,&children,NULL,NULL))continue;
        g_auto(GStrv) ids=g_strsplit(children," ",-1);
        for(char **p=ids;*p;p++)if(**p)total+=tree_pss(atoi(*p),depth+1,sample);
    }
    return total;
}
// Tab metadata can change many times per second. Coalesce /proc reads on
// those callbacks, keeping the existing sleep timer as the idle backstop.
static gboolean memory_low(gint64 now){
    static gint64 refresh;
    static gboolean low;
    if(now<refresh)return low;
    refresh=now+5LL*G_USEC_PER_SEC;
    low=FALSE;
    g_autofree char *info=NULL;
    if(!g_file_get_contents("/proc/meminfo",&info,NULL,NULL))return FALSE;
    char *a=strstr(info,"MemAvailable:"), *t=strstr(info,"MemTotal:");
    low=a && t && g_ascii_strtoull(a+13,NULL,10)<g_ascii_strtoull(t+9,NULL,10)/6;
    return low;
}
// Use transitions already sent by the isolated media script. Don't poll the
// player or change the playback pipeline. Ignore brief previews and sounds.
static gboolean sustained_media(WebKitWebView *web, gint64 now){
    if(!web || !g_object_get_data(G_OBJECT(web),"media"))return FALSE;
    gint64 start=GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(web),"media-start"));
    return start && now-start>=30LL*G_USEC_PER_SEC;
}
static void media_event(WebKitUserContentManager *m,gpointer result,WebKitWebView *web){
    guint n=GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(web),"media"));
    if(!n)g_object_set_data(G_OBJECT(web),"media-start",GSIZE_TO_POINTER(g_get_monotonic_time()));
    g_object_set_data(G_OBJECT(web),"media",GUINT_TO_POINTER(n+1));
}
static void media_stop(WebKitUserContentManager *m,gpointer result,WebKitWebView *web){
    guint n=GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(web),"media"));
    if(n)g_object_set_data(G_OBJECT(web),"media",GUINT_TO_POINTER(n-1));
}
static void edited_page(WebKitUserContentManager *m,gpointer result,WebKitWebView *web){
    g_object_set_data(G_OBJECT(web),"draft",GINT_TO_POINTER(1));
}
static void reset_draft(WebKitWebView *web,WebKitLoadEvent stage,gpointer unused){
    if(stage==WEBKIT_LOAD_COMMITTED)g_object_set_data(G_OBJECT(web),"draft",NULL);
}
static void media_script(WebKitUserContentManager *m){
    // One transition per frame, including muted embeds. No polling, URLs or form values.
    const char *js=
        "(()=>{const handlers=window.webkit.messageHandlers;let active=false,edited=false;"
        "function update(on){if(on===active)return;active=on;"
        "handlers[on?'playing':'stopped'].postMessage(1)}"
        "function scan(e){const v=e.target;if(!(v instanceof HTMLMediaElement))return;"
        "if(!v.paused&&!v.ended){update(true);return}if(!active)return;"
        "for(const m of document.querySelectorAll('video,audio'))if(!m.paused&&!m.ended)return;"
        "update(false)}"
        "for(const e of ['play','playing','pause','ended','emptied','error'])document.addEventListener(e,scan,true);"
        "addEventListener('pagehide',()=>update(false));"
        "document.addEventListener('input',e=>{if(edited||!e.isTrusted)return;"
        "const el=e.target;if(el.isContentEditable||el.matches?.('textarea,input:not([type=range])')){"
        "edited=true;handlers.edited.postMessage(1)}},true)})();";
    WebKitUserScript *s=wk.user_script_new_for_world(js,WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,"kaze-media",NULL,NULL);
    wk.user_content_manager_add_script(m,s);
    wk.user_script_unref(s);
}
static void watch_media(WebKitWebView *web){
    WebKitUserContentManager *m=wk.web_view_get_user_content_manager(web);
    wk.user_content_manager_register_script_message_handler_in_world(m,"playing","kaze-media");
    wk.user_content_manager_register_script_message_handler_in_world(m,"stopped","kaze-media");
    wk.user_content_manager_register_script_message_handler_in_world(m,"edited","kaze-media");
    g_signal_connect_object(m,"script-message-received::edited",G_CALLBACK(edited_page),web,0);
    g_signal_connect(web,"load-changed",G_CALLBACK(reset_draft),NULL);
    g_signal_connect_object(m,"script-message-received::playing",G_CALLBACK(media_event),web,0);
    g_signal_connect_object(m,"script-message-received::stopped",G_CALLBACK(media_stop),web,0);
    media_script(m);
}
static gboolean playing(WebKitWebView *w){
    return wk.web_view_is_playing_audio(w)||g_object_get_data(G_OBJECT(w),"media")||
           wk.web_view_get_camera_capture_state(w)!=WEBKIT_MEDIA_CAPTURE_STATE_NONE||
           wk.web_view_get_microphone_capture_state(w)!=WEBKIT_MEDIA_CAPTURE_STATE_NONE||
           wk.web_view_get_display_capture_state(w)!=WEBKIT_MEDIA_CAPTURE_STATE_NONE;
}

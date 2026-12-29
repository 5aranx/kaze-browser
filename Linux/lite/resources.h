// WebKitGTK can share processes. Report the process tree, never apportion it by tab.
#include <unistd.h>
static guint64 tree_pss(int pid,int depth) {
    if(depth>12)return 0;
    char path[128];
    g_autofree char *rollup=NULL,*children=NULL;
    g_snprintf(path,sizeof path,"/proc/%d/smaps_rollup",pid);
    guint64 total=0;
    if(g_file_get_contents(path,&rollup,NULL,NULL)){
        char *line=strstr(rollup,"\nPss:");
        if(line)total=g_ascii_strtoull(line+5,NULL,10);
    }
    g_snprintf(path,sizeof path,"/proc/%d/task",pid);
    g_autoptr(GDir) tasks=g_dir_open(path,0,NULL);
    if(!tasks)return total;
    const char *tid;
    while((tid=g_dir_read_name(tasks))){
        g_snprintf(path,sizeof path,"/proc/%d/task/%s/children",pid,tid);
        g_clear_pointer(&children,g_free);
        if(!g_file_get_contents(path,&children,NULL,NULL))continue;
        g_auto(GStrv) ids=g_strsplit(children," ",-1);
        for(char **p=ids;*p;p++)if(**p)total+=tree_pss(atoi(*p),depth+1);
    }
    return total;
}
static gboolean memory_low(void){
    g_autofree char *info=NULL;
    if(!g_file_get_contents("/proc/meminfo",&info,NULL,NULL))return FALSE;
    char *a=strstr(info,"MemAvailable:"), *t=strstr(info,"MemTotal:");
    return a && t && g_ascii_strtoull(a+13,NULL,10)<g_ascii_strtoull(t+9,NULL,10)/6;
}
static void media_event(WebKitUserContentManager *m,gpointer result,WebKitWebView *web){
    guint n=GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(web),"media"));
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

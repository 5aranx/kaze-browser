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
    g_object_set_data(G_OBJECT(web),"media",GINT_TO_POINTER(1));
}
static void media_stop(WebKitUserContentManager *m,gpointer result,WebKitWebView *web){
    g_object_set_data(G_OBJECT(web),"media",NULL);
}
static void media_script(WebKitUserContentManager *m){
    const char *js="(()=>{const send=()=>{const on=[...document.querySelectorAll('video,audio')].some(v=>!v.paused&&!v.ended);window.webkit.messageHandlers[on?'playing':'stopped'].postMessage(1)};for(const e of ['playing','pause','ended','emptied'])document.addEventListener(e,send,true)})();";
    WebKitUserScript *s=wk.user_script_new_for_world(js,WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,"kaze-media",NULL,NULL);
    wk.user_content_manager_add_script(m,s);
    wk.user_script_unref(s);
}
static void watch_media(WebKitWebView *web){
    WebKitUserContentManager *m=wk.web_view_get_user_content_manager(web);
    wk.user_content_manager_register_script_message_handler_in_world(m,"playing","kaze-media");
    wk.user_content_manager_register_script_message_handler_in_world(m,"stopped","kaze-media");
    g_signal_connect_object(m,"script-message-received::playing",G_CALLBACK(media_event),web,0);
    g_signal_connect_object(m,"script-message-received::stopped",G_CALLBACK(media_stop),web,0);
    media_script(m);
}
static gboolean playing(WebKitWebView *w){
    return wk.web_view_is_playing_audio(w)||g_object_get_data(G_OBJECT(w),"media");
}

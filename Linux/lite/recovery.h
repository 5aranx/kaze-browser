// WebKitGTK 2.34+ accepts pressure settings only at context construction.
// Leave the default polling interval and never terminate a renderer to meet
// a budget. Ask for non-critical cache reclamation near 256 MiB per renderer.
static WebKitWebContext *lean_context(WebKitWebsiteDataManager *manager) {
    WebKitMemoryPressureSettings *pressure=wk.memory_pressure_settings_new();
    guint limit=wk.memory_pressure_settings_get_memory_limit(pressure);
    if(limit>0)
        wk.memory_pressure_settings_set_conservative_threshold(pressure,MIN(0.33,256.0/limit));
    WebKitWebsiteDataManager *data=manager ? manager : wk.website_data_manager_new_ephemeral();
    WebKitWebContext *result=g_object_new(wk.web_context_get_type(),
        "website-data-manager",data,"memory-pressure-settings",pressure,NULL);
    if(!manager)g_object_unref(data);
    wk.memory_pressure_settings_free(pressure);
    return result;
}

typedef struct {
    gboolean response_get;
    gboolean committed_get;
    gboolean pending;
    gint64 last_retry;
} Recovery;

static gboolean recovery_policy(WebKitWebView *web,WebKitPolicyDecision *decision,
        WebKitPolicyDecisionType kind,Recovery *state) {
    if(kind!=WEBKIT_POLICY_DECISION_TYPE_RESPONSE)return FALSE;
    WebKitResponsePolicyDecision *response=(WebKitResponsePolicyDecision *)decision;
    if(!wk.response_policy_decision_is_main_frame_main_resource(response))return FALSE;
    WebKitURIRequest *request=wk.response_policy_decision_get_request(response);
    state->response_get=!g_strcmp0(wk.uri_request_get_http_method(request),"GET");
    return FALSE;
}
static void recovery_load(WebKitWebView *web,WebKitLoadEvent stage,Recovery *state) {
    if(stage==WEBKIT_LOAD_STARTED){
        state->pending=FALSE;
        state->response_get=FALSE;
        state->committed_get=FALSE;
    } else if(stage==WEBKIT_LOAD_COMMITTED){
        state->committed_get=state->response_get;
    }
}
static void recover_visible(WebKitWebView *web,Recovery *state) {
    if(!state->pending || !gtk_widget_get_mapped(GTK_WIDGET(web)))return;
    state->pending=FALSE;
    state->last_retry=g_get_monotonic_time();
    wk.web_view_reload(web);
}
static void renderer_lost(WebKitWebView *web,WebKitWebProcessTerminationReason reason,Recovery *state) {
    g_object_set_data(G_OBJECT(web),"media",NULL);
    // Avoid replaying forms, intentional shutdowns and repeated crash loops.
    // A hidden tab waits until selected, so one crash cannot wake a workspace.
    if(reason!=WEBKIT_WEB_PROCESS_CRASHED || !state->committed_get ||
       g_object_get_data(G_OBJECT(web),"draft") || !library_url(wk.web_view_get_uri(web)) ||
       (state->last_retry && g_get_monotonic_time()-state->last_retry<60*G_USEC_PER_SEC))return;
    state->pending=TRUE;
    recover_visible(web,state);
}
static void watch_recovery(WebKitWebView *web) {
    Recovery *state=g_new0(Recovery,1);
    g_object_set_data_full(G_OBJECT(web),"recovery",state,g_free);
    g_signal_connect(web,"decide-policy",G_CALLBACK(recovery_policy),state);
    g_signal_connect(web,"load-changed",G_CALLBACK(recovery_load),state);
    g_signal_connect(web,"web-process-terminated",G_CALLBACK(renderer_lost),state);
    g_signal_connect(web,"map",G_CALLBACK(recover_visible),state);
}

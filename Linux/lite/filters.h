// Network domains and generic cosmetic selectors from Sources/Search/Shield.swift (MIT).
static const char rules[] = "["
"{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?youtube\\\\.com/pagead/\"},\"action\":{\"type\":\"block\"}},"
"{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?youtube\\\\.com/api/stats/ads\"},\"action\":{\"type\":\"block\"}},"
"{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?doubleclick\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?googlesyndication\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?googleadservices\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?googletagservices\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?google-analytics\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?googletagmanager\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?adservice\\\\.google\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?amazon-adsystem\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?adnxs\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?adsrvr\\\\.org[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?criteo\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?criteo\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?taboola\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?outbrain\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?rubiconproject\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?pubmatic\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?openx\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?casalemedia\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?smartadserver\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?sharethrough\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?indexww\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?bidswitch\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?33across\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?teads\\\\.tv[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?moatads\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?adroll\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?scorecardresearch\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?quantserve\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?chartbeat\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?hotjar\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?mouseflow\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?fullstory\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?clarity\\\\.ms[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?mixpanel\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?amplitude\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?segment\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?segment\\\\.io[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?branch\\\\.io[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?appsflyer\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?adjust\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?analytics\\\\.tiktok\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?connect\\\\.facebook\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?ads-twitter\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?analytics\\\\.twitter\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?intergient\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?btloader\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?ad-delivery\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?mentorsticks\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?dns-finder\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?confiant-integrations\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?cloudflareinsights\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?smartclip\\\\.net[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\"^https?://([^/]+\\\\.)?imrworldwide\\\\.com[:/]\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}"
",{\"trigger\":{\"url-filter\":\".*\"},\"action\":{\"type\":\"css-display-none\",\"selector\":\".adsbygoogle, ins.adsbygoogle, [id^=\\\"google_ads_\\\"], [id^=\\\"div-gpt-ad\\\"], [id^=\\\"taboola-\\\"], #taboola-below-article, iframe[src*=\\\"doubleclick.net\\\"], iframe[src*=\\\"googlesyndication\\\"], iframe[src*=\\\"amazon-adsystem\\\"], .ad-slot, .ad-slot-container, .top-banner-ad-container, .ad-leaderboard, .ad-billboard, .ad-giga, .ad-mpu, .ad-mrec, .ad-unit, .adunit, .adslot, .dfp-ad, .gpt-ad, .w_ad\"}}"
",{\"trigger\":{\"url-filter\":\".*\",\"if-domain\":[\"youtube.com\",\"*.youtube.com\"]},\"action\":{\"type\":\"css-display-none\",\"selector\":\"ytd-ad-slot-renderer, ytd-promoted-sparkles-web-renderer, ytd-display-ad-renderer, ytd-promoted-video-renderer, ytd-compact-promoted-video-renderer, ytd-promoted-sparkles-text-search-renderer, ytd-in-feed-ad-layout-renderer, ytd-banner-promo-renderer, ytd-companion-slot-renderer, ytm-promoted-sparkles-web-renderer, ytm-companion-ad-renderer\"}}"
"]";
static WebKitUserContentFilter *filter;
static gboolean preparing, failed;
static char *site_host(WebKitWebView *w) {
    const char *uri=w ? wk.web_view_get_uri(w) : NULL;
    if(!uri) return NULL;
    g_autoptr(GUri) parsed=g_uri_parse(uri,G_URI_FLAGS_ENCODED,NULL);
    return parsed && g_uri_get_host(parsed) ? g_ascii_strdown(g_uri_get_host(parsed),-1) : NULL;
}
static void youtube_script(WebKitUserContentManager *m) {
    if(!shield)return;
    static const char *hosts[]={"youtube.com","www.youtube.com","m.youtube.com",
        "music.youtube.com","www.youtube-nocookie.com","youtube-nocookie.com",
#ifdef KAZE_TEST_DRIVER
        "127.0.0.1",
#endif
        NULL};
    g_auto(GStrv) urls=g_new0(char *,G_N_ELEMENTS(hosts));
    guint count=0;
    for(guint i=0;hosts[i];i++)
        if(!g_hash_table_contains(allowed,hosts[i]))
            urls[count++]=g_strdup_printf("*://%s/*",hosts[i]);
    if(!count)return;
    g_autofree char *source=g_strndup((const char *)youtube_js,youtube_js_len);
    WebKitUserScript *script=wk.user_script_new(source,WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,(const char *const *)urls,NULL);
    wk.user_content_manager_add_script(m,script);
    wk.user_script_unref(script);
    const char *css =
        ":is(ytd-rich-item-renderer,ytm-rich-item-renderer,ytd-video-renderer,"
        "ytd-compact-video-renderer,yt-lockup-view-model,ytm-video-with-context-renderer)"
        ":has(:is(ytd-ad-slot-renderer,ytm-ad-slot-renderer,yt-ad-slot-view-model,"
        "ytd-in-feed-ad-layout-renderer,ytm-in-feed-ad-layout-renderer,"
        "ytd-promoted-sparkles-web-renderer,ytd-promoted-video-renderer,"
        "ytd-compact-promoted-video-renderer,ytd-promoted-sparkles-text-search-renderer,.badge-style-type-ad,.yt-badge-shape--ad,"
        "[data-kaze-sponsored],a[href*='googleadservices.com/pagead/'],"
        "a[href*='doubleclick.net/aclk'])){display:none!important}";
    WebKitUserStyleSheet *sheet=wk.user_style_sheet_new(css,WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_STYLE_LEVEL_USER,(const char *const *)urls,NULL);
    wk.user_content_manager_add_style_sheet(m,sheet);
    wk.user_style_sheet_unref(sheet);
}
static void set_filter(WebKitWebView *w) {
    g_autofree char *host=site_host(w);
    gboolean block=filter && shield && !(host && g_hash_table_contains(allowed,host));
    const char *id=block ? wk.user_content_filter_get_identifier(filter) : NULL;
    if(!g_strcmp0(g_object_get_data(G_OBJECT(w),"blocking"),id))return;
    g_object_set_data_full(G_OBJECT(w),"blocking",g_strdup(id),g_free);
    WebKitUserContentManager *m = wk.web_view_get_user_content_manager(w);
    wk.user_content_manager_remove_all_filters(m);
    if (block) wk.user_content_manager_add_filter(m,filter);
}
// The updater supplies data only. Construct every WebKit action locally.
static char **updated_domains(char **key) {
    g_autofree char *path=g_build_filename(g_get_user_data_dir(),"Kaze","easylist.hosts",NULL);
    g_autoptr(GFile) file=g_file_new_for_path(path);
    g_autoptr(GFileInputStream) input=g_file_read(file,NULL,NULL);
    if(!input)return NULL;
    const gsize cap=5000*254+66;
    g_autofree char *data=g_malloc(cap);
    gsize n;
    if(!g_input_stream_read_all(G_INPUT_STREAM(input),data,cap,&n,NULL,NULL) ||
       n>=cap || n<=65 || data[64]!='\n' || data[n-1]!='\n' || memchr(data,0,n))return NULL;
    data[64]=0;
    g_autofree char *digest=g_compute_checksum_for_data(G_CHECKSUM_SHA256,(guchar*)data+65,n-65);
    if(strcmp(data,digest))return NULL;
    data[n-1]=0;
    g_auto(GStrv) hosts=g_strsplit(data+65,"\n",5001);
    guint count=g_strv_length(hosts);
    if(count<1000 || count>5000)return NULL;
    g_autoptr(GRegex) domain=g_regex_new(
        "\\A(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\\.)+[a-z]{2,63}\\z",G_REGEX_RAW,0,NULL);
    for(guint i=0;i<count;i++)
        if(strlen(hosts[i])>253 || (i && strcmp(hosts[i-1],hosts[i])>=0) ||
           !g_regex_match(domain,hosts[i],0,NULL))return NULL;
    *key=g_strconcat(FILTER_KEY,"-",digest,NULL);
    return g_steal_pointer(&hosts);
}
// Only decompress embedded lists on a compiled WebKit cache miss.
static void append_rules(GString *json,const guint8 *data,gsize len) {
    g_autoptr(GZlibDecompressor) gzip=g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
    g_autoptr(GInputStream) src=g_memory_input_stream_new_from_data(data,len,NULL);
    g_autoptr(GInputStream) decoded=g_converter_input_stream_new(src,G_CONVERTER(gzip));
    gsize start=json->len;
    char buf[8192];
    gssize n;
    while((n=g_input_stream_read(decoded,buf,sizeof buf,NULL,NULL))>0)
        g_string_append_len(json,buf,n);
    g_strchomp(json->str+start);
    g_string_truncate(json,start+strlen(json->str+start));
    if(n<0 || json->len<=start+2 || json->str[start]!='[' || json->str[json->len-1]!=']'){
        g_string_truncate(json,start);
        g_warning("Ignoring invalid bundled content rules");
        return;
    }
    json->str[start]=',';
    g_string_truncate(json,json->len-1);
}
static GBytes *domain_rules(char **hosts) {
    GString *json=g_string_new_len(rules,sizeof rules-2);
    append_rules(json,uassets_json_gz,uassets_json_gz_len);
    if(!hosts)append_rules(json,domains_json_gz,domains_json_gz_len);
    for(guint i=0;hosts && hosts[i];i++){
        g_string_append(json,",{\"action\":{\"type\":\"block\"},\"trigger\":{\"load-type\":[\"third-party\"],"
                        "\"url-filter\":\"^https?://([^/]+\\\\.)?");
        for(const char *p=hosts[i];*p;p++){
            if(*p=='.')g_string_append(json,"\\\\");
            g_string_append_c(json,*p);
        }
        g_string_append(json,"[:/]\"}}");
    }
    g_string_append_c(json,']');
    return g_string_free_to_bytes(json);
}
static GFileMonitor *rules_monitor;
static guint refresh_source;
static void load_rules(gboolean refresh);
static gboolean refresh_rules(gpointer unused) {
    if(preparing)return G_SOURCE_CONTINUE;
    refresh_source=0;
    if(shield)load_rules(TRUE);
    return G_SOURCE_REMOVE;
}
static void rules_changed(GFileMonitor *monitor,GFile *file,GFile *other,
                          GFileMonitorEvent event,gpointer data) {
    if(!refresh_source)refresh_source=g_timeout_add(750,refresh_rules,NULL);
}
static void filter_ready(GObject *store, GAsyncResult *result, gpointer data) {
    g_autoptr(GError) err = NULL;
    WebKitUserContentFilterStore *cache = (WebKitUserContentFilterStore *)store;
    WebKitUserContentFilter *next=NULL;
    if (!data) {
        next = wk.user_content_filter_store_load_finish(cache,result,NULL);
        char **hosts=g_object_get_data(store,"updated-domains");
        if(!next && hosts){
            g_autoptr(GBytes) all=domain_rules(hosts);
            wk.user_content_filter_store_save(cache,g_object_get_data(store,"update-key"),all,
                NULL,filter_ready,GINT_TO_POINTER(3));
            return;
        }
        if (!next) {
            g_autoptr(GBytes) all = domain_rules(NULL);
            wk.user_content_filter_store_save(cache,FILTER_KEY,all,NULL,filter_ready,GINT_TO_POINTER(1));
            return;
        }
    } else {
        next = wk.user_content_filter_store_save_finish(cache,result,&err);
        if(!next && filter){
            preparing=FALSE;
            g_warning("Filter update rejected, keeping the active list: %s",err->message);
        } else if(!next && GPOINTER_TO_INT(data)==3){
            g_warning("Using bundled domains after filter update failure: %s",err->message);
            g_object_set_data(store,"updated-domains",NULL);
            wk.user_content_filter_store_load(cache,FILTER_KEY,NULL,filter_ready,NULL);
            return;
        }
        if (!next && !filter && GPOINTER_TO_INT(data)==1) {
            g_warning("Extended blocking unavailable: %s",err->message);
            g_autoptr(GBytes) base = g_bytes_new_static(rules,sizeof rules-1);
            wk.user_content_filter_store_save(cache,"base",base,NULL,filter_ready,GINT_TO_POINTER(2));
            return;
        }
    }
    preparing=FALSE;
    if(next) {
        if(filter)wk.user_content_filter_unref(filter);
        filter=next;
        failed=FALSE;
    }
    if (!filter) {
        failed=TRUE;
        g_warning("Blocker unavailable: %s",err->message);
        gtk_window_set_title(GTK_WINDOW(window),"Kaze — Blocker unavailable");
    }
    for(guint i=0;i<views->len;i++){
        WebKitWebView *w=views->pdata[i];
        if (!w) continue;
        set_filter(w);
        g_autofree char *pending=g_object_steal_data(G_OBJECT(w),"pending");
        if (pending) wk.web_view_load_uri(w,pending);
    }
}
static void load_rules(gboolean refresh) {
    char *key=NULL;
    char **hosts=updated_domains(&key);
    if(refresh && (!key || (filter && !strcmp(key,wk.user_content_filter_get_identifier(filter))))) {
        g_strfreev(hosts);
        g_free(key);
        return;
    }
    preparing=TRUE;
    g_autofree char *dir=g_build_filename(g_get_user_cache_dir(),"SearchLite","filters",NULL);
    WebKitUserContentFilterStore *store=wk.user_content_filter_store_new(dir);
    g_object_set_data_full(G_OBJECT(store),"updated-domains",hosts,(GDestroyNotify)g_strfreev);
    g_object_set_data_full(G_OBJECT(store),"update-key",key,g_free);
    wk.user_content_filter_store_load(store,key?key:FILTER_KEY,NULL,filter_ready,NULL);
    g_object_unref(store);
}
static void prepare_filter(void) {
    if(!shield || preparing || failed)return;
    if(!rules_monitor) {
        g_autofree char *path=g_build_filename(g_get_user_data_dir(),"Kaze","easylist.hosts",NULL);
        g_autoptr(GFile) file=g_file_new_for_path(path);
        rules_monitor=g_file_monitor_file(file,G_FILE_MONITOR_NONE,NULL,NULL);
        if(rules_monitor)g_signal_connect(rules_monitor,"changed",G_CALLBACK(rules_changed),NULL);
    }
    load_rules(filter!=NULL);
}

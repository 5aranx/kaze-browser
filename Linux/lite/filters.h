// Network domains and generic cosmetic selectors from Sources/Search/Shield.swift (MIT).
static const char rules[] = "["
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
"]";
static WebKitUserContentFilter *filter;
static gboolean preparing, failed;
static void set_filter(WebKitWebView *w) {
    WebKitUserContentManager *m = wk.web_view_get_user_content_manager(w);
    wk.user_content_manager_remove_all_filters(m);
    if (filter && shield) wk.user_content_manager_add_filter(m,filter);
}
static void filter_ready(GObject *store, GAsyncResult *result, gpointer data) {
    g_autoptr(GError) err = NULL;
    filter = wk.user_content_filter_store_save_finish((WebKitUserContentFilterStore *)store,result,&err);
    preparing=FALSE;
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
static void prepare_filter(void) {
    if (!shield || preparing || filter || failed) return;
    preparing=TRUE;
    g_autofree char *dir=g_build_filename(g_get_user_cache_dir(),"SearchLite","filters",NULL);
    WebKitUserContentFilterStore *store=wk.user_content_filter_store_new(dir);
    g_autoptr(GBytes) bytes=g_bytes_new_static(rules,sizeof rules-1);
    wk.user_content_filter_store_save(store,"kaze",bytes,NULL,filter_ready,NULL);
    g_object_unref(store);
}

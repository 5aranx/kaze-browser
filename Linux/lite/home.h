// Native new tab. Decode the landscape only while a blank tab is visible.
static GtkWidget *home, *home_search;
static cairo_surface_t *landscape;
static guint art_timer;
static void release_art(GtkWidget *widget, gpointer unused) {
    if(art_timer) g_source_remove(art_timer);
    art_timer=0;
    if (landscape) cairo_surface_destroy(landscape);
    landscape = NULL;
}
static gboolean expire_art(gpointer unused) {
    art_timer=0;
    release_art(NULL,NULL);
    schedule_trim();
    return G_SOURCE_REMOVE;
}
static gboolean paint_home(GtkWidget *widget, cairo_t *cr, gpointer unused) {
    int w = gtk_widget_get_allocated_width(widget), h = gtk_widget_get_allocated_height(widget);
    if (!landscape) {
        static void *lib;
        if (!lib) lib = dlopen("libwebp.so.7", RTLD_LAZY | RTLD_LOCAL);
        unsigned char *(*decode)(const unsigned char *, size_t, int *, int *) =
            lib ? dlsym(lib, "WebPDecodeBGRA") : NULL;
        void (*dispose)(void *) = lib ? dlsym(lib, "WebPFree") : NULL;
        int x, y;
        unsigned char *pixels = decode && dispose ? decode(home_webp,home_webp_len,&x,&y) : NULL;
        if (pixels) {
            static cairo_user_data_key_t key;
            landscape = cairo_image_surface_create_for_data(pixels,CAIRO_FORMAT_RGB24,x,y,x*4);
            cairo_surface_set_user_data(landscape,&key,pixels,dispose);
        }
    }
    cairo_set_source_rgb(cr,1,.93,.83);
    cairo_paint(cr);
    if (landscape) {
        double x = cairo_image_surface_get_width(landscape), y = cairo_image_surface_get_height(landscape);
        double scale = MAX(w/x,h/y);
        cairo_translate(cr,(w-x*scale)/2,(h-y*scale)/2);
        cairo_scale(cr,scale,scale);
        cairo_set_source_surface(cr,landscape,0,0);
        cairo_paint(cr);
        // The compositor retains the painted frame. Keep decoded pixels only
        // through a burst of resize/expose events, then reclaim the buffer.
        if(art_timer) g_source_remove(art_timer);
        art_timer=g_timeout_add(1500,expire_art,NULL);
    }
    return FALSE;
}
static void search_home(GtkEntry *field, gpointer unused) {
    gtk_entry_set_text(GTK_ENTRY(entry), gtk_entry_get_text(field));
    send_event(1);
}
static void fit_home(GtkWidget *widget, GtkAllocation *a, gpointer box) {
    int width = MIN(540, MAX(120,a->width-36));
    int old;
    gtk_widget_get_size_request(box,&old,NULL);
    if (width != old) gtk_widget_set_size_request(box,width,-1);
    int offset = MAX(0,MIN(a->height/5,a->height-240));
    if (offset != gtk_widget_get_margin_bottom(box)) gtk_widget_set_margin_bottom(box,offset);
}
// Starting on a restored URL should not allocate a second search field,
// shortcut buttons or their styling. Only the first visible Home needs them.
static void build_home(GtkWidget *widget, gpointer unused) {
    if(home_search)return;
    GtkWidget *art = gtk_drawing_area_new();
    gtk_container_add(GTK_CONTAINER(home),art);
    g_signal_connect(art,"draw",G_CALLBACK(paint_home),NULL);
    g_signal_connect(home,"hide",G_CALLBACK(release_art),NULL);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL,16);
    gtk_widget_set_name(box,"kaze-home");
    gtk_widget_set_halign(box,GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box,GTK_ALIGN_CENTER);
    gtk_overlay_add_overlay(GTK_OVERLAY(home),box);
    g_signal_connect(home,"size-allocate",G_CALLBACK(fit_home),box);
    GtkWidget *title = gtk_label_new(ghost ? "Kaze  ·  Ghost" : private_mode ? "Kaze  ·  Guest" : "Kaze");
    gtk_container_add(GTK_CONTAINER(box),title);
    home_search = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(home_search),6);
    gtk_entry_set_placeholder_text(GTK_ENTRY(home_search),"Search Google or enter an address");
    gtk_entry_set_icon_from_icon_name(GTK_ENTRY(home_search),GTK_ENTRY_ICON_PRIMARY,"edit-find-symbolic");
    g_signal_connect(home_search,"activate",G_CALLBACK(search_home),NULL);
    gtk_container_add(GTK_CONTAINER(box),home_search);
    GtkWidget *links = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
    gtk_widget_set_halign(links,GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(box),links);
    tool(links,"user-bookmarks-symbolic","Bookmarks (Ctrl+Shift+O)",G_CALLBACK(action),2);
    tool(links,"document-open-recent-symbolic","History (Ctrl+H)",G_CALLBACK(action),3);
    tool(links,"folder-download-symbolic","Downloads (Ctrl+J)",G_CALLBACK(action),4);
    GtkCssProvider *style = gtk_css_provider_new();
    gtk_css_provider_load_from_data(style,
        "#kaze-home label {font: italic 54px serif;color:#000000;text-shadow:0 1px 6px #F6F4EE;}"
        "#kaze-home entry {min-height:28px;padding:5px 16px;font-size:16px;border-radius:20px;}"
        "#kaze-home button {padding:11px;min-width:22px;min-height:22px;border-radius:24px;}",-1,NULL);
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),GTK_STYLE_PROVIDER(style),600);
    g_object_unref(style);
    gtk_widget_show(art);
    gtk_widget_show_all(box);
}
static void init_home(void) {
    home = gtk_overlay_new();
    gtk_widget_set_no_show_all(home,TRUE);
    gtk_box_pack_start(GTK_BOX(page),home,TRUE,TRUE,0);
    g_signal_connect(home,"show",G_CALLBACK(build_home),NULL);
}

// Move a full-width overlay. The page and tab labels keep their allocations.
enum { EXIT_GRACE_MS = 420 };
static guint hover_timer, drawer_tick;
static double drawer_fraction, drawer_from;
static gboolean drawer_open, pending_reveal;
static gint64 drawer_start;

static gboolean place_drawer(GtkOverlay *overlay, GtkWidget *child,
                             GdkRectangle *rect, gpointer data) {
  if (child != panel)
    return FALSE;
  int available = gtk_widget_get_allocated_width(GTK_WIDGET(overlay));
  int width = MIN(expanded_width + 8, available);
  int visible = (int)(width * drawer_fraction + .5);
  *rect = (GdkRectangle){
      right_rail ? available - visible : visible - width, 8, width,
      MAX(1, gtk_widget_get_allocated_height(GTK_WIDGET(overlay)) - 16)};
  return TRUE;
}
static void drawer_position(double fraction) {
  int width = expanded_width + 8;
  gboolean same_pixel = (int)(width * drawer_fraction + .5) == (int)(width * fraction + .5);
  drawer_fraction = fraction;
  if (same_pixel && fraction > 0 && fraction < 1 && gtk_widget_get_visible(panel))
    return;
  gtk_widget_set_visible(panel, fraction > 0);
  gtk_widget_queue_allocate(gtk_widget_get_parent(panel));
}
static gboolean drawer_frame(GtkWidget *widget, GdkFrameClock *clock,
                             gpointer data) {
  gint64 now = gdk_frame_clock_get_frame_time(clock);
  double duration = (drawer_open ? 3000. : 2450.) * speed *
                    MAX(.35, fabs(drawer_open - drawer_from));
  double t = CLAMP((now - drawer_start) / duration, 0., 1.);
  // A smooth start avoids a large first-frame jump after the edge dwell.
  // Short reversals also decelerate to rest without overshooting.
  double eased = t * t * (3. - 2. * t);
  drawer_position(drawer_from + (drawer_open - drawer_from) * eased);
  if (t < 1)
    return G_SOURCE_CONTINUE;
  drawer_tick = 0;
  return G_SOURCE_REMOVE;
}
static void move_drawer(gboolean open, gboolean animate) {
  if (drawer_tick && open == drawer_open && animate && motion_enabled())
    return; // Repeated crossings must not restart an in-flight transition.
  if (drawer_tick)
    gtk_widget_remove_tick_callback(window, drawer_tick);
  drawer_tick = 0;
  drawer_open = open;
  drawer_from = drawer_fraction;
  drawer_start = g_get_monotonic_time();
  if (!animate || !motion_enabled() || drawer_from == open ||
      !gtk_widget_get_mapped(window)) {
    drawer_position(open);
    return;
  }
  drawer_tick = gtk_widget_add_tick_callback(window, drawer_frame, NULL, NULL);
}
static gboolean reveal_panel(gpointer show) {
  hover_timer = 0;
  move_drawer(auto_hide && show != NULL, TRUE);
  return G_SOURCE_REMOVE;
}
static void cancel_hover(void) {
  if (hover_timer)
    g_source_remove(hover_timer);
  hover_timer = 0;
}
static gboolean crossing(GtkWidget *widget, GdkEventCrossing *e,
                         gpointer data) {
  if (!auto_hide || e->detail == GDK_NOTIFY_INFERIOR)
    return FALSE;
  gboolean entering = e->type == GDK_ENTER_NOTIFY;
  // Movement across nested popup windows can repeat the same crossing.
  // Preserve the original deadline; only the opposite direction cancels it.
  if (hover_timer && pending_reveal == entering)
    return FALSE;
  cancel_hover();
  pending_reveal = entering;
  if (entering) {
    if (drawer_open)
      return FALSE;
    if (drawer_fraction > 0)
      move_drawer(TRUE, TRUE);
    else if (widget == edge)
      hover_timer =
          g_timeout_add(edge_dwell, reveal_panel, GINT_TO_POINTER(1));
  } else if (drawer_open) {
    hover_timer = g_timeout_add(EXIT_GRACE_MS, reveal_panel, NULL);
  }
  return FALSE;
}

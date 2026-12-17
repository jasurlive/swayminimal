// The current media player, without playerctl: follows every MPRIS player on the session bus and picks the
// one playing most recently active, else the most recently active one (what playerctld does). Shared by
// panels (control center, media keys) and helpers/media.c (the bar capsule). Needs only gio.
typedef struct { char *name; GDBusProxy *proxy; gint64 active; } MprisPlayer;

static struct {
    GDBusConnection *bus;
    GPtrArray *players;          // MprisPlayer
    void (*changed)(void);
} MP;

static void mpris_player_free(gpointer p) {
    MprisPlayer *m = p;
    if (m->proxy) {
        g_signal_handlers_disconnect_by_data(m->proxy, m);
        g_object_unref(m->proxy);
    }
    g_free(m->name);
    g_free(m);
}

static gboolean mpris_playing(MprisPlayer *m) {
    GVariant *v = m->proxy ? g_dbus_proxy_get_cached_property(m->proxy, "PlaybackStatus") : NULL;
    gboolean on = v && !strcmp(g_variant_get_string(v, NULL), "Playing");
    if (v) g_variant_unref(v);
    return on;
}

// NULL when no player is there
static GDBusProxy *mpris_current(void) {
    MprisPlayer *best = NULL;
    for (guint i = 0; MP.players && i < MP.players->len; i++) {
        MprisPlayer *m = g_ptr_array_index(MP.players, i);
        if (!m->proxy) continue;
        if (!best || mpris_playing(m) > mpris_playing(best) ||
            (mpris_playing(m) == mpris_playing(best) && m->active > best->active)) best = m;
    }
    return best ? best->proxy : NULL;
}

static void mpris_props(GDBusProxy *p, GVariant *ch, GStrv inv, gpointer d) {
    (void)p; (void)ch; (void)inv;
    ((MprisPlayer *)d)->active = g_get_monotonic_time();
    MP.changed();
}

static void mpris_ready(GObject *src, GAsyncResult *res, gpointer d) {
    (void)src;
    GDBusProxy *p = g_dbus_proxy_new_finish(res, NULL);
    char *name = d;
    for (guint i = 0; p && i < MP.players->len; i++) {
        MprisPlayer *m = g_ptr_array_index(MP.players, i);
        if (strcmp(m->name, name) || m->proxy) continue;
        m->proxy = g_steal_pointer(&p);
        m->active = g_get_monotonic_time();
        g_signal_connect(m->proxy, "g-properties-changed", G_CALLBACK(mpris_props), m);
        MP.changed();
    }
    if (p) g_object_unref(p);   // gone again before it was ready
    g_free(name);
}

static void mpris_add(const char *name) {
    // playerctld only mirrors the other players: following it too would count each player twice
    if (!strcmp(name, "org.mpris.MediaPlayer2.playerctld")) return;
    MprisPlayer *m = g_new0(MprisPlayer, 1);
    m->name = g_strdup(name);
    g_ptr_array_add(MP.players, m);
    g_dbus_proxy_new(MP.bus, G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START, NULL, name, "/org/mpris/MediaPlayer2",
                     "org.mpris.MediaPlayer2.Player", NULL, mpris_ready, g_strdup(name));
}

static void mpris_owner(GDBusConnection *c, const char *s, const char *path, const char *iface, const char *sig,
                        GVariant *args, gpointer d) {
    (void)c; (void)s; (void)path; (void)iface; (void)sig; (void)d;
    const char *name, *old, *now;
    g_variant_get(args, "(&s&s&s)", &name, &old, &now);
    for (guint i = 0; i < MP.players->len; i++)
        if (!strcmp(((MprisPlayer *)g_ptr_array_index(MP.players, i))->name, name)) g_ptr_array_remove_index(MP.players, i--);
    if (*now) mpris_add(name);
    MP.changed();
}

static void mpris_init(void (*changed)(void)) {
    MP.changed = changed;
    MP.bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    MP.players = g_ptr_array_new_with_free_func(mpris_player_free);
    if (!MP.bus) return;
    g_dbus_connection_signal_subscribe(MP.bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
                                       "/org/freedesktop/DBus", "org.mpris.MediaPlayer2",
                                       G_DBUS_SIGNAL_FLAGS_MATCH_ARG0_NAMESPACE, mpris_owner, NULL, NULL);
    GVariant *r = g_dbus_connection_call_sync(MP.bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                                              "ListNames", NULL, G_VARIANT_TYPE("(as)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL, NULL);
    if (!r) return;
    GVariantIter *it;
    const char *n;
    g_variant_get(r, "(as)", &it);
    while (g_variant_iter_loop(it, "&s", &n))
        if (g_str_has_prefix(n, "org.mpris.MediaPlayer2.")) mpris_add(n);
    g_variant_iter_free(it);
    g_variant_unref(r);
}

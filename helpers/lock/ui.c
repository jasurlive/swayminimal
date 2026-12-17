// The lock look, shared by helpers/lock.c (screen lock) and helpers/greeter.c (login screen): a big clock,
// the date, and a card with the user and a password field. Styled by lock.css (themed by Settings).
// One copy per monitor (lock) or one (greeter); the password typed in any of them is submitted.
typedef struct { GtkWidget *root, *clock, *date, *user, *entry, *prev, *next; } LockUi;

static struct {
    GPtrArray *uis;                         // LockUi
    void (*submit)(const char *password);   // Enter with a password
    void (*step)(int);                      // ↑/↓, the arrows: switch user (greeter); NULL = no arrows
    char *user;                             // "󰌾   name"
    gboolean busy;
} UI;

static void ui_css(const char *path) {
    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_path(p, path);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(p),
                                               GTK_STYLE_PROVIDER_PRIORITY_USER);
}

static gboolean ui_tick(gpointer d) {   // clock, date, Caps Lock
    (void)d;
    GDateTime *now = g_date_time_new_now_local();
    char *t = g_date_time_format(now, "%H:%M"), *dt = g_date_time_format(now, "%A, %d %B");
    GdkDevice *kb = gdk_seat_get_keyboard(gdk_display_get_default_seat(gdk_display_get_default()));
    gboolean caps = kb && gdk_device_get_caps_lock_state(kb);
    for (guint i = 0; UI.uis && i < UI.uis->len; i++) {
        LockUi *u = g_ptr_array_index(UI.uis, i);
        gtk_label_set_label(GTK_LABEL(u->clock), t);
        gtk_label_set_label(GTK_LABEL(u->date), dt);
        if (caps) gtk_widget_add_css_class(u->entry, "caps");
        else gtk_widget_remove_css_class(u->entry, "caps");
    }
    g_free(t); g_free(dt);
    g_date_time_unref(now);
    return G_SOURCE_CONTINUE;
}

static void ui_set_user(const char *name) {
    g_free(UI.user);
    UI.user = g_strdup_printf("\U000f033e   %s", name);
    for (guint i = 0; UI.uis && i < UI.uis->len; i++) gtk_label_set_label(GTK_LABEL(((LockUi *)g_ptr_array_index(UI.uis, i))->user), UI.user);
}

// every password field: the placeholder, red when failed, greyed out while busy
static void ui_state(const char *placeholder, gboolean fail, gboolean busy) {
    UI.busy = busy;
    for (guint i = 0; UI.uis && i < UI.uis->len; i++) {
        LockUi *u = g_ptr_array_index(UI.uis, i);
        gtk_editable_set_text(GTK_EDITABLE(u->entry), "");
        g_object_set(u->entry, "placeholder-text", placeholder, NULL);
        if (fail) gtk_widget_add_css_class(u->entry, "fail");
        else gtk_widget_remove_css_class(u->entry, "fail");
        gtk_widget_set_sensitive(u->entry, !busy);
        if (!busy) gtk_widget_grab_focus(u->entry);
    }
}

static void ui_activate(GtkWidget *e, gpointer d) {
    (void)d;
    char *pw = g_strdup(gtk_editable_get_text(GTK_EDITABLE(e)));
    if (!UI.busy && *pw) UI.submit(pw);   // empty input is ignored
    else g_free(pw);
}

static void ui_changed(GtkEditable *e, gpointer d) {   // typing again clears the failed state
    (void)d;
    if (!gtk_widget_has_css_class(GTK_WIDGET(e), "fail")) return;
    gtk_widget_remove_css_class(GTK_WIDGET(e), "fail");
    g_object_set(e, "placeholder-text", "Password…", NULL);
}

static void ui_arrow(GtkButton *b, gpointer step) { (void)b; if (!UI.busy) UI.step(GPOINTER_TO_INT(step)); }

static gboolean ui_key(GtkEventControllerKey *c, guint key, guint code, GdkModifierType st, gpointer d) {
    (void)c; (void)code; (void)st; (void)d;
    if (!UI.step || UI.busy) return FALSE;
    if (key == GDK_KEY_Up || key == GDK_KEY_Page_Up) { UI.step(-1); return TRUE; }
    if (key == GDK_KEY_Down || key == GDK_KEY_Page_Down) { UI.step(1); return TRUE; }
    return FALSE;
}

// ---------------------------------------------------------------- hyprlock geometry (the screen lock)
// hyprminimal's lock screen is hyprlock (hyprlock.conf there): every piece sits at its own offset from the
// screen centre, in physical pixels whatever the monitor's scale, and its font sizes are points (4/3 px).
// The lock does the same: one rule set per scale (class "hl-N", N = scale x 100) turns those physical
// numbers into GTK's logical px, and each piece is centred in an overlay and pushed off-centre by a margin
// of twice its offset. Colours and the font still come from lock.css (Settings themes it).
// Offsets: y up from the centre, as in hyprlock.conf.
#define HL_CLOCK_Y 220   // label, font_size 120
#define HL_DATE_Y  105   // label, font_size 18
#define HL_CARD_Y  (-90) // shape 460 x 150, border 1
#define HL_USER_Y  (-45) // label, font_size 15
#define HL_INPUT_Y (-115)// input-field 380 x 48, outline 2 (placeholder: height / 4 pt)

static void hl_css(int key, double s) {
    static GHashTable *done;
    if (!done) done = g_hash_table_new(NULL, NULL);
    if (g_hash_table_contains(done, GINT_TO_POINTER(key))) return;
    g_hash_table_add(done, GINT_TO_POINTER(key));
    #define L(v) ((v) / s)                                            /* physical px -> logical px */
    #define PT(v) ((v) * 4.0 / 3.0 / s)                               /* points -> logical px */
    #define AT(y) ((y) > 0 ? 0 : -2.0 * (y) / s), ((y) > 0 ? 2.0 * (y) / s : 0)   /* margin-top, -bottom */
    char *css = g_strdup_printf(
        ".hl-%d .clock { font-size: %.3fpx; margin: %.3fpx 0 %.3fpx 0; }\n"
        ".hl-%d .date { font-size: %.3fpx; margin: %.3fpx 0 %.3fpx 0; }\n"
        ".hl-%d .card { border-width: %.3fpx; min-width: %.3fpx; min-height: %.3fpx; margin: %.3fpx 0 %.3fpx 0; }\n"
        ".hl-%d .user-row { margin: %.3fpx 0 %.3fpx 0; }\n"
        ".hl-%d .user { font-size: %.3fpx; margin: 0; }\n"
        ".hl-%d .password { border-width: %.3fpx; min-width: %.3fpx; min-height: %.3fpx; padding: 0 %.3fpx;"
        " font-size: %.3fpx; margin: %.3fpx 0 %.3fpx 0; }\n",
        key, PT(120), AT(HL_CLOCK_Y),
        key, PT(18), AT(HL_DATE_Y),
        key, L(1), L(460 - 2), L(150 - 2), AT(HL_CARD_Y),
        key, AT(HL_USER_Y),
        key, PT(15),
        key, L(2), L(380 - 4 - 28), L(48 - 4), L(14), PT(48 / 4), AT(HL_INPUT_Y));
    #undef L
    #undef PT
    #undef AT
    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_string(p, css);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(p),
                                               GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
    g_free(css);
}

static void hl_place(GtkWidget *overlay, GtkWidget *w) {
    gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), w);
}

// the look inside a new window (the caller shows it). scale > 0: hyprlock's layout for a monitor of that
// scale (the screen lock); 0: one centred column (the login screen, like hyprminimal's greeter)
static LockUi *ui_new_scaled(GtkWindow *win, gboolean arrows, double scale);
G_GNUC_UNUSED static LockUi *ui_new(GtkWindow *win, gboolean arrows) { return ui_new_scaled(win, arrows, 0); }

static LockUi *ui_new_scaled(GtkWindow *win, gboolean arrows, double scale) {
    if (!UI.uis) UI.uis = g_ptr_array_new_with_free_func(g_free);
    LockUi *u = g_new0(LockUi, 1);
    u->root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(u->root, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(u->root, GTK_ALIGN_CENTER);
    u->clock = gtk_label_new(NULL);
    u->date = gtk_label_new(NULL);
    gtk_widget_add_css_class(u->clock, "clock");
    gtk_widget_add_css_class(u->date, "date");
    gtk_box_append(GTK_BOX(u->root), u->clock);
    gtk_box_append(GTK_BOX(u->root), u->date);

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(card, "card");
    gtk_widget_set_halign(card, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class(row, "user-row");
    gtk_widget_set_halign(row, GTK_ALIGN_CENTER);
    u->user = gtk_label_new(UI.user);
    gtk_widget_add_css_class(u->user, "user");
    u->prev = gtk_button_new_with_label("\U000f0141");
    u->next = gtk_button_new_with_label("\U000f0142");
    for (int i = 0; i < 2; i++) {
        GtkWidget *b = i ? u->next : u->prev;
        gtk_widget_add_css_class(b, "arrow");
        gtk_widget_set_focusable(b, FALSE);
        gtk_widget_set_visible(b, arrows);
        g_signal_connect(b, "clicked", G_CALLBACK(ui_arrow), GINT_TO_POINTER(i ? 1 : -1));
    }
    gtk_box_append(GTK_BOX(row), u->prev);
    gtk_box_append(GTK_BOX(row), u->user);
    gtk_box_append(GTK_BOX(row), u->next);
    gtk_box_append(GTK_BOX(card), row);

    u->entry = gtk_password_entry_new();
    gtk_widget_add_css_class(u->entry, "password");
    gtk_widget_set_halign(u->entry, GTK_ALIGN_CENTER);
    g_object_set(u->entry, "placeholder-text", "Password…", NULL);
    g_signal_connect(u->entry, "activate", G_CALLBACK(ui_activate), NULL);
    g_signal_connect(u->entry, "changed", G_CALLBACK(ui_changed), NULL);
    gtk_box_append(GTK_BOX(card), u->entry);
    gtk_box_append(GTK_BOX(u->root), card);

    if (scale > 0) {   // hyprlock: the same pieces, each on its own at hyprlock's offset
        int key = (int)(scale * 100 + 0.5);
        hl_css(key, scale);
        GtkWidget *ov = gtk_overlay_new(), *bg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        char cls[16];
        g_snprintf(cls, sizeof cls, "hl-%d", key);
        gtk_widget_add_css_class(ov, cls);
        gtk_widget_add_css_class(bg, "bg");
        gtk_overlay_set_child(GTK_OVERLAY(ov), bg);
        GtkWidget *parts[] = {u->clock, u->date, card, row, u->entry};
        for (int i = 0; i < 5; i++) {
            g_object_ref(parts[i]);
            gtk_widget_unparent(parts[i]);
        }
        for (int i = 0; i < 5; i++) {
            hl_place(ov, parts[i]);
            g_object_unref(parts[i]);
        }
        gtk_editable_set_alignment(GTK_EDITABLE(u->entry), 0.5);   // dots_center, centred placeholder
        u->root = ov;
    }

    gtk_window_set_decorated(win, FALSE);
    gtk_window_set_child(win, u->root);
    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(ui_key), NULL);
    gtk_widget_add_controller(GTK_WIDGET(win), keys);
    g_ptr_array_add(UI.uis, u);
    return u;
}

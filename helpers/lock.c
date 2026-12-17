// pkg-config: gtk4 gtk4-layer-shell-0 -lpam
// The screen lock (Super+L, the session menu): sway's session lock (ext-session-lock) with the lock look on
// every monitor, checked with PAM. Runs only while locked; exits 0 once unlocked. If it dies, sway keeps the
// screen locked and bin/swayminimal-msg lock starts it again.
// Look: .generated/lock.css (Settings themes it), else the repo's helpers/lock/lock.css.
// PAM service: /etc/pam.d/swayminimal-lock (install.sh: the distribution's usual password stack).
// Fingerprint: when fprintd has a reader with your finger enrolled, a matching finger unlocks too, at any time,
// next to the password field (fprintd's D-Bus API; nothing happens without fprintd or a reader).
#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-session-lock.h>
#include <pwd.h>
#include <security/pam_appl.h>
#include <string.h>
#include <unistd.h>

#include "lock/ui.c"

static GtkSessionLockInstance *LOCK;
static GMainLoop *loop;
static int rc = 1;
static const char *user;
static int failures;

// ---------------------------------------------------------------- PAM (worker thread)
static int conv(int n, const struct pam_message **msg, struct pam_response **resp, void *pw) {
    struct pam_response *r = calloc(n, sizeof *r);
    if (!r) return PAM_BUF_ERR;
    for (int i = 0; i < n; i++)   // the password for every hidden or visible prompt; info and errors: nothing
        if (msg[i]->msg_style == PAM_PROMPT_ECHO_OFF || msg[i]->msg_style == PAM_PROMPT_ECHO_ON) r[i].resp = strdup(pw);
    *resp = r;
    return PAM_SUCCESS;
}

typedef struct { char *password, *err; } Job;

static gboolean auth_done(gpointer d) {
    Job *j = d;
    if (!j->err) gtk_session_lock_instance_unlock(LOCK);
    else {
        char *t = g_strdup_printf("%s (%d)", j->err, ++failures);
        ui_state(t, TRUE, FALSE);
        g_free(t);
    }
    g_free(j->err);
    g_free(j);
    return G_SOURCE_REMOVE;
}

static gpointer auth(gpointer d) {
    Job *j = d;
    pam_handle_t *h = NULL;
    struct pam_conv c = {conv, j->password};
    int r = pam_start("swayminimal-lock", user, &c, &h);
    if (r == PAM_SUCCESS) r = pam_authenticate(h, 0);
    if (r == PAM_SUCCESS) r = pam_acct_mgmt(h, 0);
    if (r != PAM_SUCCESS) j->err = g_strdup(r == PAM_AUTH_ERR ? "Wrong password" : pam_strerror(h, r));
    if (h) pam_end(h, r);
    explicit_bzero(j->password, strlen(j->password));
    g_free(j->password);
    g_idle_add(auth_done, j);
    return NULL;
}

static void submit(const char *password) {
    Job *j = g_new0(Job, 1);
    j->password = (char *)password;
    ui_state("Checking…", FALSE, TRUE);
    g_thread_unref(g_thread_new("pam", auth, j));
}

// ---------------------------------------------------------------- fingerprint (fprintd over D-Bus)
// GetDefaultDevice -> Claim -> VerifyStart, then VerifyStatus signals: a match unlocks, a miss shows in the
// field and scanning starts again. Any error (no fprintd, no reader, nothing enrolled) just ends it.
#define FP "net.reactivated.Fprint"
static struct { GDBusConnection *bus; char *dev; } FPR;

static void fp_call(const char *method, GVariant *args, GAsyncReadyCallback done) {
    g_dbus_connection_call(FPR.bus, FP, FPR.dev, FP ".Device", method, args, NULL, G_DBUS_CALL_FLAGS_NONE, -1,
                           NULL, done, NULL);
}

static void fp_ignore(GObject *o, GAsyncResult *r, gpointer d) {
    (void)d;
    GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL);
    if (v) g_variant_unref(v);
}

static void fp_status(GDBusConnection *c, const char *sender, const char *path, const char *iface, const char *sig,
                      GVariant *params, gpointer d) {
    (void)c; (void)sender; (void)path; (void)iface; (void)sig; (void)d;
    const char *result;
    gboolean done;
    g_variant_get(params, "(&sb)", &result, &done);
    if (!strcmp(result, "verify-match")) { gtk_session_lock_instance_unlock(LOCK); return; }
    if (!done) return;   // retry-scan, swipe-too-short...: the reader keeps going
    if (strcmp(result, "verify-no-match")) return;   // disconnected or failed: no more fingerprint
    char *t = g_strdup_printf("Fingerprint not recognised (%d)", ++failures);
    if (!UI.busy) ui_state(t, TRUE, FALSE);
    g_free(t);
    fp_call("VerifyStop", NULL, fp_ignore);
    fp_call("VerifyStart", g_variant_new("(s)", "any"), fp_ignore);
}

static void fp_claimed(GObject *o, GAsyncResult *r, gpointer d) {
    (void)d;
    GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL);
    if (!v) return;
    g_variant_unref(v);
    g_dbus_connection_signal_subscribe(FPR.bus, FP, FP ".Device", "VerifyStatus", FPR.dev, NULL,
                                       G_DBUS_SIGNAL_FLAGS_NONE, fp_status, NULL, NULL);
    fp_call("VerifyStart", g_variant_new("(s)", "any"), fp_ignore);
}

static void fp_device(GObject *o, GAsyncResult *r, gpointer d) {
    (void)d;
    GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL);
    if (!v) return;
    g_variant_get(v, "(o)", &FPR.dev);
    g_variant_unref(v);
    fp_call("Claim", g_variant_new("(s)", user), fp_claimed);   // released by fprintd when we exit
}

static void fp_start(void) {
    if (!(FPR.bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL))) return;
    g_dbus_connection_call(FPR.bus, FP, "/net/reactivated/Fprint/Manager", FP ".Manager", "GetDefaultDevice", NULL,
                           G_VARIANT_TYPE("(o)"), G_DBUS_CALL_FLAGS_NONE, -1, NULL, fp_device, NULL);
}

// ---------------------------------------------------------------- lock surfaces
static void ui_forget(GtkWindow *win) {   // its window is going away (a monitor was unplugged)
    for (guint i = 0; UI.uis && i < UI.uis->len; i++)
        if (gtk_widget_get_root(((LockUi *)g_ptr_array_index(UI.uis, i))->root) == GTK_ROOT(win))
            g_ptr_array_remove_index(UI.uis, i--);
}

static void cover(GdkMonitor *mon) {
    GtkWindow *w = GTK_WINDOW(gtk_window_new());
    ui_new_scaled(w, FALSE, gdk_monitor_get_scale(mon));   // hyprlock's layout, like hyprminimal
    gtk_widget_set_cursor_from_name(GTK_WIDGET(w), "none");   // no pointer on the lock screen
    g_signal_connect(w, "destroy", G_CALLBACK(ui_forget), NULL);
    gtk_session_lock_instance_assign_window_to_monitor(LOCK, w, mon);
}

static void monitors_changed(GListModel *l, guint pos, guint removed, guint added, gpointer d) {
    (void)removed; (void)d;
    for (guint i = pos; i < pos + added; i++) {   // a monitor plugged in while locked
        GdkMonitor *m = g_list_model_get_item(l, i);
        cover(m);
        g_object_unref(m);
    }
    ui_tick(NULL);
}

static void on_locked(GtkSessionLockInstance *l, gpointer d) { (void)l; (void)d; fp_start(); }
static void on_failed(GtkSessionLockInstance *l, gpointer d) { (void)l; (void)d; g_main_loop_quit(loop); }
static void on_unlocked(GtkSessionLockInstance *l, gpointer d) { (void)l; (void)d; rc = 0; g_main_loop_quit(loop); }

int main(void) {
    gtk_init();
    if (!gtk_session_lock_is_supported()) { g_printerr("the compositor has no session lock\n"); return 1; }
    struct passwd *pw = getpwuid(getuid());
    if (!pw) return 1;
    user = pw->pw_name;
    // the look: the themed copy next to the binary (.generated/bin/lock -> .generated/lock.css), else the repo's
    char *exe = g_file_read_link("/proc/self/exe", NULL), *bin = g_path_get_dirname(exe), *gen = g_path_get_dirname(bin);
    char *css = g_build_filename(gen, "lock.css", NULL);
    if (!g_file_test(css, G_FILE_TEST_EXISTS)) { g_free(css); css = g_build_filename(gen, "..", "helpers", "lock", "lock.css", NULL); }
    ui_css(css);
    g_free(css); g_free(gen); g_free(bin); g_free(exe);
    UI.submit = submit;
    ui_set_user(user);

    loop = g_main_loop_new(NULL, FALSE);
    LOCK = gtk_session_lock_instance_new();
    g_signal_connect(LOCK, "locked", G_CALLBACK(on_locked), NULL);
    g_signal_connect(LOCK, "failed", G_CALLBACK(on_failed), NULL);
    g_signal_connect(LOCK, "unlocked", G_CALLBACK(on_unlocked), NULL);
    if (!gtk_session_lock_instance_lock(LOCK)) return 1;
    GListModel *mons = gdk_display_get_monitors(gdk_display_get_default());
    for (guint i = 0; i < g_list_model_get_n_items(mons); i++) {
        GdkMonitor *m = g_list_model_get_item(mons, i);
        cover(m);
        g_object_unref(m);
    }
    g_signal_connect(mons, "items-changed", G_CALLBACK(monitors_changed), NULL);
    ui_tick(NULL);
    g_timeout_add_seconds(1, ui_tick, NULL);
    g_main_loop_run(loop);
    return rc;
}

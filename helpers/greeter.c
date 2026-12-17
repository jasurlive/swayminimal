// pkg-config: gtk4 json-glib-1.0
// The login screen: the lock look (helpers/lock/ui.c) as a greetd greeter. Runs as the `greeter` user inside a
// bare sway (bin/swayminimal-greeter writes its config) and talks to greetd over $GREETD_SOCK.
// ↑/↓ or the arrows pick the user; the last one who logged in is preselected.
//   greeter            the real greeter
//   greeter --test     a window with a fake greetd (password "test"); Esc quits
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>
#include <pwd.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "lock/ui.c"

#define SHARE "/usr/local/share/swayminimal-greeter"
#define STATE "/var/cache/swayminimal-greeter/last-user"

static gboolean test_mode;
static char **users, **names;   // login and display names, NULL-terminated
static int n_users, cur;

// ---------------------------------------------------------------- greetd IPC
// 4-byte native-endian length + JSON, both ways.
static int gfd = -1;

static gboolean rd(void *buf, size_t n) {
    for (size_t got = 0; got < n;) {
        ssize_t r = read(gfd, (char *)buf + got, n - got);
        if (r <= 0) return FALSE;
        got += r;
    }
    return TRUE;
}

// send {"type": type, key: value...} (value: a string, or a NULL-terminated string array for a key ending in [])
static JsonObject *call(const char *type, ...) {
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "type");
    json_builder_add_string_value(b, type);
    va_list ap;
    va_start(ap, type);
    for (const char *k; (k = va_arg(ap, const char *));) {
        if (g_str_has_suffix(k, "[]")) {
            char *name = g_strndup(k, strlen(k) - 2);
            json_builder_set_member_name(b, name);
            g_free(name);
            json_builder_begin_array(b);
            for (const char **v = va_arg(ap, const char **); *v; v++) json_builder_add_string_value(b, *v);
            json_builder_end_array(b);
        } else {
            json_builder_set_member_name(b, k);
            json_builder_add_string_value(b, va_arg(ap, const char *));
        }
    }
    va_end(ap);
    json_builder_end_object(b);
    JsonNode *root = json_builder_get_root(b);
    char *s = json_to_string(root, FALSE);
    json_node_unref(root);
    g_object_unref(b);
    uint32_t len = strlen(s);
    gboolean ok = write(gfd, &len, 4) == 4 && write(gfd, s, len) == (ssize_t)len;
    explicit_bzero(s, len);   // may hold the password
    g_free(s);
    if (!ok || !rd(&len, 4) || len > (1 << 20)) return NULL;
    char *buf = g_malloc(len + 1);
    JsonNode *n = NULL;
    if (rd(buf, len)) { buf[len] = 0; n = json_from_string(buf, NULL); }
    g_free(buf);
    JsonObject *o = n && JSON_NODE_HOLDS_OBJECT(n) ? json_object_ref(json_node_get_object(n)) : NULL;
    if (n) json_node_unref(n);
    return o;
}

static const char *str(JsonObject *o, const char *k) {
    return o ? json_object_get_string_member_with_default(o, k, "") : "";
}

static gboolean is(JsonObject *o, const char *type) { return o && !strcmp(str(o, "type"), type); }

// NULL once the session is queued to start, else an error message (g_free it)
static char *greetd_login(const char *user, const char *password) {
    if (test_mode) { g_usleep(500000); return strcmp(password, "test") ? g_strdup("Wrong password") : NULL; }
    if (gfd < 0) {
        const char *path = g_getenv("GREETD_SOCK");
        struct sockaddr_un a = {.sun_family = AF_UNIX};
        if (!path) return g_strdup("GREETD_SOCK not set");
        snprintf(a.sun_path, sizeof a.sun_path, "%s", path);
        gfd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (gfd < 0 || connect(gfd, (struct sockaddr *)&a, sizeof a) < 0) {
            if (gfd >= 0) close(gfd);
            gfd = -1;
            return g_strdup("Cannot reach greetd");
        }
    }
    JsonObject *r = call("create_session", "username", user, NULL);
    gboolean sent = FALSE;
    char *err = NULL;
    while (is(r, "auth_message")) {
        const char *t = str(r, "auth_message_type");
        JsonObject *next;
        if (!strcmp(t, "secret") || !strcmp(t, "visible")) {
            if (sent) {   // a second prompt (expired password, OTP...) can't be answered here
                err = g_strstrip(g_strdup(str(r, "auth_message")));
                json_object_unref(r);
                r = NULL;
                break;
            }
            next = call("post_auth_message_response", "response", password, NULL);
            sent = TRUE;
        } else next = call("post_auth_message_response", NULL);   // info / error: acknowledged
        json_object_unref(r);
        r = next;
    }
    if (is(r, "success")) {
        json_object_unref(r);
        const char *cmd[] = {"swayminimal-session", NULL};
        const char *env[] = {"XDG_SESSION_TYPE=wayland", "XDG_SESSION_DESKTOP=sway", "XDG_CURRENT_DESKTOP=sway", NULL};
        r = call("start_session", "cmd[]", cmd, "env[]", env, NULL);
        if (is(r, "success")) { json_object_unref(r); return NULL; }
    }
    if (!err) {
        if (!r) err = g_strdup("greetd closed the connection");
        else if (!strcmp(str(r, "error_type"), "auth_error")) err = g_strdup("Wrong password");
        else err = g_strdup(*str(r, "description") ? str(r, "description") : "Login failed");
    }
    if (r) json_object_unref(r);
    JsonObject *c = call("cancel_session", NULL);
    if (c) json_object_unref(c);
    else if (gfd >= 0) { close(gfd); gfd = -1; }
    return err;
}

// ---------------------------------------------------------------- users
static void load_users(void) {
    GPtrArray *u = g_ptr_array_new(), *n = g_ptr_array_new();
    struct passwd *p;
    setpwent();
    while ((p = getpwent()))
        if (p->pw_uid >= 1000 && p->pw_uid < 60000 && !g_str_has_suffix(p->pw_shell, "nologin")
            && !g_str_has_suffix(p->pw_shell, "false")) {
            char *full = g_strdup(p->pw_gecos ? p->pw_gecos : ""), *comma = strchr(full, ',');
            if (comma) *comma = 0;
            g_ptr_array_add(u, g_strdup(p->pw_name));
            if (*full) g_ptr_array_add(n, full);
            else { g_free(full); g_ptr_array_add(n, g_strdup(p->pw_name)); }
        }
    endpwent();
    if (!u->len) { g_ptr_array_add(u, g_strdup("root")); g_ptr_array_add(n, g_strdup("root")); }
    n_users = u->len;
    g_ptr_array_add(u, NULL);
    g_ptr_array_add(n, NULL);
    users = (char **)g_ptr_array_free(u, FALSE);
    names = (char **)g_ptr_array_free(n, FALSE);

    char *last = NULL;
    if (g_file_get_contents(STATE, &last, NULL, NULL)) {
        g_strstrip(last);
        for (int i = 0; i < n_users; i++)
            if (!strcmp(users[i], last)) cur = i;
        g_free(last);
    }
}

static void step(int by) {
    cur = (cur + by + n_users) % n_users;
    ui_set_user(names[cur]);
    ui_state("Password…", FALSE, FALSE);
}

// ---------------------------------------------------------------- login (worker thread)
typedef struct { char *user, *password, *err; } Job;

static gboolean done(gpointer d) {
    Job *j = d;
    if (!j->err) {
        if (!test_mode) g_file_set_contents(STATE, j->user, -1, NULL);
        g_application_quit(g_application_get_default());   // greetd starts the session once we exit
    } else ui_state(j->err, TRUE, FALSE);
    g_free(j->user); g_free(j->err); g_free(j);
    return G_SOURCE_REMOVE;
}

static gpointer work(gpointer d) {
    Job *j = d;
    j->err = greetd_login(j->user, j->password);
    explicit_bzero(j->password, strlen(j->password));
    g_free(j->password);
    g_idle_add(done, j);
    return NULL;
}

static void submit(const char *password) {
    Job *j = g_new0(Job, 1);
    j->user = g_strdup(users[cur]);
    j->password = (char *)password;
    ui_state("Logging in…", FALSE, TRUE);
    g_thread_unref(g_thread_new("login", work, j));
}

static gboolean on_key(GtkEventControllerKey *c, guint key, guint code, GdkModifierType st, gpointer app) {
    (void)c; (void)code; (void)st;
    if (key != GDK_KEY_Escape) return FALSE;
    g_application_quit(app);
    return TRUE;
}

static void activate(GtkApplication *app, gpointer d) {
    (void)d;
    ui_css(test_mode ? "helpers/lock/lock.css" : SHARE "/lock.css");
    UI.submit = submit;
    UI.step = n_users > 1 ? step : NULL;
    ui_set_user(names[cur]);
    GtkWidget *win = gtk_application_window_new(app);
    LockUi *u = ui_new(GTK_WINDOW(win), n_users > 1);
    if (test_mode) {   // Esc quits the preview
        GtkEventController *keys = gtk_event_controller_key_new();
        g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), app);
        gtk_widget_add_controller(win, keys);
        gtk_window_set_default_size(GTK_WINDOW(win), 1280, 720);
    } else gtk_window_fullscreen(GTK_WINDOW(win));
    gtk_window_present(GTK_WINDOW(win));
    gtk_widget_grab_focus(u->entry);
    ui_tick(NULL);
    g_timeout_add_seconds(1, ui_tick, NULL);
}

int main(int argc, char **argv) {
    test_mode = argc > 1 && !strcmp(argv[1], "--test");
    load_users();
    GtkApplication *app = gtk_application_new("dev.swayminimal.Greeter", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int st = g_application_run(G_APPLICATION(app), 1, argv);
    g_object_unref(app);
    return st;
}

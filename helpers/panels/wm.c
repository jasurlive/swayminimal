// The only place that talks to the compositor: sway's IPC socket ($SWAYSOCK, i3-ipc framing + JSON).
// Requests are short synchronous round trips on a fresh connection (1 s timeout, no child process);
// events (workspace, window) arrive on one subscribed connection read from the main loop.
// Also the sway-side logic swayminimal adds: the usable monitor area for popups, dwindle tiling,
// Alt+Tab, workspace stepping, and parking the Settings window in the scratchpad.
// Needs only glib + json-glib, so `panels --rects` uses it without starting GTK.
#include <glib-unix.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SETTINGS_TITLE "swayminimal settings"

enum { IPC_COMMAND = 0, IPC_WORKSPACES = 1, IPC_SUBSCRIBE = 2, IPC_TREE = 4 };
#define IPC_EVENT_WORKSPACE 0x80000000u
#define IPC_EVENT_WINDOW 0x80000003u
#define IPC_MAGIC "i3-ipc"

static int wm_connect(void) {
    const char *path = getenv("SWAYSOCK");
    if (!path || strlen(path) >= sizeof(((struct sockaddr_un *)0)->sun_path)) return -1;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    strcpy(a.sun_path, path);
    struct timeval tv = {1, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) { close(fd); return -1; }
    return fd;
}

static gboolean wm_io(int fd, void *buf, size_t n, gboolean wr) {
    for (size_t done = 0; done < n;) {
        ssize_t r = wr ? write(fd, (char *)buf + done, n - done) : read(fd, (char *)buf + done, n - done);
        if (r <= 0) return FALSE;
        done += r;
    }
    return TRUE;
}

static gboolean wm_send(int fd, guint32 type, const char *payload) {
    guint32 len = payload ? strlen(payload) : 0;
    char head[14];
    memcpy(head, IPC_MAGIC, 6);
    memcpy(head + 6, &len, 4);
    memcpy(head + 10, &type, 4);
    return wm_io(fd, head, sizeof head, TRUE) && (!len || wm_io(fd, (char *)payload, len, TRUE));
}

static char *wm_recv(int fd, guint32 *type) {   // one message, NUL-terminated (NULL on error)
    char head[14];
    if (!wm_io(fd, head, sizeof head, FALSE) || memcmp(head, IPC_MAGIC, 6)) return NULL;
    guint32 len;
    memcpy(&len, head + 6, 4);
    memcpy(type, head + 10, 4);
    char *body = g_malloc(len + 1);
    if (!wm_io(fd, body, len, FALSE)) { g_free(body); return NULL; }
    body[len] = 0;
    return body;
}

static JsonNode *wm_request(guint32 type, const char *payload) {
    int fd = wm_connect();
    if (fd < 0) return NULL;
    guint32 rt;
    char *out = wm_send(fd, type, payload) ? wm_recv(fd, &rt) : NULL;
    close(fd);
    JsonNode *n = out ? json_from_string(out, NULL) : NULL;
    g_free(out);
    return n;
}

// run sway commands; FALSE and sway's message in *err when one of them fails
static gboolean wm_command_err(const char *cmd, char **err) {
    JsonNode *n = wm_request(IPC_COMMAND, cmd);
    gboolean ok = n && JSON_NODE_HOLDS_ARRAY(n);
    if (!n && err) *err = g_strdup("sway is not reachable ($SWAYSOCK)");
    for (guint i = 0; ok && i < json_array_get_length(json_node_get_array(n)); i++) {
        JsonObject *r = json_array_get_object_element(json_node_get_array(n), i);
        if (json_object_get_boolean_member_with_default(r, "success", FALSE)) continue;
        ok = FALSE;
        if (err) *err = g_strdup(json_object_get_string_member_with_default(r, "error", "unknown error"));
    }
    if (n) json_node_unref(n);
    return ok;
}

static void wm_command(const char *fmt, ...) G_GNUC_PRINTF(1, 2);
static void wm_command(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char *c = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    wm_command_err(c, NULL);
    g_free(c);
}

// ---------------------------------------------------------------- tree helpers
static JsonArray *wm_children(JsonObject *o, const char *member) {
    return json_object_has_member(o, member) ? json_object_get_array_member(o, member) : NULL;
}

// a window (view) has a pid; containers and workspaces don't
static gboolean wm_is_window(JsonObject *o) {
    return json_object_get_int_member_with_default(o, "pid", 0) > 0;
}

// depth-first over tiled then floating children; the callback returns TRUE to stop
typedef gboolean (*WmVisit)(JsonObject *node, JsonObject *parent, gpointer d);
static gboolean wm_walk(JsonObject *o, JsonObject *parent, WmVisit f, gpointer d) {
    if (f(o, parent, d)) return TRUE;
    static const char *kids[] = {"nodes", "floating_nodes"};
    for (int k = 0; k < 2; k++) {
        JsonArray *a = wm_children(o, kids[k]);
        for (guint i = 0; a && i < json_array_get_length(a); i++)
            if (wm_walk(json_array_get_object_element(a, i), o, f, d)) return TRUE;
    }
    return FALSE;
}

static gint64 wm_id(JsonObject *o) { return json_object_get_int_member_with_default(o, "id", 0); }
static const char *wm_str(JsonObject *o, const char *m) { return json_object_get_string_member_with_default(o, m, ""); }
static gint64 wm_rect(JsonObject *o, const char *m) {
    JsonObject *r = json_object_has_member(o, "rect") ? json_object_get_object_member(o, "rect") : NULL;
    return r ? json_object_get_int_member_with_default(r, m, 0) : 0;
}

// the focused workspace: number, name and output (from get_workspaces)
static gboolean wm_focused_ws(gint64 *num, char **name, char **output) {
    JsonNode *n = wm_request(IPC_WORKSPACES, NULL);
    gboolean found = FALSE;
    for (guint i = 0; n && JSON_NODE_HOLDS_ARRAY(n) && i < json_array_get_length(json_node_get_array(n)); i++) {
        JsonObject *w = json_array_get_object_element(json_node_get_array(n), i);
        if (!json_object_get_boolean_member_with_default(w, "focused", FALSE)) continue;
        if (num) *num = json_object_get_int_member_with_default(w, "num", -1);
        if (name) *name = g_strdup(wm_str(w, "name"));
        if (output) *output = g_strdup(wm_str(w, "output"));
        found = TRUE;
        break;
    }
    if (n) json_node_unref(n);
    return found;
}

// ---------------------------------------------------------------- room for popups
// The usable area of an output (connector name, NULL = the focused one): sway gives each workspace the
// output's rectangle minus every exclusive zone (the bar), in logical px. FALSE when sway can't be asked.
static gboolean wm_area(const char *connector, int *w, int *h) {
    JsonNode *n = wm_request(IPC_WORKSPACES, NULL);
    gboolean found = FALSE;
    for (guint i = 0; n && JSON_NODE_HOLDS_ARRAY(n) && i < json_array_get_length(json_node_get_array(n)); i++) {
        JsonObject *ws = json_array_get_object_element(json_node_get_array(n), i);
        if (connector ? strcmp(wm_str(ws, "output"), connector) || !json_object_get_boolean_member_with_default(ws, "visible", FALSE)
                      : !json_object_get_boolean_member_with_default(ws, "focused", FALSE)) continue;
        *w = (int)wm_rect(ws, "width");
        *h = (int)wm_rect(ws, "height");
        found = TRUE;
        break;
    }
    if (n) json_node_unref(n);
    return found;
}

// ---------------------------------------------------------------- workspaces
typedef struct { const char *output; GArray *used, *busy, *mine; gint64 current_windows, cur; } WsScan;

static gboolean ws_count(JsonObject *o, JsonObject *p, gpointer d) { (void)p; if (wm_is_window(o)) (*(int *)d)++; return FALSE; }

// every numbered workspace (used), those with windows (busy) and those with windows on `output` (mine)
static void wm_scan(WsScan *s) {
    s->used = g_array_new(FALSE, FALSE, sizeof(gint64));
    s->busy = g_array_new(FALSE, FALSE, sizeof(gint64));
    s->mine = g_array_new(FALSE, FALSE, sizeof(gint64));
    JsonNode *n = wm_request(IPC_TREE, NULL);
    JsonArray *outs = n && JSON_NODE_HOLDS_OBJECT(n) ? wm_children(json_node_get_object(n), "nodes") : NULL;
    for (guint i = 0; outs && i < json_array_get_length(outs); i++) {
        JsonObject *out = json_array_get_object_element(outs, i);
        JsonArray *wss = wm_children(out, "nodes");
        for (guint j = 0; wss && j < json_array_get_length(wss); j++) {
            JsonObject *ws = json_array_get_object_element(wss, j);
            gint64 num = json_object_get_int_member_with_default(ws, "num", -1);
            if (num < 1) continue;   // the scratchpad, named workspaces
            int windows = 0;
            wm_walk(ws, NULL, ws_count, &windows);
            g_array_append_val(s->used, num);
            if (num == s->cur) s->current_windows = windows;
            if (!windows) continue;
            g_array_append_val(s->busy, num);
            if (s->output && !strcmp(wm_str(out, "name"), s->output)) g_array_append_val(s->mine, num);
        }
    }
    if (n) json_node_unref(n);
}

static gboolean ws_in(GArray *a, gint64 v) {
    for (guint i = 0; i < a->len; i++)
        if (g_array_index(a, gint64, i) == v) return TRUE;
    return FALSE;
}

static gint64 ws_min_above(GArray *a, gint64 floor) {   // smallest value > floor, or -1
    gint64 best = -1;
    for (guint i = 0; i < a->len; i++) {
        gint64 v = g_array_index(a, gint64, i);
        if (v > floor && (best < 0 || v < best)) best = v;
    }
    return best;
}

static void ws_free(WsScan *s) {
    g_array_free(s->used, TRUE);
    g_array_free(s->busy, TRUE);
    g_array_free(s->mine, TRUE);
}

// Super+Tab: the next workspace with windows on this monitor; past the last one: back to the first when this
// one is empty, else the next free number. Repeats within 250 ms are dropped (a held key).
static void wm_next_on_output(void) {
    static gint64 last;
    gint64 now = g_get_monotonic_time();
    if (now - last < 250000) return;
    last = now;
    WsScan s = {0};
    char *output = NULL;
    if (!wm_focused_ws(&s.cur, NULL, &output)) return;
    s.output = output;
    wm_scan(&s);
    gint64 t = ws_min_above(s.mine, s.cur);
    if (t < 0 && !s.current_windows && s.mine->len) t = ws_min_above(s.mine, 0);
    if (t < 0) for (t = MAX(s.cur, 0) + 1; ws_in(s.used, t); t++) {}
    wm_command("workspace number %" G_GINT64_FORMAT, t);
    ws_free(&s);
    g_free(output);
}

// "+1" / "-1": the neighbouring number (created if empty); "empty": the lowest number not in use;
// "next-on-output": Super+Tab above. move: take the focused window along.
static void wm_workspace(const char *how, gboolean move) {
    if (!strcmp(how, "next-on-output")) { wm_next_on_output(); return; }
    WsScan s = {0};
    if (!wm_focused_ws(&s.cur, NULL, NULL)) return;
    gint64 t;
    if (!strcmp(how, "empty")) {
        wm_scan(&s);
        for (t = 1; ws_in(s.busy, t); t++) {}
        ws_free(&s);
        if (t == s.cur) return;
    } else {
        t = MAX(1, MAX(s.cur, 1) + (how[0] == '-' ? -1 : 1));
        if (t == s.cur) return;
    }
    if (move) wm_command("move container to workspace number %" G_GINT64_FORMAT ", workspace number %" G_GINT64_FORMAT, t, t);
    else wm_command("workspace number %" G_GINT64_FORMAT, t);
}

// ---------------------------------------------------------------- Alt+Tab, dwindle
typedef struct { GArray *ids; gint64 focused; JsonObject *ws; } Cycle;

static gboolean find_focused_ws(JsonObject *o, JsonObject *p, gpointer d) {
    (void)p;
    Cycle *c = d;
    if (!strcmp(wm_str(o, "type"), "workspace")) c->ws = o;
    if (json_object_get_boolean_member_with_default(o, "focused", FALSE)) return TRUE;
    return FALSE;
}

static gboolean collect_windows(JsonObject *o, JsonObject *p, gpointer d) {
    (void)p;
    Cycle *c = d;
    if (!wm_is_window(o)) return FALSE;
    gint64 id = wm_id(o);
    if (json_object_get_boolean_member_with_default(o, "focused", FALSE)) c->focused = c->ids->len;
    g_array_append_val(c->ids, id);
    return FALSE;
}

// every window of the focused workspace (tiled, then floating) in turn
static void wm_cycle(void) {
    JsonNode *n = wm_request(IPC_TREE, NULL);
    if (!n || !JSON_NODE_HOLDS_OBJECT(n)) { if (n) json_node_unref(n); return; }
    Cycle c = {.ids = g_array_new(FALSE, FALSE, sizeof(gint64)), .focused = -1};
    if (wm_walk(json_node_get_object(n), NULL, find_focused_ws, &c) && c.ws) {
        wm_walk(c.ws, NULL, collect_windows, &c);
        if (c.ids->len > 1)
            wm_command("[con_id=%" G_GINT64_FORMAT "] focus", g_array_index(c.ids, gint64, (c.focused + 1) % c.ids->len));
    }
    g_array_free(c.ids, TRUE);
    json_node_unref(n);
}

typedef struct { JsonObject *node, *parent; } Found;
static gboolean find_focused(JsonObject *o, JsonObject *p, gpointer d) {
    if (!json_object_get_boolean_member_with_default(o, "focused", FALSE)) return FALSE;
    ((Found *)d)->node = o;
    ((Found *)d)->parent = p;
    return TRUE;
}

// dwindle: the next window splits the focused tiled one along its longer side (not in tabs or stacks)
static void wm_dwindle(void) {
    JsonNode *n = wm_request(IPC_TREE, NULL);
    Found f = {0};
    if (n && JSON_NODE_HOLDS_OBJECT(n) && wm_walk(json_node_get_object(n), NULL, find_focused, &f) && f.parent &&
        wm_is_window(f.node) && !strcmp(wm_str(f.node, "type"), "con") &&
        !json_object_get_int_member_with_default(f.node, "fullscreen_mode", 0)) {
        const char *pl = wm_str(f.parent, "layout");
        if (strcmp(pl, "tabbed") && strcmp(pl, "stacked"))
            wm_command("split %s", wm_rect(f.node, "width") > wm_rect(f.node, "height") ? "h" : "v");
    }
    if (n) json_node_unref(n);
}

// ---------------------------------------------------------------- screenshot targets
// `panels --rects`: the visible windows as slurp boxes ("x,y wxh"), no jq needed
static gboolean print_rect(JsonObject *o, JsonObject *p, gpointer d) {
    (void)p; (void)d;
    if (!wm_is_window(o) || !json_object_get_boolean_member_with_default(o, "visible", FALSE)) return FALSE;
    JsonObject *wr = json_object_has_member(o, "window_rect") ? json_object_get_object_member(o, "window_rect") : NULL;
    gint64 x = wm_rect(o, "x"), y = wm_rect(o, "y"), w = wm_rect(o, "width"), h = wm_rect(o, "height");
    if (wr) {   // the window itself, without border and title
        x += json_object_get_int_member_with_default(wr, "x", 0);
        y += json_object_get_int_member_with_default(wr, "y", 0);
        w = json_object_get_int_member_with_default(wr, "width", w);
        h = json_object_get_int_member_with_default(wr, "height", h);
    }
    printf("%" G_GINT64_FORMAT ",%" G_GINT64_FORMAT " %" G_GINT64_FORMAT "x%" G_GINT64_FORMAT "\n", x, y, w, h);
    return FALSE;
}

// `panels --output`: the focused output's name (scripts/screenshot.sh active)
static int wm_print_output(void) {
    char *o = NULL;
    if (!wm_focused_ws(NULL, NULL, &o)) { fprintf(stderr, "sway is not reachable ($SWAYSOCK)\n"); return 1; }
    printf("%s\n", o);
    g_free(o);
    return 0;
}

static int wm_print_rects(void) {
    JsonNode *n = wm_request(IPC_TREE, NULL);
    if (!n || !JSON_NODE_HOLDS_OBJECT(n)) { fprintf(stderr, "sway is not reachable ($SWAYSOCK)\n"); return 1; }
    wm_walk(json_node_get_object(n), NULL, print_rect, NULL);
    json_node_unref(n);
    return 0;
}

// ---------------------------------------------------------------- holes in the click catcher
// While Settings shows, a click outside it closes it: every visible floating window (Settings, its dialogs,
// file pickers) is left clickable. Rectangles in layout coordinates (x, y, width, height).
static gboolean collect_floating(JsonObject *o, JsonObject *p, gpointer d) {
    (void)p;
    if (!wm_is_window(o) || strcmp(wm_str(o, "type"), "floating_con") ||
        !json_object_get_boolean_member_with_default(o, "visible", FALSE)) return FALSE;
    int r[4] = {(int)wm_rect(o, "x"), (int)wm_rect(o, "y"), (int)wm_rect(o, "width"), (int)wm_rect(o, "height")};
    g_array_append_vals(d, r, 4);
    return FALSE;
}

static GArray *wm_floating_rects(void) {   // ints, 4 per window
    GArray *a = g_array_new(FALSE, FALSE, sizeof(int));
    JsonNode *n = wm_request(IPC_TREE, NULL);
    if (n && JSON_NODE_HOLDS_OBJECT(n)) wm_walk(json_node_get_object(n), NULL, collect_floating, a);
    if (n) json_node_unref(n);
    return a;
}

// where an output's usable area (what a layer surface with exclusive zone 0 covers) starts
static gboolean wm_area_origin(const char *connector, int *x, int *y) {
    JsonNode *n = wm_request(IPC_WORKSPACES, NULL);
    gboolean found = FALSE;
    for (guint i = 0; n && JSON_NODE_HOLDS_ARRAY(n) && i < json_array_get_length(json_node_get_array(n)) && !found; i++) {
        JsonObject *ws = json_array_get_object_element(json_node_get_array(n), i);
        if (strcmp(wm_str(ws, "output"), connector) || !json_object_get_boolean_member_with_default(ws, "visible", FALSE)) continue;
        *x = (int)wm_rect(ws, "x");
        *y = (int)wm_rect(ws, "y");
        found = TRUE;
    }
    if (n) json_node_unref(n);
    return found;
}

// ---------------------------------------------------------------- our own window (Settings)
typedef struct { gint64 id; gboolean scratch, here; char *ws; } Own;

static gboolean find_own(JsonObject *o, JsonObject *p, gpointer d) {
    (void)p;
    Own *w = d;
    const char *type = wm_str(o, "type");
    if (!strcmp(type, "workspace")) { g_free(w->ws); w->ws = g_strdup(wm_str(o, "name")); }
    if (json_object_get_int_member_with_default(o, "pid", 0) != getpid() || strcmp(wm_str(o, "name"), SETTINGS_TITLE)) return FALSE;
    w->id = wm_id(o);
    w->scratch = !strcmp(w->ws ? w->ws : "", "__i3_scratch");
    return TRUE;
}

// the Settings window and where it is; FALSE while unmapped
static gboolean wm_own_window(Own *w) {
    *w = (Own){0};
    JsonNode *n = wm_request(IPC_TREE, NULL);
    gboolean found = n && JSON_NODE_HOLDS_OBJECT(n) && wm_walk(json_node_get_object(n), NULL, find_own, w);
    if (n) json_node_unref(n);
    if (found && !w->scratch) {
        char *cur = NULL;
        wm_focused_ws(NULL, &cur, NULL);
        w->here = !g_strcmp0(cur, w->ws);
        g_free(cur);
    }
    return found;
}

// floating, centred, min(1280, 92 %) × min(860, 90 %) of the usable area
static void wm_place(gint64 id) {
    int aw = 0, ah = 0;
    if (!wm_area(NULL, &aw, &ah)) return;
    wm_command("[con_id=%" G_GINT64_FORMAT "] floating enable, resize set %d %d, move position center", id,
               MIN(1280, (int)(aw * 0.92)), MIN(860, (int)(ah * 0.9)));
}

// bring it to the focused workspace (from the scratchpad or another workspace) and focus it
static void wm_own_show(void) {
    Own w;
    if (!wm_own_window(&w)) return;   // first map: wm_event places it
    if (w.scratch) wm_command("[con_id=%" G_GINT64_FORMAT "] scratchpad show", w.id);
    else if (!w.here) {
        char *cur = NULL;
        if (wm_focused_ws(NULL, &cur, NULL))
            wm_command("[con_id=%" G_GINT64_FORMAT "] move container to workspace \"%s\"", w.id, cur);
        g_free(cur);
    }
    wm_place(w.id);
    wm_command("[con_id=%" G_GINT64_FORMAT "] focus", w.id);
    g_free(w.ws);
}

static gboolean wm_own_park(void) {   // to the scratchpad: hidden but mapped (next show is instant)
    Own w;
    if (!wm_own_window(&w)) return FALSE;
    if (!w.scratch) wm_command("[con_id=%" G_GINT64_FORMAT "] move scratchpad", w.id);
    g_free(w.ws);
    return TRUE;
}

static gboolean wm_own_here(void) {   // visible on the workspace you look at
    Own w;
    gboolean here = wm_own_window(&w) && w.here;
    g_free(w.ws);
    return here;
}

// ---------------------------------------------------------------- events
// workspace focus (also on a monitor focus change) and new windows: on_change closes popups that sit on top;
// window focus: dwindle. Reconnects while sway still runs.
static void (*wm_on_change)(void);
static int wm_ev_fd = -1;

static void wm_watch(void (*on_change)(void));
static gboolean wm_rewatch(gpointer d) { (void)d; wm_watch(wm_on_change); return G_SOURCE_REMOVE; }

static gboolean wm_event(gint fd, GIOCondition cond, gpointer d) {
    (void)d;
    guint32 type = 0;
    char *body = cond & G_IO_IN ? wm_recv(fd, &type) : NULL;
    if (!body) {
        close(fd);
        wm_ev_fd = -1;
        wm_watch(wm_on_change);
        return G_SOURCE_REMOVE;
    }
    JsonNode *n = json_from_string(body, NULL);
    JsonObject *o = n && JSON_NODE_HOLDS_OBJECT(n) ? json_node_get_object(n) : NULL;
    const char *change = o ? wm_str(o, "change") : "";
    JsonObject *con = o && json_object_has_member(o, "container") ? json_object_get_object_member(o, "container") : NULL;
    if (type == IPC_EVENT_WORKSPACE && !strcmp(change, "focus") && wm_on_change) wm_on_change();
    if (type == IPC_EVENT_WINDOW && !strcmp(change, "new")) {
        if (con && json_object_get_int_member_with_default(con, "pid", 0) == getpid()) {
            if (!strcmp(wm_str(con, "name"), SETTINGS_TITLE)) wm_place(wm_id(con));
        } else if (wm_on_change) wm_on_change();
    }
    if (type == IPC_EVENT_WINDOW && !strcmp(change, "focus")) wm_dwindle();
    if (n) json_node_unref(n);
    g_free(body);
    return G_SOURCE_CONTINUE;
}

static void wm_watch(void (*on_change)(void)) {
    wm_on_change = on_change;
    if (wm_ev_fd >= 0 || !getenv("SWAYSOCK")) return;
    int fd = wm_connect();
    guint32 t;
    char *ack = fd >= 0 && wm_send(fd, IPC_SUBSCRIBE, "[\"workspace\",\"window\"]") ? wm_recv(fd, &t) : NULL;
    if (!ack) {   // sway restarting: try again while its socket is there
        if (fd >= 0) close(fd);
        if (g_file_test(getenv("SWAYSOCK"), G_FILE_TEST_EXISTS)) g_timeout_add_seconds(1, wm_rewatch, NULL);
        return;
    }
    g_free(ack);
    struct timeval none = {0, 0};   // events come whenever: block (the main loop only reads when there is data)
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &none, sizeof none);
    wm_ev_fd = fd;
    g_unix_fd_add(fd, G_IO_IN | G_IO_HUP | G_IO_ERR, wm_event, NULL);
}

// swayminimal-msg wm ARG: cycle | workspace:+1|-1|empty|next-on-output | move:+1|-1
static void wm_action(const char *a) {
    if (!strcmp(a, "cycle")) wm_cycle();
    else if (g_str_has_prefix(a, "workspace:")) wm_workspace(a + 10, FALSE);
    else if (g_str_has_prefix(a, "move:")) wm_workspace(a + 5, TRUE);
}

// ~/.config/sway/keybinds read and edited line by line, keeping its style (Settings → Keybinds).
// The file: `set $name value` variables, `# N. Section` comments, and one `bindsym [--flags] COMBO COMMAND`
// per shortcut with its description in the comment line right above it. `floating_modifier` gives the two
// mouse shortcuts (shown, not editable here). Combos are shown and typed as "SUPER + SHIFT + R".

typedef struct {
    int line;
    char *combo, *flags, *command, *description, *action, *section;
    gboolean readonly;                         // floating_modifier: edit the file itself
} Keybind;

typedef struct {
    char *path;
    GPtrArray *lines;                          // char*
    GHashTable *vars;                          // $name -> value
    GPtrArray *binds;                          // Keybind
    GHashTable *norm_count;                    // normalised combo -> how many editable binds use it
} KeybindFile;

static const char *MOD_ORDER[] = {"SUPER", "CTRL", "ALT", "SHIFT"};
static const char *SWAY_MOD[] = {"Mod4", "Ctrl", "Alt", "Shift"};
#define KB_REMOVED "# [removed in swayminimal settings] "
#define KB_CUSTOM "# Custom shortcuts (added in swayminimal settings)"

static void keybind_free(gpointer p) {
    Keybind *b = p;
    g_free(b->combo); g_free(b->flags); g_free(b->command); g_free(b->description); g_free(b->action); g_free(b->section);
    g_free(b);
}

// ---------------------------------------------------------------- combos: "SUPER + SHIFT + R"
static int mod_index(const char *name) {   // any spelling, sway's or ours
    static const char *alias[][2] = {{"SUPER", "SUPER"}, {"MOD4", "SUPER"}, {"CTRL", "CTRL"}, {"CONTROL", "CTRL"},
                                     {"ALT", "ALT"}, {"MOD1", "ALT"}, {"SHIFT", "SHIFT"}};
    char *up = g_ascii_strup(name, -1);
    int r = -1;
    for (size_t i = 0; i < G_N_ELEMENTS(alias) && r < 0; i++)
        if (!strcmp(alias[i][0], up))
            for (int m = 0; m < 4; m++) if (!strcmp(MOD_ORDER[m], alias[i][1])) r = m;
    g_free(up);
    return r;
}

// modifiers (bit i = MOD_ORDER[i]) and the key as typed; parts split on "+", sway variables expanded
static void split_combo_vars(const char *combo, GHashTable *vars, int *mods, char **key) {
    *mods = 0;
    *key = g_strdup("");
    char **parts = g_strsplit(combo ? combo : "", "+", -1);
    for (char **p = parts; *p; p++) {
        char *t = g_strstrip(*p);
        const char *v = *t == '$' && vars ? g_hash_table_lookup(vars, t) : NULL;
        if (v) t = (char *)v;
        if (!*t) continue;
        int m = mod_index(t);
        if (m >= 0) *mods |= 1 << m;
        else { g_free(*key); *key = g_strdup(t); }
    }
    g_strfreev(parts);
}
static void split_combo(const char *combo, int *mods, char **key) { split_combo_vars(combo, NULL, mods, key); }

static char *join_combo(int mods, const char *key) {
    GString *s = g_string_new(NULL);
    for (int i = 0; i < 4; i++)
        if (mods & (1 << i)) g_string_append_printf(s, "%s%s", s->len ? " + " : "", MOD_ORDER[i]);
    g_string_append_printf(s, "%s%s", s->len ? " + " : "", key);
    return g_string_free(s, FALSE);
}

static char *norm_combo(const char *combo) {   // for comparing: key uppercase too
    int mods;
    char *key;
    split_combo(combo, &mods, &key);
    char *up = g_ascii_strup(key, -1), *r = join_combo(mods, up);
    g_free(up); g_free(key);
    return r;
}

// modifiers uppercase in a fixed order, a one-letter key uppercase, other key names as typed (xkb names)
static char *canon_combo(const char *combo) {
    int mods;
    char *key;
    split_combo(combo, &mods, &key);
    if (strlen(key) == 1) { char *u = g_ascii_strup(key, -1); g_free(key); key = u; }
    char *r = join_combo(mods, key);
    g_free(key);
    return r;
}

// "SUPER + SHIFT + R" -> "$mod+Shift+r" (the file's $mod when it is Super)
static char *sway_combo(KeybindFile *kf, const char *combo) {
    int mods;
    char *key;
    split_combo(combo, &mods, &key);
    gboolean mod_var = !g_strcmp0(g_hash_table_lookup(kf->vars, "$mod"), "Mod4");
    GString *s = g_string_new(NULL);
    for (int i = 0; i < 4; i++)
        if (mods & (1 << i)) g_string_append_printf(s, "%s+", i == 0 && mod_var ? "$mod" : SWAY_MOD[i]);
    if (strlen(key) == 1) { char *l = g_ascii_strdown(key, -1); g_string_append(s, l); g_free(l); }
    else g_string_append(s, key);
    g_free(key);
    return g_string_free(s, FALSE);
}

// keycap labels: "Super", "Shift", "Enter"
static char **pretty_parts(const char *combo) {
    static const char *names[][2] = {
        {"SPACE", "Space"}, {"TAB", "Tab"}, {"RETURN", "Enter"}, {"ESCAPE", "Esc"}, {"PRINT", "Print"},
        {"LEFT", "←"}, {"RIGHT", "→"}, {"UP", "↑"}, {"DOWN", "↓"}, {"BUTTON5", "Scroll ↓"}, {"BUTTON4", "Scroll ↑"},
        {"BUTTON1", "Left drag"}, {"BUTTON3", "Right drag"}, {"BUTTON2", "Middle click"},
        {"XF86AUDIOPLAY", "Play"}, {"XF86AUDIONEXT", "Next"}, {"XF86AUDIOPREV", "Previous"},
        {"XF86AUDIORAISEVOLUME", "Volume +"}, {"XF86AUDIOLOWERVOLUME", "Volume −"}, {"XF86AUDIOMUTE", "Mute"},
        {"XF86MONBRIGHTNESSUP", "Brightness +"}, {"XF86MONBRIGHTNESSDOWN", "Brightness −"}};
    static const char *mod_title[] = {"Super", "Ctrl", "Alt", "Shift"};
    int mods;
    char *key;
    split_combo(combo, &mods, &key);
    GPtrArray *out = g_ptr_array_new();
    for (int i = 0; i < 4; i++) if (mods & (1 << i)) g_ptr_array_add(out, g_strdup(mod_title[i]));
    if (*key) {
        char *up = g_ascii_strup(key, -1), *label = NULL;
        for (size_t i = 0; i < G_N_ELEMENTS(names) && !label; i++)
            if (!strcmp(names[i][0], up)) label = g_strdup(names[i][1]);
        g_ptr_array_add(out, label ? label : strlen(key) > 1 ? g_strdup(key) : g_strdup(up));
        g_free(up);
    }
    g_free(key);
    g_ptr_array_add(out, NULL);
    return (char **)g_ptr_array_free(out, FALSE);
}

// ---------------------------------------------------------------- reading
static GRegex *BIND_RE, *SET_RE, *SECTION_RE, *FLOATMOD_RE;

static void kb_regexes(void) {
    if (BIND_RE) return;
    BIND_RE = g_regex_new("^\\s*bindsym\\s+((?:--[\\w-]+\\s+)*)(\\S+)\\s+(.+?)\\s*$", 0, 0, NULL);
    SET_RE = g_regex_new("^\\s*set\\s+(\\$\\w+)\\s+(.+?)\\s*$", 0, 0, NULL);
    SECTION_RE = g_regex_new("^#\\s*(?:\\d+\\.\\s*(.+?)|(Custom shortcuts).*?)\\s*$", 0, 0, NULL);
    FLOATMOD_RE = g_regex_new("^\\s*floating_modifier\\s+(\\S+)", 0, 0, NULL);
}

static char *replace_all(const char *s, const char *a, const char *b) {
    char **v = g_strsplit(s, a, -1), *r = g_strjoinv(b, v);
    g_strfreev(v);
    return r;
}

static char *expand_vars(KeybindFile *kf, const char *s) {   // $name -> its `set` value
    static GRegex *var_re;
    if (!var_re) var_re = g_regex_new("\\$\\w+", 0, 0, NULL);
    GString *o = g_string_new(NULL);
    GMatchInfo *m;
    int at = 0;
    g_regex_match(var_re, s, 0, &m);
    for (; g_match_info_matches(m); g_match_info_next(m, NULL)) {
        int st, en;
        g_match_info_fetch_pos(m, 0, &st, &en);
        char *name = g_strndup(s + st, en - st);
        const char *v = g_hash_table_lookup(kf->vars, name);
        g_string_append_len(o, s + at, st - at);
        g_string_append(o, v ? v : name);
        g_free(name);
        at = en;
    }
    g_match_info_free(m);
    g_string_append(o, s + at);
    return g_string_free(o, FALSE);
}

// "exec $msg launcher" -> "Shell: launcher", "exec firefox" -> "Run: firefox", else the sway command
static char *kb_summarize(KeybindFile *kf, const char *command) {
    char *res;
    if (g_str_has_prefix(command, "exec $msg ")) res = g_strdup_printf("Shell: %s", command + strlen("exec $msg "));
    else if (g_str_has_prefix(command, "exec ")) {
        char *e = expand_vars(kf, command + 5), *c = replace_all(e, g_get_home_dir(), "~");
        res = g_strdup_printf("Run: %s", c);
        g_free(e); g_free(c);
    } else res = g_strdup(command);
    if (g_utf8_strlen(res, -1) > 90) { char *c = g_utf8_substring(res, 0, 90); g_free(res); res = c; }
    return res;
}

static void kb_index(KeybindFile *kf) {
    g_hash_table_remove_all(kf->norm_count);
    for (guint i = 0; i < kf->binds->len; i++) {
        Keybind *b = g_ptr_array_index(kf->binds, i);
        if (b->readonly) continue;
        char *n = norm_combo(b->combo);
        g_hash_table_insert(kf->norm_count, n, GINT_TO_POINTER(GPOINTER_TO_INT(g_hash_table_lookup(kf->norm_count, n)) + 1));
    }
}

static Keybind *kb_new(KeybindFile *kf, int line, const char *section, int mods, const char *key, const char *desc) {
    Keybind *b = g_new0(Keybind, 1);
    b->line = line;
    b->combo = join_combo(mods, key);
    b->section = g_strdup(section);
    b->description = g_strdup(desc ? desc : "");
    g_ptr_array_add(kf->binds, b);
    return b;
}

static gboolean kb_reload(KeybindFile *kf, GError **err) {
    kb_regexes();
    char *text = NULL;
    if (!g_file_get_contents(kf->path, &text, NULL, err)) return FALSE;
    g_ptr_array_set_size(kf->lines, 0);
    char **v = g_strsplit(text, "\n", -1);
    for (char **l = v; *l; l++) g_ptr_array_add(kf->lines, g_strdup(*l));
    g_strfreev(v);
    g_free(text);
    g_hash_table_remove_all(kf->vars);
    g_ptr_array_set_size(kf->binds, 0);
    char *section = g_strdup("Other");
    const char *desc = NULL;   // the comment line just above
    for (guint i = 0; i < kf->lines->len; i++) {
        const char *raw = g_ptr_array_index(kf->lines, i), *t = raw;
        while (g_ascii_isspace(*t)) t++;
        GMatchInfo *m;
        const char *above = desc;
        desc = NULL;
        if (g_regex_match(SECTION_RE, t, 0, &m)) {
            g_free(section);
            char *a = g_match_info_fetch(m, 1), *b = g_match_info_fetch(m, 2);
            section = *a ? a : b;
            g_free(*a ? b : a);
        } else if (*t == '#') {
            if (!g_str_has_prefix(t, KB_REMOVED)) desc = g_strstrip(g_strdup(t + 1));
        } else if (g_regex_match(SET_RE, t, 0, &m)) {
            char *n = g_match_info_fetch(m, 1), *val = g_match_info_fetch(m, 2);
            g_hash_table_insert(kf->vars, n, val);
        } else if (g_regex_match(FLOATMOD_RE, t, 0, &m)) {   // drag with the modifier: move, right drag: resize
            char *mod = g_match_info_fetch(m, 1);
            int mods;
            char *key;
            split_combo_vars(mod, kf->vars, &mods, &key);
            Keybind *a = kb_new(kf, i, section, mods, "button1", "Drag window");
            Keybind *b = kb_new(kf, i, section, mods, "button3", "Resize window");
            a->readonly = b->readonly = TRUE;
            a->action = g_strdup("move (floating_modifier)");
            b->action = g_strdup("resize (floating_modifier)");
            g_free(mod); g_free(key);
        } else if (g_regex_match(BIND_RE, t, 0, &m)) {
            char *flags = g_match_info_fetch(m, 1), *combo = g_match_info_fetch(m, 2), *cmd = g_match_info_fetch(m, 3);
            int mods;
            char *key;
            split_combo_vars(combo, kf->vars, &mods, &key);
            Keybind *b = kb_new(kf, i, section, mods, key, above);
            b->flags = g_strstrip(flags);
            b->command = cmd;
            b->action = kb_summarize(kf, cmd);
            g_free(combo); g_free(key);
        }
        g_match_info_free(m);
        if (above != desc) g_free((char *)above);
    }
    g_free((char *)desc);
    g_free(section);
    kb_index(kf);
    return TRUE;
}

static char *kb_path(void) { return g_build_filename(g_get_home_dir(), ".config", "sway", "keybinds", NULL); }

static KeybindFile *kb_open(GError **err) {
    KeybindFile *kf = g_new0(KeybindFile, 1);
    kf->path = kb_path();
    kf->lines = g_ptr_array_new_with_free_func(g_free);
    kf->vars = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    kf->binds = g_ptr_array_new_with_free_func(keybind_free);
    kf->norm_count = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    if (!kb_reload(kf, err)) {
        g_ptr_array_unref(kf->lines); g_hash_table_unref(kf->vars);
        g_ptr_array_unref(kf->binds); g_hash_table_unref(kf->norm_count); g_free(kf->path); g_free(kf);
        return NULL;
    }
    return kf;
}

static gboolean kb_has_conflict(KeybindFile *kf, Keybind *b) {
    if (b->readonly) return FALSE;
    char *n = norm_combo(b->combo);
    int c = GPOINTER_TO_INT(g_hash_table_lookup(kf->norm_count, n));
    g_free(n);
    return c > 1;
}

// editable binds using combo (but not exclude): "desc, desc" or NULL
static char *kb_conflicts(KeybindFile *kf, const char *combo, Keybind *exclude) {
    char *n = norm_combo(combo);
    GString *s = g_string_new(NULL);
    for (guint i = 0; i < kf->binds->len; i++) {
        Keybind *b = g_ptr_array_index(kf->binds, i);
        if (b == exclude || b->readonly) continue;
        char *bn = norm_combo(b->combo);
        if (!strcmp(bn, n)) g_string_append_printf(s, "%s%s", s->len ? ", " : "", *b->description ? b->description : b->action);
        g_free(bn);
    }
    g_free(n);
    return s->len ? g_string_free(s, FALSE) : (g_string_free(s, TRUE), NULL);
}

// ---------------------------------------------------------------- editing (then kb_save)
static void kb_set_line(KeybindFile *kf, int i, char *text) {   // takes text
    g_free(g_ptr_array_index(kf->lines, i));
    g_ptr_array_index(kf->lines, i) = text;
}

static char *bind_line(KeybindFile *kf, const char *flags, const char *combo, const char *command) {
    char *c = sway_combo(kf, combo), *l = g_strdup_printf("bindsym %s%s%s %s", flags ? flags : "", flags && *flags ? " " : "", c, command);
    g_free(c);
    return l;
}

static void kb_set_combo(KeybindFile *kf, Keybind *b, const char *combo) {
    kb_set_line(kf, b->line, bind_line(kf, b->flags, combo, b->command));
}

// the comment line above (inserted when there is none, removed when the description is cleared)
static void kb_set_description(KeybindFile *kf, Keybind *b, const char *desc) {
    gboolean has = *b->description != 0;
    if (*desc && has) kb_set_line(kf, b->line - 1, g_strdup_printf("# %s", desc));
    else if (*desc) g_ptr_array_insert(kf->lines, b->line, g_strdup_printf("# %s", desc));
    else if (has) g_ptr_array_remove_index(kf->lines, b->line - 1);
}

static void kb_remove(KeybindFile *kf, Keybind *b) {
    const char *line = g_ptr_array_index(kf->lines, b->line);
    while (g_ascii_isspace(*line)) line++;
    kb_set_line(kf, b->line, g_strdup_printf(KB_REMOVED "%s", line));
}

static void kb_add(KeybindFile *kf, const char *combo, const char *desc, const char *command) {
    int mi = -1;
    for (guint i = 0; i < kf->lines->len; i++) if (!strcmp(g_ptr_array_index(kf->lines, i), KB_CUSTOM)) { mi = i; break; }
    if (mi < 0) {
        while (kf->lines->len && !*(char *)g_ptr_array_index(kf->lines, kf->lines->len - 1))
            g_ptr_array_remove_index(kf->lines, kf->lines->len - 1);   // trailing blank lines
        g_ptr_array_add(kf->lines, g_strdup(""));
        g_ptr_array_add(kf->lines, g_strdup(KB_CUSTOM));
        mi = kf->lines->len - 1;
    }
    guint j = mi + 1;   // after the custom section's last shortcut
    while (j < kf->lines->len && *(char *)g_ptr_array_index(kf->lines, j)) j++;
    char *cmd = g_strconcat("exec ", command, NULL);
    g_ptr_array_insert(kf->lines, j, bind_line(kf, NULL, combo, cmd));
    g_ptr_array_insert(kf->lines, j, g_strdup_printf("# %s", desc));
    g_free(cmd);
}

#define KB_BACKUPS 10   // keybinds.<stamp> backups kept

// Back up, write, check the whole sway config with it (`sway -C`), then reload sway; on an error the old
// file goes back. Returns sway's message or NULL. Keeps the newest KB_BACKUPS keybinds.* backups; other files
// in the backup folder are left alone. Blocks a moment: worker thread.
static char *kb_write_checked(const char *path, const char *text) {
    char *old = NULL;
    if (!g_file_get_contents(path, &old, NULL, NULL)) return g_strdup("cannot read ~/.config/sway/keybinds");
    char *dir = g_build_filename(g_get_home_dir(), ".config", "sway", ".pre-swayminimal-backup", NULL);
    g_mkdir_with_parents(dir, 0755);
    GDateTime *now = g_date_time_new_now_local();
    char *stamp = g_date_time_format(now, "%Y%m%d-%H%M%S"), *bname = g_strdup_printf("keybinds.%s", stamp);
    char *bpath = g_build_filename(dir, bname, NULL);
    g_file_set_contents(bpath, old, -1, NULL);
    GDir *gd = g_dir_open(dir, 0, NULL);
    if (gd) {   // the stamps sort by time: drop all but the last KB_BACKUPS names
        GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
        for (const char *n; (n = g_dir_read_name(gd));)
            if (g_str_has_prefix(n, "keybinds.")) g_ptr_array_add(names, g_strdup(n));
        g_dir_close(gd);
        g_ptr_array_sort_values(names, (GCompareFunc)strcmp);
        for (guint i = 0; i + KB_BACKUPS < names->len; i++) {
            char *p = g_build_filename(dir, g_ptr_array_index(names, i), NULL);
            g_unlink(p);
            g_free(p);
        }
        g_ptr_array_unref(names);
    }
    g_date_time_unref(now);
    g_free(stamp); g_free(bname); g_free(bpath); g_free(dir);
    char *err = NULL;
    if (!g_file_set_contents(path, text, -1, NULL)) err = g_strdup("cannot write ~/.config/sway/keybinds");
    else {
        char *config = g_build_filename(g_get_home_dir(), ".config", "sway", "config", NULL), *out = NULL;
        int status = 0;
        const char *argv[] = {"sway", "-C", "-c", config, NULL};
        gboolean ran = g_spawn_sync(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL, NULL, NULL,
                                    NULL, &out, &status, NULL);
        if (!ran || !g_spawn_check_wait_status(status, NULL)) {
            // sway -C logs "[...] Error on line N ..." lines: show the first one
            char **lines = g_strsplit(out ? out : "", "\n", -1);
            for (char **l = lines; *l && !err; l++)
                if (strstr(*l, "rror")) err = g_strdup(strstr(*l, "] ") ? strstr(*l, "] ") + 2 : *l);
            if (!err) err = g_strdup(ran ? "sway rejected the configuration" : "sway is not installed");
            g_strfreev(lines);
        } else if (!wm_command_err("reload", &err) && !err) err = g_strdup("sway could not reload");
        if (err) {
            g_file_set_contents(path, old, -1, NULL);
            wm_command_err("reload", NULL);
        }
        g_free(out);
        g_free(config);
    }
    g_free(old);
    return err;
}

static char *kb_text(KeybindFile *kf) {
    g_ptr_array_add(kf->lines, NULL);
    char *t = g_strjoinv("\n", (char **)kf->lines->pdata);
    g_ptr_array_remove_index(kf->lines, kf->lines->len - 1);
    return t;
}

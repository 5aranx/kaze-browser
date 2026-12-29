// Unpacked extensions: persist only approved, immutable snapshots of content scripts.
// Only read-only manifest and locale helpers. No background pages or runtime file access.
#pragma once
#include <json-glib/json-glib.h>
#include <stdlib.h>
#include <sys/stat.h>

static void refresh_scripts(void);
static GKeyFile *ext_db;
static char *ext_path;

static void extensions_init(void) {
    if (private_mode || ext_db)
        return;
    ext_path = g_build_filename(g_get_user_data_dir(), "SearchLite", "extensions.ini", NULL);
    ext_db = g_key_file_new();
    if (!g_key_file_load_from_file(ext_db, ext_path, G_KEY_FILE_NONE, NULL)) {
        g_key_file_unref(ext_db);
        ext_db = g_key_file_new();
    }
}

static char *ext_quote(const char *value) {
    g_autoptr(JsonNode) node=json_node_new(JSON_NODE_VALUE);
    json_node_set_string(node,value);
    return json_to_string(node,FALSE);
}

static char *ext_api(const char *id) {
    g_autofree char *manifest=g_key_file_get_string(ext_db,id,"manifest",NULL);
    if(!manifest)return NULL; // Existing snapshots keep their original behavior.
    g_autofree char *messages=g_key_file_get_string(ext_db,id,"messages",NULL);
    g_autofree char *m=ext_quote(manifest),*l=ext_quote(messages?messages:"{}"),*key=ext_quote(id);
    return g_strconcat(
        "(()=>{if(globalThis.browser?.runtime)return;"
        "const manifest=",m,",messages=JSON.parse(",l,");"
        "const api={runtime:{id:",key,",getManifest:()=>JSON.parse(manifest)},"
        "i18n:{getUILanguage:()=>navigator.language,getMessage:(name,values=[])=>{"
        "if(name==='@@ui_locale')return navigator.language.replace('-','_');"
        "const item=messages[name];if(typeof item?.message!=='string')return '';"
        "const args=Array.isArray(values)?values:[values];"
        "const vars=Object.entries(item.placeholders||{});"
        "return item.message.replace(/\\$(\\w+)\\$/g,(_,n)=>vars.find(([k])=>k.toLowerCase()===n.toLowerCase())?.[1]?.content ?? '')"
        ".replace(/\\$(\\d+|\\$)/g,(_,i)=>i==='$'?'$':args[Number(i)-1] ?? '');}}};"
        "globalThis.browser=api;globalThis.chrome=api;})();",NULL);
}

static void extensions_apply(WebKitUserContentManager *manager) {
    if (private_mode || !ext_db)
        return;
    g_auto(GStrv) groups = g_key_file_get_groups(ext_db, NULL);
    for (char **id = groups; *id; id++) {
        if (!g_key_file_get_boolean(ext_db, *id, "enabled", NULL))
            continue;
        int count = g_key_file_get_integer(ext_db, *id, "count", NULL);
        g_autofree char *api=ext_api(*id);
        for (int i = 0; i < count && i < 128; ++i) {
            char key[32];
#define EXT_LIST(field)                                                                            \
    (g_snprintf(key, sizeof key, "%s%d", field, i),                                                \
     g_key_file_get_string_list(ext_db, *id, key, NULL, NULL))
            g_auto(GStrv) allow = EXT_LIST("allow");
            g_auto(GStrv) deny = EXT_LIST("deny");
            g_auto(GStrv) js = EXT_LIST("js");
            g_auto(GStrv) css = EXT_LIST("css");
#undef EXT_LIST
            if (!allow || !allow[0] || !deny)
                continue;
            g_snprintf(key, sizeof key, "flags%d", i);
            int flags = g_key_file_get_integer(ext_db, *id, key, NULL);
            WebKitUserContentInjectedFrames frames = (flags & 1)
                                                         ? WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES
                                                         : WEBKIT_USER_CONTENT_INJECT_TOP_FRAME;
            WebKitUserScriptInjectionTime when = (flags & 2)
                                                     ? WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START
                                                     : WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_END;
            if(api && js && js[0]) {
                WebKitUserScript *init=wk.user_script_new_for_world(api,frames,when,*id,
                    (const char *const *)allow,(const char *const *)deny);
                wk.user_content_manager_add_script(manager,init);
                wk.user_script_unref(init);
            }
            for (char **src = js; src && *src; src++) {
                WebKitUserScript *script = wk.user_script_new_for_world(
                    *src, frames, when, *id, (const char *const *)allow, (const char *const *)deny);
                wk.user_content_manager_add_script(manager, script);
                wk.user_script_unref(script);
            }
            for (char **src = css; src && *src; src++) {
                WebKitUserStyleSheet *sheet = wk.user_style_sheet_new_for_world(
                    *src, frames, WEBKIT_USER_STYLE_LEVEL_AUTHOR, *id, (const char *const *)allow,
                    (const char *const *)deny);
                wk.user_content_manager_add_style_sheet(manager, sheet);
                wk.user_style_sheet_unref(sheet);
            }
        }
    }
}

// Resolve every referenced file inside the selected directory and cap snapshot size.
static char *ext_read(const char *root, const char *file, gsize *remaining) {
    if (g_path_is_absolute(file))
        return NULL;
    g_autofree char *path = g_build_filename(root, file, NULL);
    g_autofree char *resolved = realpath(path, NULL);
    struct stat st;
    if (!resolved || !g_str_has_prefix(resolved, root) || resolved[strlen(root)] != '/' ||
        stat(resolved, &st) || !S_ISREG(st.st_mode) || (gsize)st.st_size > *remaining)
        return NULL;
    char *src = NULL;
    gsize length;
    if (!g_file_get_contents(resolved, &src, &length, NULL))
        return NULL;
    if (length > *remaining || !g_utf8_validate(src, length, NULL)) {
        g_free(src);
        return NULL;
    }
    *remaining -= length;
    return src;
}

static gboolean ext_patterns(GPtrArray *list, const char *pattern) {
    if (g_str_equal(pattern, "<all_urls>"))
        pattern = "*://*/*";
    if (!g_regex_match_simple(
            "\\A(https?|\\*)://(\\*|(\\*\\.)?[a-zA-Z0-9.-]+)/[^[:space:][:cntrl:]]*\\z", pattern, 0,
            0))
        return FALSE;
    if (*pattern == '*') {
        g_ptr_array_add(list, g_strconcat("https", pattern + 1, NULL));
        g_ptr_array_add(list, g_strconcat("http", pattern + 1, NULL));
    } else
        g_ptr_array_add(list, g_strdup(pattern));
    return TRUE;
}

static gboolean ext_import(const char *root, const char *id, GString *scope) {
    gsize budget = 8 * 1024 * 1024;
    g_autofree char *manifest = ext_read(root, "manifest.json", &budget);
    g_autoptr(JsonParser) parser = json_parser_new();
    if (!manifest || !json_parser_load_from_data(parser, manifest, -1, NULL))
        return FALSE;
    JsonNode *node = json_parser_get_root(parser);
    if (!node || !JSON_NODE_HOLDS_OBJECT(node))
        return FALSE;
    JsonObject *obj = json_node_get_object(node);
    gint64 version = json_object_get_int_member_with_default(obj, "manifest_version", 0);
    const char *name = json_object_get_string_member_with_default(obj, "name", NULL);
    const char *locale=json_object_get_string_member_with_default(obj,"default_locale",NULL);
    g_autoptr(JsonParser) catalog=json_parser_new();
    if(locale){
        if(!g_regex_match_simple("\\A[A-Za-z0-9_-]{1,32}\\z",locale,0,0))return FALSE;
        g_autofree char *file=g_build_filename("_locales",locale,"messages.json",NULL);
        g_autofree char *messages=ext_read(root,file,&budget);
        if(!messages || !json_parser_load_from_data(catalog,messages,-1,NULL))return FALSE;
        JsonNode *data=json_parser_get_root(catalog);
        if(!data || !JSON_NODE_HOLDS_OBJECT(data))return FALSE;
        if(name && strlen(name)>8 && g_str_has_prefix(name,"__MSG_") && g_str_has_suffix(name,"__")){
            g_autofree char *key=g_strndup(name+6,strlen(name)-8);
            JsonNode *entry=json_object_get_member(json_node_get_object(data),key);
            if(!entry || !JSON_NODE_HOLDS_OBJECT(entry))return FALSE;
            name=json_object_get_string_member_with_default(json_node_get_object(entry),"message",NULL);
        }
        g_autofree char *canonical=json_to_string(data,FALSE);
        g_key_file_set_string(ext_db,id,"messages",canonical);
    }
    JsonNode *scripts = json_object_get_member(obj, "content_scripts");
    if ((version != 2 && version != 3) || !name || !*name || strlen(name) > 160 ||
        strpbrk(name, "\r\n") || !scripts || !JSON_NODE_HOLDS_ARRAY(scripts))
        return FALSE;
    JsonArray *blocks = json_node_get_array(scripts);
    guint count = json_array_get_length(blocks);
    if (!count || count > 128)
        return FALSE;
    g_key_file_set_string(ext_db, id, "name", name);
    g_autofree char *canonical_manifest=json_to_string(node,FALSE);
    g_key_file_set_string(ext_db,id,"manifest",canonical_manifest);
    g_key_file_set_integer(ext_db, id, "count", count);
    g_key_file_set_boolean(ext_db, id, "enabled", TRUE);
    for (guint i = 0; i < count; i++) {
        JsonNode *item = json_array_get_element(blocks, i);
        if (!JSON_NODE_HOLDS_OBJECT(item))
            return FALSE;
        JsonObject *block = json_node_get_object(item);
        if (json_object_has_member(block, "include_globs") ||
            json_object_has_member(block, "exclude_globs") ||
            !g_str_equal(json_object_get_string_member_with_default(block, "world", "ISOLATED"),
                         "ISOLATED"))
            return FALSE;
        int flags = json_object_get_boolean_member_with_default(block, "all_frames", FALSE) ? 1 : 0;
        if (g_str_equal(
                json_object_get_string_member_with_default(block, "run_at", "document_idle"),
                "document_start"))
            flags |= 2;
        char key[32];
        g_snprintf(key, sizeof key, "flags%u", i);
        g_key_file_set_integer(ext_db, id, key, flags);
        const char *fields[] = {"matches", "exclude_matches", "js", "css"};
        const char *prefix[] = {"allow", "deny", "js", "css"};
        gboolean content = FALSE;
        for (guint j = 0; j < 4; j++) {
            JsonNode *array = json_object_get_member(block, fields[j]);
            if (array && !JSON_NODE_HOLDS_ARRAY(array))
                return FALSE;
            JsonArray *items = array ? json_node_get_array(array) : NULL;
            guint n = items ? json_array_get_length(items) : 0;
            if ((!j && !n) || n > 256)
                return FALSE;
            g_autoptr(GPtrArray) values = g_ptr_array_new_with_free_func(g_free);
            for (guint k = 0; k < n; k++) {
                JsonNode *value = json_array_get_element(items, k);
                if (json_node_get_value_type(value) != G_TYPE_STRING)
                    return FALSE;
                const char *s = json_node_get_string(value);
                if (j < 2) {
                    if (!ext_patterns(values, s))
                        return FALSE;
                    g_string_append_printf(scope, "\n%s %s", j ? "Except" : "Allow", s);
                    if (scope->len > 2048)
                        return FALSE;
                } else {
                    char *src = ext_read(root, s, &budget);
                    if (!src)
                        return FALSE;
                    g_ptr_array_add(values, src);
                    content = TRUE;
                }
            }
            g_snprintf(key, sizeof key, "%s%u", prefix[j], i);
            g_ptr_array_add(values, NULL);
            g_key_file_set_string_list(ext_db, id, key, (const char *const *)values->pdata,
                                       values->len - 1);
        }
        if (!content)
            return FALSE;
    }
    return TRUE;
}

static gboolean ext_message(const char *text, gboolean approve) {
    GtkWidget *d = gtk_message_dialog_new(
        GTK_WINDOW(window), GTK_DIALOG_MODAL, approve ? GTK_MESSAGE_QUESTION : GTK_MESSAGE_INFO,
        approve ? GTK_BUTTONS_CANCEL : GTK_BUTTONS_CLOSE, "%s", text);
    if (approve)
        gtk_dialog_add_button(GTK_DIALOG(d), "Allow", GTK_RESPONSE_OK);
    int result = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return result == GTK_RESPONSE_OK;
}

static gboolean ext_choose(void) {
    GtkWidget *chooser = gtk_file_chooser_dialog_new(
        "Load unpacked extension", GTK_WINDOW(window), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "Cancel", GTK_RESPONSE_CANCEL, "Open", GTK_RESPONSE_ACCEPT, NULL);
    g_autofree char *folder = gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_ACCEPT
                                  ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser))
                                  : NULL;
    gtk_widget_destroy(chooser);
    if (!folder)
        return FALSE;
    g_autofree char *root = realpath(folder, NULL);
    g_autofree char *id = g_uuid_string_random();
    g_autoptr(GString) scope = g_string_new("");
    if (!root || !ext_import(root, id, scope)) {
        g_key_file_remove_group(ext_db, id, NULL);
        return ext_message(
            "Choose a local Manifest V2 or V3 folder with supported HTTP(S) content scripts and "
            "styles. Check file paths and match patterns. Maximum size is 8 MiB.",
            FALSE);
    }
    g_autofree char *name = g_key_file_get_string(ext_db, id, "name", NULL);
    g_autofree char *question = g_strdup_printf(
        "Allow “%s” to read and change page content?\n\nOnly load code you trust. Scripts may send "
        "page data elsewhere. Access applies to HTTP and HTTPS pages only.\n%s",
        name, scope->str);
    if (ext_message(question, TRUE))
        return TRUE;
    g_key_file_remove_group(ext_db, id, NULL);
    return FALSE;
}

static void extensions_show(void) {
    if (private_mode) {
        ext_message("Extensions are disabled in private windows.", FALSE);
        return;
    }
    extensions_init();
    for (;;) {
        GtkWidget *d = gtk_dialog_new_with_buttons(
            "Extensions", GTK_WINDOW(window), GTK_DIALOG_MODAL, "Load unpacked…", 1,
            "Enable / disable", 2, "Remove", 3, "Done", GTK_RESPONSE_CLOSE, NULL);
        GtkWidget *box = gtk_dialog_get_content_area(GTK_DIALOG(d));
        gtk_container_set_border_width(GTK_CONTAINER(box), 16);
        gtk_box_set_spacing(GTK_BOX(box), 12);
        gtk_container_add(
            GTK_CONTAINER(box),
            gtk_label_new("Local content scripts and CSS only. Reload pages after changes.\nTo "
                          "update an extension, remove it and load the folder again."));
        GtkWidget *list = gtk_combo_box_text_new();
        g_auto(GStrv) ids = g_key_file_get_groups(ext_db, NULL);
        for (char **id = ids; *id; id++) {
            g_autofree char *name = g_key_file_get_string(ext_db, *id, "name", NULL);
            g_autofree char *label = g_strdup_printf(
                "%s   ·   %s", name ? name : "Unknown",
                g_key_file_get_boolean(ext_db, *id, "enabled", NULL) ? "Enabled" : "Disabled");
            gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(list), *id, label);
        }
        gtk_container_add(GTK_CONTAINER(box), list);
        gtk_combo_box_set_active(GTK_COMBO_BOX(list), 0);
        gtk_dialog_set_response_sensitive(GTK_DIALOG(d), 2, ids[0] != NULL);
        gtk_dialog_set_response_sensitive(GTK_DIALOG(d), 3, ids[0] != NULL);
        gtk_widget_show_all(d);
        int action = gtk_dialog_run(GTK_DIALOG(d));
        g_autofree char *selected = g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(list)));
        gtk_widget_destroy(d);
        if (action == 1) {
            if (!ext_choose())
                continue;
        } else if (action == 2 && selected)
            g_key_file_set_boolean(ext_db, selected, "enabled",
                                   !g_key_file_get_boolean(ext_db, selected, "enabled", NULL));
        else if (action == 3 && selected)
            g_key_file_remove_group(ext_db, selected, NULL);
        else
            break;
        g_autofree char *dir = g_path_get_dirname(ext_path);
        if (g_mkdir_with_parents(dir, 0700) || !g_key_file_save_to_file(ext_db, ext_path, NULL))
            ext_message("Could not save extensions. Changes apply only to this session.", FALSE);
        refresh_scripts();
    }
}

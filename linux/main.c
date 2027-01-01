#include <gtk/gtk.h>
#include <json-glib/json-glib.h>
#include <webkit2/webkit2.h>
#include <string.h>

enum { TOOLBAR_HEIGHT = 92 };

static GtkWidget *window;
static GtkWidget *stack;
static WebKitWebView *shell;
static WebKitWebContext *sites;
static const char *shell_uri, *initial_address;
static gboolean ready;

static gboolean web_url(const char *url)
{
    return url && (!g_ascii_strncasecmp(url, "https://", 8) ||
                   !g_ascii_strncasecmp(url, "http://", 7));
}

static int tab_id(WebKitWebView *view)
{
    return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view), "tab-id"));
}

static JsonObject *event(const char *type, WebKitWebView *view)
{
    JsonObject *obj = json_object_new();
    json_object_set_string_member(obj, "type", type);
    if (view)
        json_object_set_int_member(obj, "id", tab_id(view));
    return obj;
}

// Only the bundled UI receives events. Encode every field, including titles and URLs.
static void send_event(JsonObject *obj)
{
    JsonNode *node = json_node_new(JSON_NODE_OBJECT);
    json_node_take_object(node, obj);
    if (ready) {
        g_autofree char *json = json_to_string(node, FALSE);
        g_autofree char *script = g_strconcat("window.receive(", json, ");", NULL);
        webkit_web_view_evaluate_javascript(shell, script, -1, NULL, NULL, NULL, NULL, NULL);
    }
    json_node_unref(node);
}

static void send_text(const char *type, WebKitWebView *view, const char *field, const char *value)
{
    JsonObject *obj = event(type, view);
    json_object_set_string_member(obj, field, value);
    send_event(obj);
}

static void send_state(WebKitWebView *view)
{
    if (!tab_id(view)) return;
    JsonObject *obj = event("state", view);
    const char *url = webkit_web_view_get_uri(view);
    const char *title = webkit_web_view_get_title(view);
    json_object_set_string_member(obj, "url", web_url(url) ? url : "");
    json_object_set_string_member(obj, "title", title ? title : "");
    json_object_set_boolean_member(obj, "loading", webkit_web_view_is_loading(view));
    json_object_set_boolean_member(obj, "back", webkit_web_view_can_go_back(view));
    json_object_set_boolean_member(obj, "forward", webkit_web_view_can_go_forward(view));
    send_event(obj);
}

static gboolean load_failed(WebKitWebView *view, WebKitLoadEvent stage, const char *uri,
                            GError *error, gpointer data)
{
    (void)stage; (void)uri; (void)data;
    if (g_error_matches(error, WEBKIT_NETWORK_ERROR, WEBKIT_NETWORK_ERROR_CANCELLED) ||
        g_error_matches(error, WEBKIT_POLICY_ERROR, WEBKIT_POLICY_ERROR_FRAME_LOAD_INTERRUPTED_BY_POLICY_CHANGE) ||
        g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        return TRUE;
    if (tab_id(view))
        send_text("error", view, "message", error->message);
    return TRUE;
}

static void process_terminated(WebKitWebView *view, WebKitWebProcessTerminationReason reason,
                               gpointer data)
{
    (void)reason; (void)data;
    if (tab_id(view))
        send_text("error", view, "message", "The page stopped responding. Try reloading it.");
}

static const char *request_url(WebKitNavigationAction *action)
{
    return webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
}

static GtkWidget *popup(WebKitWebView *view, WebKitNavigationAction *action, gpointer data)
{
    (void)data;
    const char *url = request_url(action);
    if (view != shell && webkit_navigation_action_is_user_gesture(action) && web_url(url))
        send_text("popup", view, "url", url);
    return NULL;
}

static gboolean decide_policy(WebKitWebView *view, WebKitPolicyDecision *decision,
                              WebKitPolicyDecisionType type, gpointer data)
{
    (void)data;
    if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) return FALSE;
    WebKitNavigationAction *action = webkit_navigation_policy_decision_get_navigation_action(
        WEBKIT_NAVIGATION_POLICY_DECISION(decision));
    const char *url = request_url(action);
    if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION)
        popup(view, action, NULL);
    else if (view == shell ? !g_strcmp0(url, shell_uri) :
             (web_url(url) || !g_strcmp0(url, "about:blank")))
        return FALSE;
    webkit_policy_decision_ignore(decision);
    return TRUE;
}

static gboolean deny_permission(WebKitWebView *view, WebKitPermissionRequest *request, gpointer data)
{
    (void)view; (void)data;
    webkit_permission_request_deny(request);
    return TRUE;
}

// Keep website data separate from bookmarks, preferences and other local UI state.
static WebKitWebContext *new_context(const char *ui)
{
    const char *name = ui ? "ui" : "sites";
    g_autofree char *data = g_build_filename(g_get_user_data_dir(), "bloody-browser", name, NULL);
    g_autofree char *cache = g_build_filename(g_get_user_cache_dir(), "bloody-browser", name, NULL);
    WebKitWebsiteDataManager *manager = webkit_website_data_manager_new(
        "base-data-directory", data, "base-cache-directory", cache, NULL);
    WebKitWebContext *context = webkit_web_context_new_with_website_data_manager(manager);
    g_object_unref(manager);
    webkit_web_context_set_sandbox_enabled(context, TRUE);
    if (ui) {
        webkit_web_context_add_path_to_sandbox(context, ui, TRUE);
    } else if (g_mkdir_with_parents(data, 0700) == 0) {
        g_autofree char *cookies = g_build_filename(data, "cookies.sqlite", NULL);
        webkit_cookie_manager_set_persistent_storage(webkit_web_context_get_cookie_manager(context),
                                                     cookies, WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
    }
    return context;
}

static WebKitWebView *new_view(WebKitWebContext *context)
{
    WebKitWebView *view = WEBKIT_WEB_VIEW(webkit_web_view_new_with_context(context));
    g_signal_connect(view, "decide-policy", G_CALLBACK(decide_policy), NULL);
    g_signal_connect(view, "create", G_CALLBACK(popup), NULL);
    g_signal_connect(view, "permission-request", G_CALLBACK(deny_permission), NULL);
    return view;
}

static WebKitWebView *new_tab(const char *name, int id)
{
    if (!sites) sites = new_context(NULL);
    WebKitWebView *view = new_view(sites);
    g_object_set_data(G_OBJECT(view), "tab-id", GINT_TO_POINTER(id));
    g_signal_connect_swapped(view, "notify::uri", G_CALLBACK(send_state), view);
    g_signal_connect_swapped(view, "notify::title", G_CALLBACK(send_state), view);
    g_signal_connect_swapped(view, "load-changed", G_CALLBACK(send_state), view);
    g_signal_connect_swapped(view, "notify::is-loading", G_CALLBACK(send_state), view);
    g_signal_connect_object(webkit_web_view_get_back_forward_list(view), "changed",
                            G_CALLBACK(send_state), view, G_CONNECT_SWAPPED);
    g_signal_connect(view, "load-failed", G_CALLBACK(load_failed), NULL);
    g_signal_connect(view, "web-process-terminated", G_CALLBACK(process_terminated), NULL);
    gtk_stack_add_named(GTK_STACK(stack), GTK_WIDGET(view), name);
    gtk_widget_show(GTK_WIDGET(view));
    return view;
}

static void command(const char *text)
{
    g_auto(GStrv) fields = g_strsplit(text, " ", 3);
    guint64 id;
    if (!fields[0] || !fields[1] ||
        !g_ascii_string_to_unsigned(fields[1], 10, 0, G_MAXINT, &id, NULL)) return;
    const char *verb = fields[0], *value = fields[2] ? fields[2] : "";
    if (!id) {
        if (!strcmp(verb, "ready") && !ready) {
            ready = TRUE;
            gtk_window_set_title(GTK_WINDOW(window), "New Tab - Bloody Browser");
            if (initial_address) send_text("open", NULL, "url", initial_address);
        } else if (!strcmp(verb, "show") || !strcmp(verb, "focus")) {
            if (!strcmp(verb, "show")) gtk_widget_hide(stack);
            gtk_widget_grab_focus(GTK_WIDGET(shell));
        } else if (!strcmp(verb, "title") && ready) {
            gtk_window_set_title(GTK_WINDOW(window), value);
        } else if (!strcmp(verb, "quit")) {
            gtk_widget_destroy(window);
        }
        return;
    }

    GtkWidget *widget = gtk_stack_get_child_by_name(GTK_STACK(stack), fields[1]);
    WebKitWebView *view = widget ? WEBKIT_WEB_VIEW(widget) : NULL;
    if (!strcmp(verb, "load") && web_url(value)) {
        if (!view) view = new_tab(fields[1], (int)id);
        webkit_web_view_load_uri(view, value);
    } else if (!view) {
        return;
    } else if (!strcmp(verb, "show")) {
        gtk_stack_set_visible_child(GTK_STACK(stack), widget);
        gtk_widget_show(stack);
        gtk_widget_grab_focus(widget);
    } else if (!strcmp(verb, "drop")) {
        if (gtk_stack_get_visible_child(GTK_STACK(stack)) == widget) gtk_widget_hide(stack);
        g_object_set_data(G_OBJECT(view), "tab-id", NULL);
        gtk_widget_destroy(widget);
    } else if (!strcmp(verb, "back")) {
        webkit_web_view_go_back(view);
    } else if (!strcmp(verb, "forward")) {
        webkit_web_view_go_forward(view);
    } else if (!strcmp(verb, "reload")) {
        webkit_web_view_reload(view);
    } else if (!strcmp(verb, "stop")) {
        webkit_web_view_stop_loading(view);
    } else if (!strcmp(verb, "zoom")) {
        char *end;
        double level = g_ascii_strtod(value, &end);
        if (!*end && level >= 0.3 && level <= 3) webkit_web_view_set_zoom_level(view, level);
    }
}

static void on_message(WebKitUserContentManager *manager, WebKitJavascriptResult *result, gpointer data)
{
    (void)manager; (void)data;
    if (g_strcmp0(webkit_web_view_get_uri(shell), shell_uri)) return;
    JSCValue *value = webkit_javascript_result_get_js_value(result);
    if (jsc_value_is_string(value)) {
        g_autofree char *text = jsc_value_to_string(value);
        command(text);
    }
}

static gboolean key_press(GtkWidget *widget, GdkEventKey *key, gpointer data)
{
    (void)data;
    guint mods = key->state & gtk_accelerator_get_default_mod_mask();
    guint k = gdk_keyval_to_lower(key->keyval);
    const char *action = NULL;
    char digit[2] = {0};
    if (mods == GDK_CONTROL_MASK && k == GDK_KEY_q) {
        gtk_widget_destroy(widget);
        return TRUE;
    }
    if (!ready) return FALSE;
    if (mods == GDK_CONTROL_MASK) {
        switch (k) {
        case GDK_KEY_l: case GDK_KEY_t:
            // Route typing to the shell before its asynchronous focus message arrives.
            gtk_widget_grab_focus(GTK_WIDGET(shell));
            action = k == GDK_KEY_l ? "location" : "new";
            break;
        case GDK_KEY_w: action = "close"; break;
        case GDK_KEY_r: action = "reload"; break;
        case GDK_KEY_d: action = "bookmark"; break;
        case GDK_KEY_Tab: action = "next"; break;
        case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add: action = "in"; break;
        case GDK_KEY_minus: case GDK_KEY_KP_Subtract: action = "out"; break;
        case GDK_KEY_0: case GDK_KEY_KP_0: action = "reset"; break;
        default:
            if (k >= GDK_KEY_1 && k <= GDK_KEY_9) {
                digit[0] = (char)k;
                action = digit;
            }
        }
    } else if (mods == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
        if (k == GDK_KEY_t) action = "restore";
        if (k == GDK_KEY_Tab || k == GDK_KEY_ISO_Left_Tab) action = "prev";
        if (k == GDK_KEY_plus) action = "in";
    } else if (mods == GDK_MOD1_MASK) {
        if (k == GDK_KEY_Left) action = "back";
        if (k == GDK_KEY_Right) action = "forward";
    } else if (!mods) {
        if (k == GDK_KEY_Escape) action = "escape";
        if (k == GDK_KEY_F5) action = "reload";
    }
    if (!action) return FALSE;
    send_text("key", NULL, "key", action);
    return TRUE;
}

static void shutdown_browser(GtkWidget *widget, gpointer data)
{
    (void)widget; (void)data;
    ready = FALSE;
    gtk_main_quit();
}

int main(int argc, char **argv)
{
    g_set_prgname("bloody-browser");
    g_set_application_name("Bloody Browser");
    gtk_init(&argc, &argv);
    if (argc > 1 && g_utf8_validate(argv[1], -1, NULL)) initial_address = argv[1];
    g_autofree char *exe = g_file_read_link("/proc/self/exe", NULL);
    if (!exe) return 1;
    g_autofree char *dir = g_path_get_dirname(exe);
    g_autofree char *ui = g_build_filename(dir, "ui", NULL);
    g_autofree char *index = g_build_filename(ui, "index.html", NULL);
    g_autofree char *icon = g_build_filename(ui, "icon.svg", NULL);
    g_autofree char *uri = g_filename_to_uri(index, NULL, NULL);
    if (!uri || !g_file_test(index, G_FILE_TEST_IS_REGULAR)) {
        g_printerr("Cannot open the local UI at %s\n", index);
        return 1;
    }
    shell_uri = uri;
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "Bloody Browser");
    gtk_window_set_default_size(GTK_WINDOW(window), 1160, 760);
    gtk_widget_set_size_request(window, 640, 420);
    gtk_window_set_icon_from_file(GTK_WINDOW(window), icon, NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(shutdown_browser), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(key_press), NULL);

    WebKitWebContext *context = new_context(ui);
    shell = new_view(context);
    GdkRGBA background;
    gdk_rgba_parse(&background, "#101115");
    webkit_web_view_set_background_color(shell, &background);
    WebKitUserContentManager *manager = webkit_web_view_get_user_content_manager(shell);
    g_signal_connect(manager, "script-message-received::bloody", G_CALLBACK(on_message), NULL);
    if (!webkit_user_content_manager_register_script_message_handler(manager, "bloody")) return 1;

    GtkWidget *overlay = gtk_overlay_new();
    gtk_container_add(GTK_CONTAINER(window), overlay);
    gtk_container_add(GTK_CONTAINER(overlay), GTK_WIDGET(shell));
    stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_widget_set_margin_top(stack, TOOLBAR_HEIGHT);
    gtk_widget_set_halign(stack, GTK_ALIGN_FILL);
    gtk_widget_set_valign(stack, GTK_ALIGN_FILL);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), stack);
    gtk_widget_show(GTK_WIDGET(shell));
    gtk_widget_show(overlay);
    gtk_widget_show(window);
    gtk_widget_grab_focus(GTK_WIDGET(shell));
    webkit_web_view_load_uri(shell, shell_uri);
    gtk_main();
    g_object_unref(context);
    g_clear_object(&sites);
    return 0;
}

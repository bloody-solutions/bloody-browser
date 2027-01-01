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

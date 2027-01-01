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

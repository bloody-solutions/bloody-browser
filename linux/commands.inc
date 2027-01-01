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

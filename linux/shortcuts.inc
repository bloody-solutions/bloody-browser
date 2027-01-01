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

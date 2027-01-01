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

#include "events.inc"
#include "views.inc"
#include "commands.inc"
#include "shortcuts.inc"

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

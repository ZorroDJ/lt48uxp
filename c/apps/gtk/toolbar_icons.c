#include "toolbar_icons.h"
#include <string.h>

static gboolean dark_theme(GtkWidget *button) {
    GtkSettings *settings = gtk_widget_get_settings(button);
    gboolean prefer_dark = FALSE;
    char *theme = NULL;
    g_object_get(settings, "gtk-application-prefer-dark-theme", &prefer_dark,
                 "gtk-theme-name", &theme, NULL);
    char *lower = g_ascii_strdown(theme ? theme : "", -1);
    gboolean named_dark = strstr(lower, "dark") != NULL;
    g_free(lower);
    g_free(theme);
    if (prefer_dark || named_dark) return TRUE;

    /* The resolved foreground also covers custom/high-contrast themes, using
     * the GTK 4.10 API instead of deprecated GtkStyleContext access. */
    GdkRGBA foreground;
    /* Sample the window, not a disabled button's deliberately pale text. */
    GtkRoot *root = gtk_widget_get_root(button);
    gtk_widget_get_color(root ? GTK_WIDGET(root) : button, &foreground);
    return .2126 * foreground.red + .7152 * foreground.green +
           .0722 * foreground.blue > .55;
}

static void refresh_icon(GtkWidget *button) {
    const char *icon = g_object_get_data(G_OBJECT(button), "free48-toolbar-icon");
    char *path = g_strdup_printf("/org/free48/toolbar/icons/%s/%s",
                                dark_theme(button) ? "dark" : "light", icon);
    GtkWidget *image = gtk_button_get_child(GTK_BUTTON(button));
    if (!GTK_IS_IMAGE(image)) { g_free(path); return; }
    gtk_image_set_from_resource(GTK_IMAGE(image), path);
    gtk_image_set_pixel_size(GTK_IMAGE(image), 32);
    g_free(path);
}

static gboolean refresh_idle(gpointer button) {
    refresh_icon(GTK_WIDGET(button));
    return G_SOURCE_REMOVE;
}

static void theme_changed(GObject *source, gpointer detail, gpointer button) {
    (void)source;
    (void)detail;
    /* Let GTK update its palette before selecting the matching artwork. */
    g_timeout_add_full(G_PRIORITY_DEFAULT, 50, refresh_idle,
                       g_object_ref(button), g_object_unref);
}

static void mapped(GtkWidget *button, gpointer unused) {
    (void)unused;
    refresh_icon(button);
}

GtkWidget *free48_toolbar_button(const char *icon, const char *label,
                                gboolean toggle) {
    GtkWidget *button = toggle ? gtk_toggle_button_new() : gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(button), gtk_image_new());
    gtk_widget_set_size_request(button, 48, 48);
    gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class(button, "quick-command");
    gtk_widget_set_tooltip_text(button, label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button),
        GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
    g_object_set_data_full(G_OBJECT(button), "free48-toolbar-icon",
                          g_strdup(icon), g_free);

    GtkSettings *settings = gtk_widget_get_settings(button);
    g_signal_connect_object(settings, "notify::gtk-theme-name",
        G_CALLBACK(theme_changed), button, 0);
    g_signal_connect_object(settings, "notify::gtk-application-prefer-dark-theme",
        G_CALLBACK(theme_changed), button, 0);
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(settings),
                                    "gtk-interface-color-scheme"))
        g_signal_connect_object(settings, "notify::gtk-interface-color-scheme",
            G_CALLBACK(theme_changed), button, 0);

    GSettingsSchemaSource *schemas = g_settings_schema_source_get_default();
    GSettingsSchema *schema = schemas ? g_settings_schema_source_lookup(
        schemas, "org.gnome.desktop.interface", TRUE) : NULL;
    if (schema) {
        if (g_settings_schema_has_key(schema, "color-scheme")) {
            GSettings *desktop = g_settings_new_full(schema, NULL, NULL);
            g_object_set_data_full(G_OBJECT(button), "free48-desktop-settings",
                                  desktop, g_object_unref);
            g_signal_connect_object(desktop, "changed::color-scheme",
                G_CALLBACK(theme_changed), button, 0);
        }
        g_settings_schema_unref(schema);
    }
    g_signal_connect(button, "map", G_CALLBACK(mapped), NULL);
    refresh_icon(button);
    return button;
}

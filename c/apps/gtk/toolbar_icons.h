#ifndef FREE48_TOOLBAR_ICONS_H
#define FREE48_TOOLBAR_ICONS_H

#include <gtk/gtk.h>

/* Resource-backed Pixel artwork, with the variant following the GTK theme. */
GtkWidget *free48_toolbar_button(const char *icon, const char *label,
                                gboolean toggle);

#endif

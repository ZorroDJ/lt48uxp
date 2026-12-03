#ifndef LT48_TOOLBAR_ICONS_H
#define LT48_TOOLBAR_ICONS_H
/* Original project artwork, rendered as resolution-independent Cairo paths.
 * No icon theme, external image files or vendor artwork is required. */
typedef enum { TOOL_SAVE, TOOL_LOAD, TOOL_SELECT, TOOL_AUTO_ID, TOOL_EDIT,
    TOOL_VECTOR, TOOL_READ, TOOL_BLANK, TOOL_PROGRAM, TOOL_VERIFY, TOOL_ERASE,
    TOOL_COMPARE, TOOL_PROTECT, TOOL_CONFIG, TOOL_OPTIONS } toolbar_icon;
static void toolbar_line(cairo_t *cr,double x,double y,double a,double b) {
    cairo_move_to(cr,x,y);cairo_line_to(cr,a,b);cairo_stroke(cr);
}
static void toolbar_icon_draw(GtkDrawingArea *area,cairo_t *cr,int w,int h,gpointer data) {
    toolbar_icon icon=(toolbar_icon)GPOINTER_TO_UINT(data);
    double alpha=gtk_widget_is_sensitive(GTK_WIDGET(area))?1.0:0.32;
    cairo_save(cr);
    cairo_new_path(cr);
    cairo_scale(cr,w/28.0,h/28.0);cairo_set_line_width(cr,1.7);
    cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
    cairo_set_source_rgba(cr,.16,.53,.73,alpha);
    if(icon==TOOL_PROGRAM||icon==TOOL_AUTO_ID||icon==TOOL_PROTECT) cairo_set_source_rgba(cr,.70,.53,.19,alpha);
    if(icon==TOOL_BLANK||icon==TOOL_VERIFY) cairo_set_source_rgba(cr,.23,.62,.43,alpha);
    if(icon==TOOL_ERASE) cairo_set_source_rgba(cr,.80,.37,.32,alpha);
    switch(icon) {
    case TOOL_SAVE:
        cairo_move_to(cr,5,3);cairo_line_to(cr,20,3);cairo_line_to(cr,25,8);
        cairo_line_to(cr,25,25);cairo_line_to(cr,5,25);cairo_close_path(cr);cairo_stroke(cr);
        cairo_rectangle(cr,9,3,10,7);cairo_rectangle(cr,9,16,12,9);cairo_stroke(cr);break;
    case TOOL_LOAD:
        cairo_move_to(cr,3,9);cairo_line_to(cr,3,5);cairo_line_to(cr,11,5);cairo_line_to(cr,14,8);
        cairo_line_to(cr,24,8);cairo_line_to(cr,24,12);cairo_stroke(cr);
        cairo_move_to(cr,3,12);cairo_line_to(cr,26,12);cairo_line_to(cr,21,24);cairo_line_to(cr,3,24);cairo_close_path(cr);cairo_stroke(cr);break;
    case TOOL_SELECT:case TOOL_READ:case TOOL_PROGRAM:
        cairo_rectangle(cr,6,6,16,16);cairo_rectangle(cr,10,10,8,8);cairo_stroke(cr);
        for(int p=9;p<=19;p+=5){toolbar_line(cr,p,3,p,6);toolbar_line(cr,p,22,p,25);toolbar_line(cr,3,p,6,p);toolbar_line(cr,22,p,25,p);}
        cairo_set_source_rgba(cr,.23,.62,.43,alpha);cairo_set_line_width(cr,2.4);
        if(icon==TOOL_PROGRAM){toolbar_line(cr,27,18,19,26);toolbar_line(cr,19,20,19,26);toolbar_line(cr,19,26,25,26);}
        else if(icon==TOOL_READ){toolbar_line(cr,18,27,26,19);toolbar_line(cr,20,19,26,19);toolbar_line(cr,26,19,26,25);}
        else {cairo_move_to(cr,18,17);cairo_line_to(cr,26,22);cairo_line_to(cr,22,23);cairo_line_to(cr,21,27);cairo_close_path(cr);cairo_stroke(cr);}break;
    case TOOL_AUTO_ID:case TOOL_BLANK:
        for(int x=0;x<2;++x)for(int y=0;y<2;++y){double a=x?24:4,b=y?24:4;toolbar_line(cr,a,b,a+(x?-5:5),b);toolbar_line(cr,a,b,a,b+(y?-5:5));}
        if(icon==TOOL_AUTO_ID){cairo_arc(cr,13,12,5,0,6.283185307);cairo_stroke(cr);toolbar_line(cr,17,16,21,20);}else toolbar_line(cr,9,14,19,14);break;
    case TOOL_EDIT:
        cairo_move_to(cr,15,3);cairo_line_to(cr,5,3);cairo_line_to(cr,5,25);cairo_line_to(cr,21,25);cairo_line_to(cr,21,18);cairo_stroke(cr);
        cairo_move_to(cr,12,19);cairo_line_to(cr,14,13);cairo_line_to(cr,23,4);cairo_line_to(cr,26,7);cairo_line_to(cr,17,16);cairo_close_path(cr);cairo_stroke(cr);break;
    case TOOL_VECTOR:
        cairo_rectangle(cr,3,4,22,20);cairo_stroke(cr);cairo_move_to(cr,6,15);cairo_line_to(cr,10,15);cairo_line_to(cr,12,9);cairo_line_to(cr,16,20);cairo_line_to(cr,19,13);cairo_line_to(cr,22,13);cairo_stroke(cr);break;
    case TOOL_VERIFY:
        cairo_arc(cr,14,14,11,0,6.283185307);cairo_stroke(cr);toolbar_line(cr,8,14,12,18);toolbar_line(cr,12,18,20,10);break;
    case TOOL_ERASE:
        cairo_move_to(cr,4,17);cairo_line_to(cr,16,4);cairo_line_to(cr,25,12);cairo_line_to(cr,13,25);cairo_line_to(cr,10,25);cairo_close_path(cr);cairo_stroke(cr);toolbar_line(cr,10,11,19,19);toolbar_line(cr,15,25,26,25);break;
    case TOOL_COMPARE:
        cairo_rectangle(cr,3,4,22,20);cairo_stroke(cr);toolbar_line(cr,14,4,14,24);
        for(int y=10;y<=16;y+=6){toolbar_line(cr,6,y,10,y);toolbar_line(cr,18,y,22,y);}break;
    case TOOL_PROTECT:
        cairo_arc(cr,14,10,6,3.141592654,6.283185307);cairo_stroke(cr);cairo_rectangle(cr,5,10,18,15);cairo_stroke(cr);cairo_arc(cr,14,16,1.5,0,6.283185307);cairo_stroke(cr);toolbar_line(cr,14,18,14,21);break;
    case TOOL_CONFIG:
        for(int n=0;n<3;++n){int y=6+n*8,x=n==1?18:10;toolbar_line(cr,3,y,x-3,y);toolbar_line(cr,x+3,y,25,y);cairo_arc(cr,x,y,3,0,6.283185307);cairo_stroke(cr);}break;
    case TOOL_OPTIONS:
        cairo_arc(cr,14,14,8,0,6.283185307);cairo_stroke(cr);cairo_arc(cr,14,14,3,0,6.283185307);cairo_stroke(cr);
        for(int n=0;n<8;++n){cairo_save(cr);cairo_translate(cr,14,14);cairo_rotate(cr,n*.7853981634);toolbar_line(cr,8,0,12,0);cairo_restore(cr);}break;
    }
    cairo_restore(cr);
}
static void toolbar_icon_state_changed(GtkWidget *widget,GtkStateFlags previous,gpointer data) {
    (void)previous;(void)data;gtk_widget_queue_draw(widget);
}
static GtkWidget *toolbar_button_new(const char *caption,toolbar_icon icon,const char *description) {
    GtkWidget *button=gtk_button_new(),*content=gtk_box_new(GTK_ORIENTATION_VERTICAL,5);
    GtkWidget *image=gtk_drawing_area_new(),*label=gtk_label_new(caption);
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(image),28);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(image),28);
    gtk_widget_set_halign(image,GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(image),toolbar_icon_draw,GUINT_TO_POINTER((guint)icon),NULL);
    g_signal_connect(image,"state-flags-changed",G_CALLBACK(toolbar_icon_state_changed),NULL);
    gtk_widget_add_css_class(label,"quick-caption");
    gtk_box_append(GTK_BOX(content),image);gtk_box_append(GTK_BOX(content),label);
    gtk_button_set_child(GTK_BUTTON(button),content);gtk_widget_add_css_class(button,"quick-command");
    gtk_widget_set_tooltip_text(button,description);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button),GTK_ACCESSIBLE_PROPERTY_LABEL,caption,-1);
    return button;
}
#endif

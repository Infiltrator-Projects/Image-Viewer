// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <iostream>
#include <cstring>

const Action actions[]={
    {"open","_Open…","<Primary>o","document-open"},
    {"folder","Open _Folder…","<Primary><Shift>o","folder-open"},
    {"with","Open _With…","","document-open"},
    {"save","_Save","<Primary>s","document-save"},
    {"saveas","Save _As…","<Primary><Shift>s","document-save-as"},
    {"print","_Print…","<Primary>p","document-print"},
    {"wallpaper","Set as Desktop _Background","<Primary>F8","preferences-desktop-wallpaper"},
    {"location","Open Containing _Folder","<Primary>l","folder"},
    {"properties","Propert_ies","<Alt>Return","document-properties"},
    {"bookmark","_Favourite","<Primary>d","starred"},
    {"close","_Close","<Primary>w","window-close"},
    {"undo","_Undo","<Primary>z","edit-undo"},
    {"redo","_Redo","<Primary><Shift>z","edit-redo"},
    {"copy","_Copy Image","<Primary>c","edit-copy"},
    {"all","Select _All","<Primary>a","edit-select-all"},
    {"horizontal","Flip _Horizontally","","object-flip-horizontal"},
    {"vertical","Flip _Vertically","","object-flip-vertical"},
    {"left","Rotate _Left","<Primary><Shift>r","object-rotate-left"},
    {"right","Rotate _Right","<Primary>r","object-rotate-right"},
    {"trash","Move to _Trash","Delete","user-trash"},
    {"delete","Delete _Permanently…","<Shift>Delete","edit-delete"},
    {"customise","Edit _Toolbar…","","preferences-system"},
    {"preferences","_Preferences…","<Primary>comma","preferences-system"},
    {"toolbar","_Toolbar","",""},
    {"status","_Status Bar","",""},
    {"gallery","Image _Gallery","F9","view-grid"},
    {"sidebar","Side _Pane","<Primary>F9","sidebar-show"},
    {"fullscreen","_Full Screen","F11","view-fullscreen"},
    {"slides","Slide_show","F5","media-playback-start"},
    {"pause","_Pause Slideshow","p","media-playback-pause"},
    {"in","Zoom _In","plus","zoom-in"},
    {"out","Zoom _Out","minus","zoom-out"},
    {"normal","_Actual Size","<Primary>0","zoom-original"},
    {"fit","_Best Fit","f","zoom-fit-best"},
    {"width","Fit to _Width","w","zoom-fit-best"},
    {"height","Fit to _Height","h","zoom-fit-best"},
    {"reload","_Reload","r","view-refresh"},
    {"previous","_Previous Image","Left","go-previous"},
    {"next","_Next Image","Right","go-next"},
    {"prevpage","Previous _Page","<Primary>Page_Up","go-up"},
    {"nextpage","Next P_age","<Primary>Page_Down","go-down"},
    {"playframes","Play _Frames","<Primary>space","media-playback-start"},
    {"first","_First Image","<Alt>Home","go-first"},
    {"last","_Last Image","<Alt>End","go-last"},
    {"random","_Random Image","<Primary>m","media-playlist-shuffle"},
    {"help","_Keyboard Shortcuts","F1","help-browser"},
    {"about","_About Image Viewer","","help-about"},
    {nullptr,nullptr,nullptr,nullptr}
};
const Action &action(const Text &id) {
    for (auto a=actions;a->id;++a) if (id==a->id) return *a;
    throw std::logic_error("Unknown command");
}
static Text title(const Action &a) {
    Text name=a.title;
    name.erase(std::remove(name.begin(),name.end(),'_'),name.end());
    return name;
}
static bool checkItem(const Text &id) {
    return id=="toolbar"||id=="status"||id=="gallery"||id=="sidebar"||
           id=="fullscreen"||id=="slides"||id=="pause"||id=="playframes"||id=="bookmark";
}
static void connectAction(GtkWidget *w,const char *event,const char *id,Viewer *v) {
    g_object_set_data(G_OBJECT(w),"command",const_cast<char *>(id));
    g_signal_connect(w,event,G_CALLBACK(+[](GtkWidget *sender,Viewer *self) {
        const auto *cmd=static_cast<const char *>(g_object_get_data(G_OBJECT(sender),"command"));
        if (!self->syncing) self->dispatch(cmd);
    }),v);
}
GtkWidget *Viewer::menuItem(GtkWidget *menu,const Text &id,bool primary) {
    if (id=="-") {
        auto *item=gtk_separator_menu_item_new();
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
        return item;
    }
    const auto &a=action(id);
    auto *item=primary && checkItem(id)?gtk_check_menu_item_new_with_mnemonic(a.title):
                                      gtk_menu_item_new_with_mnemonic(a.title);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
    if (primary) {
        menuItems[id]=item;
        if (*a.keys) {
            guint keyval=0;
            GdkModifierType mods{};
            gtk_accelerator_parse(a.keys,&keyval,&mods);
            if (keyval) gtk_widget_add_accelerator(item,"activate",accels,keyval,mods,GTK_ACCEL_VISIBLE);
        }
    }
    connectAction(item,"activate",a.id,this);
    return item;
}

// Draw the standard controls at the current scale in the theme's foreground colour.
// Minimal desktops can advertise icons even when their image loader is missing.
static gboolean drawControl(GtkWidget *widget,cairo_t *cr,gpointer data) {
    const Text id=static_cast<const char *>(data);
    GdkRGBA fg;
    gtk_style_context_get_color(gtk_widget_get_style_context(widget),gtk_widget_get_state_flags(widget),&fg);
    gdk_cairo_set_source_rgba(cr,&fg);
    cairo_translate(cr,gtk_widget_get_allocated_width(widget)/2.,gtk_widget_get_allocated_height(widget)/2.);
    cairo_set_line_width(cr,1.8);
    cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
    auto line=[&](double a,double b,double c,double d) {
        cairo_move_to(cr,a,b); cairo_line_to(cr,c,d);
    };
    if (id=="left" || id=="right") {
        if (id=="left") cairo_scale(cr,-1,1);
        cairo_arc(cr,0,0,6,-0.18,5.17);
        cairo_line_to(cr,5,-4);
        line(4,-8,5,-4);
    } else if (id=="gallery") {
        for (int x : {-7,1}) for (int y : {-7,1})
            cairo_rectangle(cr,x,y,5.6,5.6);
    } else if (id=="sidebar") {
        cairo_rectangle(cr,-7,-6,14,12); line(2,-6,2,6);
    } else if (id=="next" || id=="previous") {
        if (id=="previous") cairo_scale(cr,-1,1);
        line(-2.5,-5,2.5,0); cairo_line_to(cr,-2.5,5);
    } else if (id=="fit" || id=="fullscreen") {
        for (int i=0;i<4;++i) {
            line(3,7,7,7); cairo_line_to(cr,7,3);
            if (id=="fullscreen") line(2,2,6,6);
            cairo_rotate(cr,G_PI_2);
        }
        if (id=="fit") cairo_rectangle(cr,-3.5,-2,7,4);
    } else if (id=="slides") {
        cairo_rectangle(cr,-7,-6,14,10);
        line(-2,-3,2,0); cairo_line_to(cr,-2,2); cairo_close_path(cr);
        line(0,4,0,7); line(-3,7,3,7);
    } else if (id=="normal") {
        cairo_rectangle(cr,-7,-7,14,14);
        line(-2,-2,0,-4); cairo_line_to(cr,0,4); line(-2,4,2,4);
    } else if (id=="open") {
        line(-7,5,-7,-6); cairo_line_to(cr,-2,-6); cairo_line_to(cr,0,-4);
        cairo_line_to(cr,5,-4); cairo_line_to(cr,5,-2);
        line(-7,5,-5,-1); cairo_line_to(cr,8,-1); cairo_line_to(cr,6,5); cairo_close_path(cr);
    } else {
        cairo_arc(cr,-1.5,-1.5,5.5,0,2*G_PI); line(3,3,7,7);
        line(-4,-1.5,1,-1.5);
        if (id=="in") line(-1.5,-4,-1.5,1);
    }
    cairo_stroke(cr);
    return TRUE;
}

void Viewer::buildToolbar() {
    const auto standard=Settings{}.tools;
    auto *children=gtk_container_get_children(GTK_CONTAINER(tools));
    for (auto *i=children;i;i=i->next) gtk_widget_destroy(GTK_WIDGET(i->data));
    g_list_free(children);
    buttons.clear();
    Text previous;
    for (const auto &id:prefs.tools) {
        const auto &a=action(id);
        if (id=="gallery") {
            auto *spacer=row();
            pack(tools,spacer,true);
        } else if (!previous.empty() && (id=="previous" || id=="in" || id=="left" || id=="fullscreen")) {
            auto *sep=gtk_separator_new(GTK_ORIENTATION_VERTICAL);
            margin(sep,5); pack(tools,sep);
        }
        previous=id;
        GtkWidget *button=checkItem(id)?gtk_toggle_button_new():gtk_button_new();
        Text icon=Text(a.icon)+"-symbolic";
        auto *theme=gtk_icon_theme_get_default();
        if (!gtk_icon_theme_has_icon(theme,icon.c_str())) icon=a.icon;
        if (std::find(standard.begin(),standard.end(),id)!=standard.end()) {
            auto *drawing=gtk_drawing_area_new();
            gtk_widget_set_size_request(drawing,20,20);
            g_signal_connect(drawing,"draw",G_CALLBACK(drawControl),const_cast<char *>(a.id));
            auto *contents=row(5);
            pack(contents,drawing);
            if (id=="open") pack(contents,gtk_label_new("Open"));
            gtk_container_add(GTK_CONTAINER(button),contents);
        } else if (!gtk_icon_theme_has_icon(theme,icon.c_str())) gtk_button_set_label(GTK_BUTTON(button),title(a).c_str());
        else {
            gtk_button_set_image(GTK_BUTTON(button),gtk_image_new_from_icon_name(icon.c_str(),GTK_ICON_SIZE_BUTTON));
            gtk_button_set_always_show_image(GTK_BUTTON(button),TRUE);
        }
        gtk_widget_set_can_focus(button,FALSE);
        gtk_button_set_relief(GTK_BUTTON(button),GTK_RELIEF_NONE);
        Text hint=title(a);
        if (*a.keys) {
            guint keyval=0; GdkModifierType mods{};
            gtk_accelerator_parse(a.keys,&keyval,&mods);
            hint+="  ("+consume(gtk_accelerator_get_label(keyval,mods))+")";
        }
        gtk_widget_set_tooltip_text(button,hint.c_str());
        atk_object_set_name(gtk_widget_get_accessible(button),title(a).c_str());
        connectAction(button,"clicked",a.id,this);
        buttons[id]=button;
        pack(tools,button);
    }
    gtk_widget_show_all(tools);
}

void Viewer::build() {
    prefs.load();
    gtk_window_set_title(win(),"Image Viewer");
    gtk_window_set_default_size(win(),864,608);
    gtk_window_set_icon_name(win(),"image-x-generic");
    gtk_window_add_accel_group(win(),accels);
    auto *css=gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,R"css(
        #tools { padding: 3px 7px; border-bottom: 1px solid alpha(@theme_fg_color,.12); }
        #tools button { padding: 4px 7px; margin: 0; min-width: 22px; min-height: 24px; border-radius: 5px; }
        #tools button:checked { color: @theme_selected_fg_color; background: @theme_selected_bg_color; }
        #info { padding: 7px 12px; border-top: 1px solid alpha(@theme_fg_color,.12); }
        #welcome { color: #c0cbd7; background: #101318; }
        #heading { color: #f5f7fa; font-weight: bold; font-size: 19pt; }
        #strip, #guidance { color: #e3ebf4; }
        #landscape { color: #31b8ea; }
        #field { font-size: .88em; opacity: .72; }
        #side { padding: 14px; }
    )css",-1,nullptr);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),GTK_STYLE_PROVIDER(css),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    auto *layout=column();
    gtk_container_add(GTK_CONTAINER(window),layout);
    pack(layout,menus); pack(layout,tools);
    auto group=[&](const char *name,std::initializer_list<Text> ids) {
        auto *root=gtk_menu_item_new_with_mnemonic(name);
        auto *menu=gtk_menu_new();
        gtk_menu_shell_append(GTK_MENU_SHELL(menus),root);
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(root),menu);
        for (auto &id:ids) {
            if (id=="recent" || id=="saved") {
                auto *m=gtk_menu_item_new_with_mnemonic(id=="recent"?"Open _Recent":"Fa_vourites");
                gtk_menu_item_set_submenu(GTK_MENU_ITEM(m),id=="recent"?recentMenu:savedMenu);
                gtk_menu_shell_append(GTK_MENU_SHELL(menu),m);
            } else menuItem(menu,id,true);
        }
    };
    group("_File",{"open","folder","with","recent","saved","-","save","saveas","print","-",
                   "wallpaper","location","properties","bookmark","-","close"});
    group("_Edit",{"undo","redo","-","copy","all","-","horizontal","vertical","left","right","-",
                   "trash","delete","-","customise","preferences"});
    group("_View",{"toolbar","status","gallery","sidebar","-","fullscreen","slides","pause","-",
                   "in","out","normal","fit","width","height","-","reload"});
    group("_Go",{"previous","next","first","last","random","-","prevpage","nextpage","playframes"});
    group("_Help",{"help","about"});
    gtk_menu_attach_to_widget(GTK_MENU(popup),window,nullptr);
    for (auto id:{"previous","next","-","with","location","properties","-","copy","saveas","print",
                  "-","left","right","fit","normal","fullscreen","-","trash"}) menuItem(popup,id,false);
    gtk_widget_show_all(popup);
    gtk_widget_set_name(tools,"tools");
    buildToolbar();
    pack(layout,content,true);
    pack(content,stack,true);
    pack(content,sidebar);
    gtk_widget_set_size_request(sidebar,240,-1);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sidebar),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_widget_set_name(properties,"side");
    gtk_container_add(GTK_CONTAINER(sidebar),properties);
    gtk_widget_set_name(welcome,"welcome");
    auto *start=column(12);
    gtk_widget_set_halign(start,GTK_ALIGN_CENTER);
    gtk_widget_set_valign(start,GTK_ALIGN_CENTER);
    pack(welcome,start,true);
    auto *picture=gtk_image_new_from_icon_name("image-x-generic-symbolic",GTK_ICON_SIZE_DIALOG);
    gtk_image_set_pixel_size(GTK_IMAGE(picture),56);
    gtk_widget_set_name(picture,"landscape");
    pack(start,picture);
    auto *heading=gtk_label_new("Open a picture");
    gtk_widget_set_name(heading,"heading");
    pack(start,heading);
    auto *hint=gtk_label_new("Drop pictures or a folder here, or press Ctrl+O");
    gtk_widget_set_name(hint,"guidance");
    pack(start,hint);
    auto *openButton=gtk_button_new_with_label("Open image");
    gtk_widget_set_halign(openButton,GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(openButton),GTK_STYLE_CLASS_SUGGESTED_ACTION);
    connectAction(openButton,"clicked","open",this);
    pack(start,openButton,false,8);
    gtk_stack_add_named(GTK_STACK(stack),welcome,"welcome");
    gtk_stack_add_named(GTK_STACK(stack),canvas,"picture");
    gtk_widget_set_name(strip,"strip");
    gtk_widget_set_size_request(strip,-1,90);
    pack(layout,strip);
    gtk_widget_set_name(status,"info");
    pack(layout,status);
    gtk_label_set_ellipsize(GTK_LABEL(details),PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_xalign(GTK_LABEL(details),0);
    pack(status,position); pack(status,details,true); pack(status,zoom);
    gtk_widget_add_events(canvas,GDK_SCROLL_MASK|GDK_SMOOTH_SCROLL_MASK|GDK_BUTTON_PRESS_MASK|
        GDK_BUTTON_RELEASE_MASK|GDK_POINTER_MOTION_MASK);
    gtk_widget_add_events(strip,GDK_BUTTON_PRESS_MASK|GDK_SCROLL_MASK|GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(canvas,"draw",G_CALLBACK(+[](GtkWidget *,cairo_t *cr,Viewer *v)->gboolean{
        v->draw(cr); return TRUE;
    }),this);
    g_signal_connect(strip,"draw",G_CALLBACK(+[](GtkWidget *,cairo_t *cr,Viewer *v)->gboolean{
        v->drawStrip(cr); return TRUE;
    }),this);
    g_signal_connect(canvas,"size-allocate",G_CALLBACK(+[](GtkWidget *,GtkAllocation *,Viewer *v){
        v->updateZoom();
    }),this);
    g_signal_connect(strip,"size-allocate",G_CALLBACK(+[](GtkWidget *,GtkAllocation *,Viewer *v){
        v->reveal();
    }),this);
    g_signal_connect(canvas,"event",G_CALLBACK(+[](GtkWidget *,GdkEvent *e,Viewer *v)->gboolean{
        return v->pointer(e);
    }),this);
    g_signal_connect(strip,"event",G_CALLBACK(+[](GtkWidget *,GdkEvent *e,Viewer *v)->gboolean{
        try { return v->stripEvent(e); }
        catch (const std::exception &x) { v->message("Could not select picture",x.what()); return TRUE; }
    }),this);
    g_signal_connect(window,"key-press-event",G_CALLBACK(+[](GtkWidget *,GdkEventKey *e,Viewer *v)->gboolean{
        return v->key(e);
    }),this);
    g_signal_connect(window,"delete-event",G_CALLBACK(+[](GtkWidget *,GdkEvent *,Viewer *v)->gboolean{
        v->dispatch("close"); return TRUE;
    }),this);
    g_signal_connect(window,"destroy",G_CALLBACK(+[](GtkWidget *,Viewer *v){
        v->closing=true; gtk_main_quit();
    }),this);
    gtk_drag_dest_set(stack,GTK_DEST_DEFAULT_ALL,nullptr,0,GDK_ACTION_COPY);
    gtk_drag_dest_add_uri_targets(stack);
    g_signal_connect(stack,"drag-data-received",G_CALLBACK(+[](GtkWidget *,GdkDragContext *,gint,gint,
                                 GtkSelectionData *data,guint,guint,Viewer *v) {
        if (v->busy) return;
        auto **uris=gtk_selection_data_get_uris(data);
        Paths files;
        for (size_t i=0;uris && uris[i];++i) {
            auto path=consume(g_filename_from_uri(uris[i],nullptr,nullptr));
            if (!path.empty()) files.emplace_back(path);
        }
        g_strfreev(uris);
        try { v->open(std::move(files)); }
        catch (const std::exception &e) { v->message("Cannot open selection",e.what()); }
    }),this);
    gtk_widget_show_all(window);
    recentLists();
    update();
    timer=g_timeout_add(40,+[](gpointer data)->gboolean{
        auto &v=*static_cast<Viewer *>(data);
        if (!v.closing && !v.busy) {
            try { v.tick(); }
            catch (const std::exception &e) { v.slideshow(false); v.message("Image Viewer",e.what()); }
        }
        return G_SOURCE_CONTINUE;
    },this);
}
Viewer::~Viewer() {
    if (timer) g_source_remove(timer);
    if (printSettings) g_object_unref(printSettings);
    g_object_unref(accels);
}

int main(int argc,char **argv) {
    bool full=false,show=false,options=true,hideGallery=false,chooseFolder=false;
    Paths files;
    for (int i=1;i<argc;++i) {
        Text arg=argv[i];
        if (options && arg=="--") { options=false; continue; }
        if (options && (arg=="--version" || arg=="-V")) {
            std::cout<<"Image Viewer "<<VIEWER_VERSION<<"\n"; return 0;
        }
        if (options && (arg=="--help" || arg=="-?")) {
            std::cout<<"Usage: image-viewer [--fullscreen] [--slide-show] [--open-folder] [--disable-image-collection] [--] [FILE or FOLDER ...]\n";
            return 0;
        }
        if (options && arg=="--open-folder") chooseFolder=true;
        else if (options && (arg=="--fullscreen" || arg=="-f")) full=true;
        else if (options && (arg=="--slide-show" || arg=="-s" || arg=="--slideshow")) show=true;
        else if (options && (arg=="--disable-image-collection" || arg=="-c")) hideGallery=true;
        else if (options && (arg=="--new-instance" || arg=="-n")) continue;
        else if (options && arg.rfind("-",0)==0) { std::cerr<<"Unknown option "<<arg<<"\n"; return 2; }
        else if (arg.rfind("file:",0)==0) files.emplace_back(consume(g_filename_from_uri(arg.c_str(),nullptr,nullptr)));
        else files.emplace_back(arg);
    }
    gtk_init(nullptr,nullptr);
    g_object_set(gtk_settings_get_default(),"gtk-application-prefer-dark-theme",TRUE,nullptr);
    Viewer v;
    v.build();
    v.transientGallery=hideGallery;
    try { if (!files.empty()) v.open(std::move(files)); }
    catch (const std::exception &e) { v.message("Could not open image",e.what()); }
    if (chooseFolder && v.doc.empty()) v.dispatch("folder");
    if (full) v.full(true);
    if (show && !v.doc.empty()) v.slideshow(true);
    gtk_main();
    return 0;
}

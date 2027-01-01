// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "document.hpp"
#include <gtk/gtk.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <future>
#include <map>
#include <set>
#include <stdexcept>

using Paths=std::vector<Path>;
using Text=std::string;
inline Text consume(char *text) {
    Text result=text?text:"";
    g_free(text);
    return result;
}
inline Text display(const Path &p) { return consume(g_filename_display_name(p.c_str())); }
inline GtkWidget *row(int gap=0) { return gtk_box_new(GTK_ORIENTATION_HORIZONTAL,gap); }
inline GtkWidget *column(int gap=0) { return gtk_box_new(GTK_ORIENTATION_VERTICAL,gap); }
inline void pack(GtkWidget *box,GtkWidget *child,bool expand=false,int pad=0) {
    gtk_box_pack_start(GTK_BOX(box),child,expand,expand,pad);
}
inline void label(GtkWidget *w,const Text &s) { gtk_label_set_text(GTK_LABEL(w),s.c_str()); }
inline void visible(GtkWidget *w,bool show) { gtk_widget_set_visible(w,show); }
inline void margin(GtkWidget *w,int n) {
    gtk_widget_set_margin_start(w,n); gtk_widget_set_margin_end(w,n);
    gtk_widget_set_margin_top(w,n); gtk_widget_set_margin_bottom(w,n);
}
inline Text join(const std::vector<Text> &list, const Text &separator) {
    Text out;
    for (const auto &item:list) { if (!out.empty()) out+=separator; out+=item; }
    return out;
}
struct Settings {
    bool toolbar=true, status=true, gallery=false, sidebar=false, hidden=false, smooth=true;
    bool loop=true, shuffle=false, expand=true, wheel=true, remember=true;
    int seconds=5, transparent=1;
    Text background="#101318", matte="#ffffff";
    std::vector<Text> recent, favourites;
    std::vector<Text> tools={"open","previous","next","out","in","normal","fit",
                             "left","right","fullscreen","slides","gallery","sidebar"};
    void load();
    void store() const;
};
struct Action { const char *id,*title,*keys,*icon; };
extern const Action actions[];
const Action &action(const Text &id);

using Thumb=std::shared_ptr<GdkPixbuf>;
struct ThumbResult { Path file; Thumb thumb; uint64_t epoch; };
struct Viewer {
    GtkWidget *window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWidget *menus=gtk_menu_bar_new(), *tools=row(2), *status=row(12);
    GtkWidget *content=row(), *stack=gtk_stack_new(), *welcome=column(12);
    GtkWidget *canvas=gtk_drawing_area_new(), *strip=gtk_drawing_area_new();
    GtkWidget *sidebar=gtk_scrolled_window_new(nullptr,nullptr), *properties=column(10);
    GtkWidget *position=gtk_label_new(nullptr), *details=gtk_label_new(nullptr), *zoom=gtk_label_new(nullptr);
    GtkWidget *popup=gtk_menu_new(), *recentMenu=gtk_menu_new(), *savedMenu=gtk_menu_new();
    GtkAccelGroup *accels=gtk_accel_group_new();
    std::map<Text,GtkWidget *> menuItems,buttons;
    Settings prefs;
    Document doc;
    Paths paths;
    Path folder;
    size_t index=0, first=0, anchor=0;
    std::set<size_t> marked;
    bool fixedList=false, fullscreen=false, slides=false, paused=false, dragging=false;
    bool syncing=false, busy=false, closing=false, transientGallery=false;
    enum class Zoom { fit, actual, width, height, custom } mode=Zoom::fit;
    double custom=1, dx=0, dy=0, lastX=0, lastY=0;
    gint64 nextSlide=0, nextFrame=0, nextCheck=0;
    bool playFrames=false;
    unsigned frame=0, timer=0;
    std::vector<uint32_t> premultiplied;
    std::map<Path,Thumb> thumbs;
    std::future<ThumbResult> pending;
    uint64_t epoch=0;
    GtkPrintSettings *printSettings=nullptr;
    ~Viewer();
    GtkWindow *win() const { return GTK_WINDOW(window); }
    void build();
    void buildToolbar();
    GtkWidget *menuItem(GtkWidget *menu,const Text &id,bool primary);
    void update();
    void updateZoom();
    void recentLists();
    void updateDetails(GtkWidget *box);
    void message(const Text &title,const Text &body,GtkMessageType type=GTK_MESSAGE_ERROR);
    bool confirm(const Text &title,const Text &body,const char *accept);
    bool leave();
    void request(bool directory);
    void open(Paths selection);
    void install(Document loaded);
    void change(size_t which);
    void step(int delta);
    void reload(bool automatic=false);
    void refreshFrame(bool reset);
    void dispatch(const Text &id);
    bool allowed(const Text &id) const;
    bool key(GdkEventKey *event);
    bool pointer(GdkEvent *event);
    void paintImage(cairo_t *cr, bool smooth);
    void draw(cairo_t *cr);
    void drawStrip(cairo_t *cr);
    void requestThumb();
    bool stripEvent(GdkEvent *event);
    size_t capacity() const;
    void select(size_t which,GdkModifierType state);
    void reveal();
    void fit(Zoom which);
    void magnify(double factor,double x=0,double y=0);
    double scale() const;
    void full(bool enable);
    void slideshow(bool enable);
    void tick();
    void schedule();
    bool save(bool as);
    void batch();
    void removeSelected(bool permanent);
    void copy();
    void print();
    void preferences();
    void editTools();
    void makeDefault(GtkWindow *parent);
    void openWith();
    void showFolder();
    void background();
    void info();
    void help();
};

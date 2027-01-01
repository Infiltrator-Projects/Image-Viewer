// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dialog.hpp"
#include <infiltratr/gadtools/menus.hpp>
#include <atomic>
Colour parseColour(const Text &,Colour fallback);
struct Settings {
    bool toolbar=true, status=true, gallery=false, sidebar=false, hidden=false, smooth=true;
    bool loop=true, shuffle=false, expand=true, wheel=true, remember=true;
    int seconds=5, transparent=1;
    Text background="#101318", matte="#ffffff";
    std::vector<Text> recent, favourites;
    std::vector<Text> tools={"previous","next","out","in","normal","fit",
                             "left","right","fullscreen","slides","gallery","sidebar"};
    void load();
    void store() const;
};
struct Action {
    const char *id;
    const char *title="";
    const char *keys="";
    bool tool=true;
};
extern const Action actions[];

using Thumb=std::shared_ptr<Image>;
struct ThumbResult { Path file; Thumb thumb; uint64_t epoch; };
Path configRoot();
void atomicText(const Path &path,const Text &value);
void viewerLogo(Canvas &,int,int,int);
struct Viewer {
    desktop::Screen screen{desktop::OpenScreen({"image-viewer","ImageViewer",viewerLogo}),desktop::CloseScreen};
    desktop::Display &displayServer=*screen;
    Window window{displayServer,"Image Viewer",912,640};
    Box canvas,strip,side;
    MenuStrip menus;
    ToolBar toolbar;
    Text hover,description,position,zoom,tip;
    Strings recentMenu,savedMenu,toolMenu;
    int menuWidth=0,menuHeight=0,sideOffset=0;
    bool menuFullscreen=false;
    int clickX=0,clickY=0;
    unsigned lastClick=0;
    int64_t hintTime=0;
    bool paint=true;
    Settings prefs;
    Document doc;
    Paths paths;
    Path folder;
    size_t index=0,first=0,anchor=0;
    std::set<size_t> marked;
    bool fixedList=false,fullscreen=false,slides=false,paused=false,dragging=false;
    bool busy=false,closing=false,transientGallery=false;
    enum class Zoom { fit,actual,width,height,custom } mode=Zoom::fit;
    double custom=1,dx=0,dy=0,lastX=0,lastY=0;
    int64_t nextSlide=0,nextFrame=0,nextCheck=0;
    bool playFrames=false;
    unsigned frame=0;
    std::map<Path,Thumb> thumbs;
    std::future<ThumbResult> pending;
    uint64_t epoch=0;
    std::future<Paths> neighbours;
    std::shared_ptr<std::atomic_bool> cancelScan;
    bool scanPending=false;
    Paths candidates;
    void cancelFolder();
    void scanFolder();
    Viewer();
    ~Viewer() {cancelFolder();}
    void run();
    void update();
    void message(const Text &title,const Text &body) {desktop::EasyRequestArgs(window,title,body);paint=true;}
    bool confirm(const Text &title,const Text &body,const char *accept) {
        paint=true; return desktop::EasyRequestArgs(window,title,body,{"_Cancel",accept})==1;
    }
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
    bool active(const Text &id) const;
    void handle(const Event &e);
    void key(const Event &e);
    void draw();
    void syncMenus();
    const MenuEntry &menuEntry(const Text &id) const;
    bool menuEvent(const Event &);
    void popup(const Text &,int,int);
    void dismissMenus();
    void requestThumb();
    size_t capacity() const;
    void select(size_t which,unsigned state);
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
    void makeDefault(Window &parent);
    void openWith();
    void showFolder();
    void background();
    Fields properties() const;
    void info();
    void help();
    void about();
};

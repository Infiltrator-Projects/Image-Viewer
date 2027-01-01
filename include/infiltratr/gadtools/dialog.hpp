// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <infiltratr/gadtools/menus.hpp>
#include <variant>
using desktop::Window;
using desktop::Event;
struct TextEntry {
    Text value;
    bool all=false;
    size_t cursor=0;
    void set(Text s,bool select=false) {value=std::move(s);cursor=value.size();all=select;}
    void draw(Canvas &c,Box b,bool focus,Text hint={}) const;
    bool edit(const Event &e,Window &window);
};
struct Field {
    enum Kind { note,heading,check,input,select,button,file,logo,order } kind;
    Text name,value;
    bool tick=false;
    int choice=0;
    Strings items;
    Box box{};
    std::shared_ptr<Raster> thumbnail;
    Field(Kind type,Text title,Text content={},bool on=false,int position=0,Strings options={}):
        kind(type),name(std::move(title)),value(std::move(content)),tick(on),
        choice(position),items(std::move(options)) {}
    bool interactive() const { return kind!=note && kind!=heading && kind!=logo; }
};
struct Dialog;
struct GadgetAttr {
    enum Name { Checked, Selected, Focused } name;
    int value;
};
struct EntryView {
    const TextEntry &field;
    Canvas &canvas;
    Box box;
    bool focus;
    Text hint{};
};
struct ToolbarView {
    ToolBar &toolbar;
    Canvas &canvas;
    int y;
    const std::vector<ToolButton> &items;
    const Text &hover;
    int alignRight;
};
struct EntryInput {TextEntry &field; Window &window;};
using GadgetView=std::variant<Dialog *,EntryView,ToolbarView>;
using GadgetInput=std::variant<Dialog *,EntryInput>;
extern "C" {
void CreateContext(Dialog &,Strings commands);
int CreateGadgetA(Dialog &,Field field);
void GT_SetGadgetAttrsA(Dialog &,int index,std::initializer_list<GadgetAttr> attrs);
void GT_RefreshWindow(GadgetView);
int GT_FilterIMsg(GadgetInput,const Event &);
Event GT_GetIMsg(desktop::Display &,int timeout);
}
struct Dialog {
    Window win;
    std::vector<Field> fields;
    Strings commands;
    std::vector<Box> buttons;
    Text status;
    int focus=-1,scroll=0,hover=-1,def=0,pressed=-1,earliest=0;
    bool dirty=true,selectAll=false;
    size_t cursor=0;
    bool moved=false;
    int last=-1;
    unsigned lastTime=0;
    static constexpr int pending=-3;
    std::function<bool(int)> activate;
    std::function<bool(const Event&)> intercept;
    std::function<void()> tick;
    Dialog(Window &parent,Text caption,int width,int height,Strings actions={"_Close"}):
        win(parent.display,caption,width,height,parent.id) {CreateContext(*this,std::move(actions));}
    int height(const Field &f) const;
    void draw();
    int filter(const Event &);
    void highlight(int index,bool all=false);
    int run();
    static int present(Window &,const Text &,const Strings &,Strings,int,int,int);
    bool edit(const Event &e);
    int hit(int x,int y) const;
};

inline int Dialog::run() {
    moved=false;last=-1;lastTime=0;
    for(;;) {
        if(tick) tick();
        if(dirty) GT_RefreshWindow(this);
        auto e=GT_GetIMsg(win.display,tick?35:250);
        int result=GT_FilterIMsg(this,e);
        if(result!=pending) return result;
    }
}

inline int Dialog::present(Window &parent,const Text &title,const Strings &lines,Strings commands,int def,int width,int height) {
    Dialog d(parent,title,width,height,std::move(commands));
    for(auto &line:lines) CreateGadgetA(d,{Field::note,"",line});
    d.def=def;
    return d.run();
}
namespace desktop {
extern "C" int EasyRequestArgs(Window &,const Text &,const Text &,Strings commands={"_Close"},
                               int def=0,RequestPresenter presenter=Dialog::present);
}

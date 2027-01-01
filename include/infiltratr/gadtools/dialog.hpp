// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <infiltratr/intuition/window.hpp>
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
    enum Name { Checked, Selected } name;
    int value;
};
extern "C" {
void CreateContext(Dialog &,Strings commands);
int CreateGadgetA(Dialog &,Field field);
void GT_SetGadgetAttrsA(Dialog &,int index,std::initializer_list<GadgetAttr> attrs);
void GT_RefreshWindow(Dialog &);
int GT_FilterIMsg(Dialog &,const Event &);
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
    bool edit(const Event &e);
    int hit(int x,int y) const;
};
extern "C" int ask(Window &parent,const Text &title,const Text &message,Strings commands={"_Close"},int def=0);

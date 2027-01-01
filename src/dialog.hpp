// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "window.hpp"
#include <infiltratr/file_requester_v1.h>
using desktop::Window;
using desktop::Event;
struct Field {
    enum Kind { note,heading,check,input,select,button,file,logo,order } kind;
    Text name,value;
    bool tick=false;
    int choice=0;
    Strings items;
    Box box{};
    std::shared_ptr<Image> thumbnail;
    Field(Kind type,Text title,Text content={},bool on=false,int position=0,Strings options={}):
        kind(type),name(std::move(title)),value(std::move(content)),tick(on),
        choice(position),items(std::move(options)) {}
    bool interactive() const { return kind!=note && kind!=heading && kind!=logo; }
};
struct Dialog {
    Window win;
    std::vector<Field> fields;
    Strings commands;
    std::vector<Box> buttons;
    Text status;
    int focus=-1,scroll=0,hover=-1,def=0,pressed=-1,earliest=0;
    bool dirty=true,selectAll=false;
    size_t cursor=0;
    std::function<bool(int)> activate;
    std::function<bool(const Event&)> intercept;
    std::function<void()> tick;
    Dialog(Window &parent,Text caption,int width,int height,Strings actions={"_Close"}):
        win(parent.display,caption,width,height,parent.id),commands(std::move(actions)){}
    int add(Field f) { fields.push_back(std::move(f));return int(fields.size()-1); }
    int height(const Field &f) const;
    void draw();
    void highlight(int index,bool all=false);
    int run();
    bool edit(const Event &e);
    int hit(int x,int y) const;
};
int ask(Window &parent,const Text &title,const Text &message,Strings commands={"_Close"},int def=0);
Path requestFile(Window &parent,unsigned mode,const Text &title,const Path &directory,bool combined=false,const Text &suggested={});

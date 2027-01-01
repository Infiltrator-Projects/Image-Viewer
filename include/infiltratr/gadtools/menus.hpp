// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <infiltratr/gadtools_v1.h>
#include <infiltratr/intuition_v1.h>
#include <infiltratr/intuition/window.hpp>

struct MenuEntry {
    Text id,label,shortcut,child;
    bool literal=false;
    MenuEntry(Text command,Text caption={},Text keys={},Text submenu={},bool plain=false):
        id(std::move(command)),label(std::move(caption)),shortcut(std::move(keys)),
        child(std::move(submenu)),literal(plain) {}
};
struct MenuGroup {
    Text name;
    std::vector<MenuEntry> entries;
};
struct MenuStrip;
extern "C" bool CreateMenusA(MenuStrip &,std::vector<MenuGroup> groups,int titles,
                             int width,int height,int popupWidth=0);
struct MenuStrip {
    MenuStrip()=default;
    ~MenuStrip()=default;
    MenuStrip(const MenuStrip &)=delete;
    MenuStrip &operator=(const MenuStrip &)=delete;
private:
    struct Model {
        std::vector<MenuGroup> definitions;
        virtual ~Model()=default;
        virtual bool open() const=0;
        virtual int barHeight() const=0;
        virtual void dismiss()=0;
        virtual bool popup(const Text &,int,int)=0;
        virtual void update(const std::function<bool(const Text &)> &,const std::function<bool(const Text &)> &)=0;
        virtual unsigned handle(const desktop::Event &,Text &)=0;
        virtual void paint(Canvas &) const=0;
    };
    struct Data;
    std::shared_ptr<Model> data;
public:
    // The resolved entry is valid until the strip is rebuilt or destroyed.
    const MenuEntry *command(const Text &id) const {
        if(data) for(const auto &group:data->definitions)
            for(const auto &entry:group.entries)
                if(entry.id==id) return &entry;
        return nullptr;
    }
    bool open() const {return data && data->open();}
    int barHeight() const {return data?data->barHeight():0;}
    void dismiss() {if(data) data->dismiss();}
    bool popup(const Text &name,int x,int y) {return data && data->popup(name,x,y);}
    void update(const std::function<bool(const Text &)> &enabled,
                const std::function<bool(const Text &)> &checked) {if(data) data->update(enabled,checked);}
    unsigned handle(const desktop::Event &e,Text &command) {
        if(data) return data->handle(e,command);
        command.clear();return IF_MENU_PASS;
    }
    void paint(Canvas &c) const {if(data) data->paint(c);}
    friend bool CreateMenusA(MenuStrip &,std::vector<MenuGroup>,int,int,int,int);
};

struct ToolButton {
    Text id,label;
    bool symbol,enabled,active;
};
struct ToolBar {
    void draw(Canvas &,int y,const std::vector<ToolButton> &,const Text &hover,int alignRight=-1);
    Text hit(int x,int y) const {
        for(const auto &button:buttons) if(button.first.contains(x,y)) return button.second;
        return {};
    }
    void clear() {buttons.clear();}
private:
    std::vector<std::pair<Box,Text>> buttons;
};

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
    bool open() const;
    int barHeight() const;
    void dismiss();
    bool popup(const Text &name,int x,int y);
    void update(const std::function<bool(const Text &)> &enabled,
                const std::function<bool(const Text &)> &checked);
    unsigned handle(const desktop::Event &,Text &command);
    void paint(Canvas &) const;
private:
    struct Data;
    std::shared_ptr<Data> data;
    friend bool CreateMenusA(MenuStrip &,std::vector<MenuGroup>,int,int,int,int);
};

struct ToolButton {
    Text id,label;
    bool symbol,enabled,active;
};
struct ToolBar {
    void draw(Canvas &,int y,const std::vector<ToolButton> &,const Text &hover,int alignRight=-1);
    Text hit(int x,int y) const;
    void clear() {buttons.clear();}
private:
    std::vector<std::pair<Box,Text>> buttons;
};

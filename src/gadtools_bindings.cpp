// SPDX-License-Identifier: GPL-3.0-or-later
#include <infiltratr/gadtools/dialog.hpp>
#include <infiltratr/gadtools/menus.hpp>

#include <dlfcn.h>

// Resolve the desktop API only when a window needs it. Keep the module loaded
// while its objects, callbacks and menu data can be used by this process.
namespace gadtoolsBindings {
static void *module() {
    static void *const library=[] {
        auto *handle=dlopen("/System/Libraries/gadtools.so",RTLD_NOW|RTLD_LOCAL);
        if(!handle) throw std::runtime_error("Cannot load gadtools.so");
        return handle;
    }();
    return library;
}
template<class F> F resolve(const char *symbol) {
    auto entry=dlsym(module(),symbol);
    if(!entry) throw std::runtime_error(Text("Missing gadtools.so function ")+symbol);
    return reinterpret_cast<F>(entry);
}
}
int ask(Window & a0, const Text & a1, const Text & a2, Strings a3, int a4) {
    static auto call=gadtoolsBindings::resolve<decltype(&ask)>("ask");
    return call(a0, a1, a2, std::move(a3), std::move(a4));
}
void CreateContext(Dialog & a0, Strings a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&CreateContext)>("CreateContext");
    return call(a0, std::move(a1));
}
int CreateGadgetA(Dialog & a0, Field a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&CreateGadgetA)>("CreateGadgetA");
    return call(a0, std::move(a1));
}
void GT_SetGadgetAttrsA(Dialog & a0, int a1, std::initializer_list<GadgetAttr> a2) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_SetGadgetAttrsA)>("GT_SetGadgetAttrsA");
    return call(a0, std::move(a1), std::move(a2));
}
void GT_RefreshWindow(Dialog & a0) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_RefreshWindow)>("GT_RefreshWindow");
    return call(a0);
}
int GT_FilterIMsg(Dialog & a0, const Event & a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_FilterIMsg)>("GT_FilterIMsg");
    return call(a0, a1);
}
bool CreateMenusA(MenuStrip & a0, std::vector<MenuGroup> a1, int a2, int a3, int a4, int a5) {
    static auto call=gadtoolsBindings::resolve<decltype(&CreateMenusA)>("CreateMenusA");
    return call(a0, std::move(a1), std::move(a2), std::move(a3), std::move(a4), std::move(a5));
}
const IfMenuGroupV1 * GetDefaultMenus(int32_t * a0) {
    static auto call=gadtoolsBindings::resolve<decltype(&GetDefaultMenus)>("GetDefaultMenus");
    return call(a0);
}
const IfMenuItemV1 * GetMenuCommand(const char * a0) {
    static auto call=gadtoolsBindings::resolve<decltype(&GetMenuCommand)>("GetMenuCommand");
    return call(a0);
}
extern "C" bool MenuActive(const MenuStrip &self);
bool MenuStrip::open() const {
    static auto call=gadtoolsBindings::resolve<decltype(&MenuActive)>("MenuActive");
    return call(*this);
}
extern "C" int MenuBarHeight(const MenuStrip &self);
int MenuStrip::barHeight() const {
    static auto call=gadtoolsBindings::resolve<decltype(&MenuBarHeight)>("MenuBarHeight");
    return call(*this);
}
extern "C" void DismissMenus(MenuStrip &self);
void MenuStrip::dismiss() {
    static auto call=gadtoolsBindings::resolve<decltype(&DismissMenus)>("DismissMenus");
    return call(*this);
}
extern "C" bool OpenPopupMenu(MenuStrip &self, const Text & a0, int a1, int a2);
bool MenuStrip::popup(const Text & a0, int a1, int a2) {
    static auto call=gadtoolsBindings::resolve<decltype(&OpenPopupMenu)>("OpenPopupMenu");
    return call(*this, a0, std::move(a1), std::move(a2));
}
extern "C" void UpdateMenus(MenuStrip &self, const std::function<bool(const Text &)> & a0, const std::function<bool(const Text &)> & a1);
void MenuStrip::update(const std::function<bool(const Text &)> & a0, const std::function<bool(const Text &)> & a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&UpdateMenus)>("UpdateMenus");
    return call(*this, a0, a1);
}
extern "C" unsigned FilterMenuEvent(MenuStrip &self, const desktop::Event & a0, Text & a1);
unsigned MenuStrip::handle(const desktop::Event & a0, Text & a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&FilterMenuEvent)>("FilterMenuEvent");
    return call(*this, a0, a1);
}
extern "C" void RefreshMenus(const MenuStrip &self, Canvas & a0);
void MenuStrip::paint(Canvas & a0) const {
    static auto call=gadtoolsBindings::resolve<decltype(&RefreshMenus)>("RefreshMenus");
    return call(*this, a0);
}
extern "C" int RunDialog(Dialog &self);
int Dialog::run() {
    static auto call=gadtoolsBindings::resolve<decltype(&RunDialog)>("RunDialog");
    return call(*this);
}
extern "C" void FocusGadget(Dialog &self, int a0, bool a1);
void Dialog::highlight(int a0, bool a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&FocusGadget)>("FocusGadget");
    return call(*this, std::move(a0), std::move(a1));
}
extern "C" void DrawTextEntry(const TextEntry &self, Canvas & a0, Box a1, bool a2, Text a3);
void TextEntry::draw(Canvas & a0, Box a1, bool a2, Text a3) const {
    static auto call=gadtoolsBindings::resolve<decltype(&DrawTextEntry)>("DrawTextEntry");
    return call(*this, a0, std::move(a1), std::move(a2), std::move(a3));
}
extern "C" bool EditTextEntry(TextEntry &self, const Event & a0, Window & a1);
bool TextEntry::edit(const Event & a0, Window & a1) {
    static auto call=gadtoolsBindings::resolve<decltype(&EditTextEntry)>("EditTextEntry");
    return call(*this, a0, a1);
}
extern "C" void DrawToolbar(ToolBar &self, Canvas & a0, int a1, const std::vector<ToolButton> & a2, const Text & a3, int a4);
void ToolBar::draw(Canvas & a0, int a1, const std::vector<ToolButton> & a2, const Text & a3, int a4) {
    static auto call=gadtoolsBindings::resolve<decltype(&DrawToolbar)>("DrawToolbar");
    return call(*this, a0, std::move(a1), a2, a3, std::move(a4));
}
extern "C" Text ToolbarItemAt(const ToolBar &self, int a0, int a1);
Text ToolBar::hit(int a0, int a1) const {
    static auto call=gadtoolsBindings::resolve<decltype(&ToolbarItemAt)>("ToolbarItemAt");
    return call(*this, std::move(a0), std::move(a1));
}

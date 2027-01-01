// SPDX-License-Identifier: GPL-3.0-or-later
#include <infiltratr/gadtools/dialog.hpp>
#include <infiltratr/gadtools/menus.hpp>

#include <dlfcn.h>

// Resolve the desktop API only when a window needs it. Keep the module loaded
// while its objects, callbacks and menu data can be used by this process.
namespace gadtoolsBindings {
static void *module() {
    static void *const library=[] {
        auto *handle=dlopen("/System/Libraries/Interface/GadTools.so",RTLD_NOW|RTLD_LOCAL);
        if(!handle) throw std::runtime_error("Cannot load GadTools.so");
        if(!dlsym(handle,"GT_GetIMsg")) {
            dlclose(handle);
            throw std::runtime_error("Installed gadtools.so has an incompatible interface.");
        }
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
void GT_RefreshWindow(GadgetView view) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_RefreshWindow)>("GT_RefreshWindow");
    call(std::move(view));
}
int GT_FilterIMsg(GadgetInput input,const Event &event) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_FilterIMsg)>("GT_FilterIMsg");
    return call(std::move(input),event);
}
Event GT_GetIMsg(desktop::Display &screen,int timeout) {
    static auto call=gadtoolsBindings::resolve<decltype(&GT_GetIMsg)>("GT_GetIMsg");
    return call(screen,timeout);
}
bool CreateMenusA(MenuStrip & a0, std::vector<MenuGroup> a1, int a2, int a3, int a4, int a5) {
    static auto call=gadtoolsBindings::resolve<decltype(&CreateMenusA)>("CreateMenusA");
    return call(a0, std::move(a1), std::move(a2), std::move(a3), std::move(a4), std::move(a5));
}

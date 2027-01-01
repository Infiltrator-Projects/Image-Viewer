// SPDX-License-Identifier: GPL-3.0-or-later
#include <infiltratr/intuition/window.hpp>
#include <infiltratr/intuition_v1.h>
using namespace desktop;

#include <dlfcn.h>

// Resolve the desktop API only when a window needs it. Keep the module loaded
// while its objects, callbacks and menu data can be used by this process.
namespace intuitionBindings {
static void *module() {
    static void *const library=[] {
        auto *handle=dlopen("/System/Libraries/Interface/Intuition.so",RTLD_NOW|RTLD_LOCAL);
        if(!handle) throw std::runtime_error("Cannot load Intuition.so");
        if(!dlsym(handle,"OpenScreen")) {
            dlclose(handle);
            throw std::runtime_error("Installed intuition.so has an incompatible interface.");
        }
        return handle;
    }();
    return library;
}
template<class F> F resolve(const char *symbol) {
    auto entry=dlsym(module(),symbol);
    if(!entry) throw std::runtime_error(Text("Missing intuition.so function ")+symbol);
    return reinterpret_cast<F>(entry);
}
}
void DrawBorder(Canvas & a0, Box a1, Colour a2) {
    static auto call=intuitionBindings::resolve<decltype(&DrawBorder)>("DrawBorder");
    return call(a0, std::move(a1), std::move(a2));
}
void PrintIText(Canvas & a0, Box a1, const Text & a2, Colour a3, int a4, int a5) {
    static auto call=intuitionBindings::resolve<decltype(&PrintIText)>("PrintIText");
    return call(a0, std::move(a1), a2, std::move(a3), std::move(a4), std::move(a5));
}
void DrawImage(Canvas & a0, Box a1, const Raster & a2, double a3, double a4, double a5, bool a6, int a7, Colour a8) {
    static auto call=intuitionBindings::resolve<decltype(&DrawImage)>("DrawImage");
    return call(a0, std::move(a1), a2, std::move(a3), std::move(a4), std::move(a5), std::move(a6), std::move(a7), std::move(a8));
}
int IntuiTextLength(const Text & a0, int a1, int width, Strings *lines) {
    static auto call=intuitionBindings::resolve<decltype(&IntuiTextLength)>("IntuiTextLength");
    return call(a0,a1,width,lines);
}
desktop::Display *desktop::OpenScreen(WindowStyle options) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::OpenScreen)>("OpenScreen");
    return call(std::move(options));
}
void desktop::CloseScreen(Display *screen) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::CloseScreen)>("CloseScreen");
    call(screen);
}
Id desktop::OpenWindow(Display & a0, const Text & a1, int a2, int a3) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::OpenWindow)>("OpenWindow");
    return call(a0, a1, std::move(a2), std::move(a3));
}
void desktop::CloseWindow(Display & a0, Id a1) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::CloseWindow)>("CloseWindow");
    return call(a0, std::move(a1));
}
Id desktop::Request(Display & a0, Id a1, const Text & a2, int a3, int a4) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::Request)>("Request");
    return call(a0, std::move(a1), a2, std::move(a3), std::move(a4));
}
void desktop::EndRequest(Display & a0, Id a1) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::EndRequest)>("EndRequest");
    return call(a0, std::move(a1));
}
void desktop::SetWindowTitles(Display & a0, Id a1, const Text & a2) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::SetWindowTitles)>("SetWindowTitles");
    return call(a0, std::move(a1), a2);
}
void desktop::WindowLimits(Display & a0, Id a1, int a2, int a3, int a4, int a5) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::WindowLimits)>("WindowLimits");
    return call(a0, std::move(a1), std::move(a2), std::move(a3), std::move(a4), std::move(a5));
}
std::unique_ptr<Canvas> desktop::BeginRefresh(const Window & a0) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::BeginRefresh)>("BeginRefresh");
    return call(a0);
}
void desktop::EndRefresh(const Window & a0, const Canvas & a1) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::EndRefresh)>("EndRefresh");
    return call(a0, a1);
}
bool desktop::DoubleClick(unsigned a0, unsigned a1, unsigned a2) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::DoubleClick)>("DoubleClick");
    return call(std::move(a0), std::move(a1), std::move(a2));
}
bool desktop::ActivateGadget(int & a0, int a1, int a2, bool & a3) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::ActivateGadget)>("ActivateGadget");
    return call(a0, std::move(a1), std::move(a2), a3);
}
int desktop::EasyRequestArgs(Window & a0, const Text & a1, const Text & a2, Strings a3, int a4, RequestPresenter a5) {
    static auto call=intuitionBindings::resolve<decltype(&desktop::EasyRequestArgs)>("EasyRequestArgs");
    return call(a0, a1, a2, std::move(a3), std::move(a4), std::move(a5));
}
int SetMenuStrip(IfMenuStateV1 * a0, uint32_t a1, const IfMenuLayoutV1 * a2) {
    static auto call=intuitionBindings::resolve<decltype(&SetMenuStrip)>("SetMenuStrip");
    return call(a0, std::move(a1), a2);
}
void OnMenu(IfMenuItemV1 * a0) {
    static auto call=intuitionBindings::resolve<decltype(&OnMenu)>("OnMenu");
    return call(a0);
}
void OffMenu(IfMenuItemV1 * a0) {
    static auto call=intuitionBindings::resolve<decltype(&OffMenu)>("OffMenu");
    return call(a0);
}
const IfMenuItemV1 * ItemAddress(const IfMenuLayoutV1 * a0, int32_t a1, int32_t a2) {
    static auto call=intuitionBindings::resolve<decltype(&ItemAddress)>("ItemAddress");
    return call(a0, std::move(a1), std::move(a2));
}

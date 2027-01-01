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
        auto *handle=dlopen("/System/Libraries/intuition.so",RTLD_NOW|RTLD_LOCAL);
        if(!handle) throw std::runtime_error("Cannot load intuition.so");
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
int IntuiTextLength(const Text & a0, int a1) {
    static auto call=intuitionBindings::resolve<decltype(&IntuiTextLength)>("IntuiTextLength");
    return call(a0, std::move(a1));
}
Strings wrap(const Text & a0, int a1, int a2) {
    static auto call=intuitionBindings::resolve<decltype(&wrap)>("wrap");
    return call(a0, a1, a2);
}
Colour parseColour(const Text & a0, Colour a1) {
    static auto call=intuitionBindings::resolve<decltype(&parseColour)>("parseColour");
    return call(a0, std::move(a1));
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
Canvas desktop::BeginRefresh(const Window & a0) {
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
int ShowMenu(IfMenuStateV1 * a0, int32_t a1, int32_t a2, int32_t a3) {
    static auto call=intuitionBindings::resolve<decltype(&ShowMenu)>("ShowMenu");
    return call(a0, std::move(a1), std::move(a2), std::move(a3));
}
uint32_t MenuInput(IfMenuStateV1 * a0, const IfMenuEventV1 * a1, const char ** a2) {
    static auto call=intuitionBindings::resolve<decltype(&MenuInput)>("MenuInput");
    return call(a0, a1, a2);
}
int DrawMenuStrip(const IfMenuStateV1 * a0, const IfMenuCanvasV1 * a1, const IfMenuColoursV1 * a2) {
    static auto call=intuitionBindings::resolve<decltype(&DrawMenuStrip)>("DrawMenuStrip");
    return call(a0, a1, a2);
}
extern "C" void FillBox(Canvas &self, Box a0, Colour a1);
void Canvas::fill(Box a0, Colour a1) {
    static auto call=intuitionBindings::resolve<decltype(&FillBox)>("FillBox");
    return call(*this, std::move(a0), std::move(a1));
}
extern "C" void DrawRoundBox(Canvas &self, Box a0, int a1, Colour a2);
void Canvas::round(Box a0, int a1, Colour a2) {
    static auto call=intuitionBindings::resolve<decltype(&DrawRoundBox)>("DrawRoundBox");
    return call(*this, std::move(a0), std::move(a1), std::move(a2));
}
extern "C" void DrawLine(Canvas &self, double a0, double a1, double a2, double a3, Colour a4, double a5);
void Canvas::line(double a0, double a1, double a2, double a3, Colour a4, double a5) {
    static auto call=intuitionBindings::resolve<decltype(&DrawLine)>("DrawLine");
    return call(*this, std::move(a0), std::move(a1), std::move(a2), std::move(a3), std::move(a4), std::move(a5));
}
extern "C" void DrawCircle(Canvas &self, int a0, int a1, int a2, Colour a3, double a4);
void Canvas::circle(int a0, int a1, int a2, Colour a3, double a4) {
    static auto call=intuitionBindings::resolve<decltype(&DrawCircle)>("DrawCircle");
    return call(*this, std::move(a0), std::move(a1), std::move(a2), std::move(a3), std::move(a4));
}
extern "C" void DrawIcon(Canvas &self, Box a0, const Text & a1, Colour a2);
void Canvas::icon(Box a0, const Text & a1, Colour a2) {
    static auto call=intuitionBindings::resolve<decltype(&DrawIcon)>("DrawIcon");
    return call(*this, std::move(a0), a1, std::move(a2));
}
extern "C" void OpenDisplay(desktop::Display &self);
void desktop::Display::initialise() {
    static auto call=intuitionBindings::resolve<decltype(&OpenDisplay)>("OpenDisplay");
    return call(*this);
}
extern "C" void FullScreen(desktop::Display &self, Id a0, bool a1);
void desktop::Display::fullscreen(Id a0, bool a1) {
    static auto call=intuitionBindings::resolve<decltype(&FullScreen)>("FullScreen");
    return call(*this, std::move(a0), std::move(a1));
}
extern "C" void CopyToClipboard(desktop::Display &self, Id a0, Bytes a1);
void desktop::Display::copy(Id a0, Bytes a1) {
    static auto call=intuitionBindings::resolve<decltype(&CopyToClipboard)>("CopyToClipboard");
    return call(*this, std::move(a0), std::move(a1));
}
extern "C" void PasteFromClipboard(desktop::Display &self, Id a0);
void desktop::Display::paste(Id a0) {
    static auto call=intuitionBindings::resolve<decltype(&PasteFromClipboard)>("PasteFromClipboard");
    return call(*this, std::move(a0));
}
extern "C" Event GetWindowEvent(desktop::Display &self, int a0);
Event desktop::Display::pollEvent(int a0) {
    static auto call=intuitionBindings::resolve<decltype(&GetWindowEvent)>("GetWindowEvent");
    return call(*this, std::move(a0));
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog.hpp"
#include <infiltratr/file_dialog_v1.h>
#include <dlfcn.h>

namespace {
int accepts(void *context,const char *path) noexcept {
    try {return static_cast<ImageProviders*>(context)->accepts(path);}
    catch(...) {return 0;}
}
int preview(void *context,const char *path,uint32_t edge,uint32_t *pixels,uint32_t *width,uint32_t *height) noexcept {
    try {
        if(!edge || !pixels || !width || !height) return 0;
        auto im=static_cast<ImageProviders*>(context)->load(path,edge);
        if(!im.cols || !im.rows || unsigned(im.cols)>edge || unsigned(im.rows)>edge) return 0;
        *width=im.cols;*height=im.rows;
        std::transform(im.pixels.begin(),im.pixels.end(),pixels,[opaque=!im.alpha](uint32_t p){
            return opaque?p|0xff000000u:p;
        });
        return 1;
    } catch(...) {return 0;}
}
}
Path requestFile(Window &parent,unsigned mode,const Text &title,const Path &directory,bool combined,const Text &suggested) {
    static std::shared_ptr<void> lib;
    if(!lib) {
        void *module=dlopen(INFILTRATR_ASL_PATH,RTLD_NOW|RTLD_LOCAL);
        if(module) lib.reset(module,dlclose);
    }
    if(!lib) throw std::runtime_error("The file chooser (asl.so) could not be loaded.");
    auto choose=reinterpret_cast<IfrDialogFnV1>(dlsym(lib.get(),INFILTRATR_ASL_SYMBOL));
    if(!choose) throw std::runtime_error("The file chooser requires FileRequester 0.1.6 or later.");
    ImageProviders providers;
    bool images=mode==IFR_OPEN;
    IfrDialogV1 q{sizeof(q),combined?uint32_t(IFR_OPEN_OR_FOLDER):mode,parent.id,title.c_str(),
                  directory.c_str(),suggested.c_str(),&providers,images?accepts:nullptr,images?preview:nullptr};
    char path[4096]{};
    int result=choose(&q,path,sizeof(path));
    if(result==IFR_CANCELLED) return {};
    if(result!=IFR_OK) throw std::runtime_error("The file chooser could not complete this selection.");
    return path;
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog.hpp"
#include <dlfcn.h>

namespace {
struct Picker {
    Window &parent;
    bool combined;
    Text input;
    Path directory,selected;
    std::exception_ptr failure;
    Picker(Window &win,bool both):parent(win),combined(both){}
    void show(const IfrViewV1 &view,IfrActionV1 &action) {
        if(view.replace_path) {
            int ans=ask(parent,"Replace file","Replace “"+Text(view.replace_path)+"”?",{"_Cancel","_Replace"});
            action.action=ans==1?IFR_REPLACE:IFR_BACK; return;
        }
        const Path root(view.directory);
        if(directory!=root) {directory=root;input.clear();}
        Strings buttons={"_Cancel"};
        if(combined) buttons.push_back("Select _Folder");
        buttons.push_back(Text("_")+view.accept);
        Dialog d(parent,view.title,624,536,buttons);
        d.def=int(buttons.size()-1);
        d.add({Field::note,"",root.string()});
        int inputIndex=d.add({Field::input,"Name or path",input});
        d.highlight(inputIndex,true);
        int up=d.add({Field::button,"_Up one level"});
        int home=d.add({Field::button,"_Home"});
        int hidden=d.add({Field::button,view.show_hidden?"Hide _hidden files":"Show _hidden files"});
        int refresh=d.add({Field::button,"_Refresh"});
        int first=int(d.fields.size());
        ImageProviders providers;
        for(size_t i=0;i<view.count;++i) {
            const auto &item=view.entries[i];
            if(!item.folder && view.mode==IFR_OPEN && !providers.accepts(root/item.name)) continue;
            d.add({Field::file,item.name,std::to_string(i),bool(item.folder)});
        }
        if(view.message && *view.message) d.status=view.message;
        else if(view.mode==IFR_OPEN && providers.empty()) d.status="No image providers are installed.";
        else d.status="Double-click to open    ·    Ctrl+L to enter a path    ·    F5 to refresh";
        std::set<int> attempted;
        std::future<std::shared_ptr<Image>> pending;
        int loading=-1;
        d.tick=[&] {
            if(pending.valid()) {
                if(pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
                d.fields[loading].thumbnail=pending.get();d.dirty=true;
            }
            for(int i=first;i<int(d.fields.size());++i) {
                auto &f=d.fields[i];
                if(f.tick || f.box.bottom()<=12 || f.box.y>d.win.h-75 || !attempted.insert(i).second) continue;
                loading=i;
                pending=std::async(std::launch::async,[path=root/f.name,&providers]() -> std::shared_ptr<Image> {
                    try { return std::make_shared<Image>(providers.load(path,60)); }
                    catch(const std::exception &) {return {};}
                });
                break;
            }
        };
        auto command=[&](int n) {
            if(n==up) action.action=IFR_UP;
            else if(n==home) action.action=IFR_HOME;
            else if(n==hidden) action.action=IFR_HIDDEN;
            else if(n==refresh) action.action=IFR_REFRESH;
            else if(n>=first && n<int(d.fields.size())) {
                action.action=IFR_ACTIVATE; action.row=size_t(std::stoul(d.fields[n].value));
            } else return false;
            return true;
        };
        d.activate=command;
        d.intercept=[&](const Event &e) {
            if(e.kind!=Event::key) return false;
            if(e.has(desktop::ctrl) && e.letter()=='l') {d.highlight(inputIndex,true);return false;}
            if(e.has(desktop::ctrl) && e.letter()=='h') return command(hidden);
            if(e.code==desktop::f5) return command(refresh);
            if(e.has(desktop::alt) && e.code==desktop::up) return command(up);
            return false;
        };
        int result=d.run();
        input=d.fields[inputIndex].value;
        if(result==-2) return;
        if(result<=0) {action.action=IFR_CANCEL;return;}
        if(combined && result==1) {
            auto path=root;
            if(d.focus>=first) {
                if(!d.fields[d.focus].tick) {action.action=IFR_REFRESH;return;}
                path/=d.fields[d.focus].name;
            } else if(!input.empty()) path/=input;
            std::error_code ec;
            if(!fs::is_directory(path,ec)) {
                ask(d.win,"Select Folder","Choose a folder or leave the name empty to use the current folder.");
                action.action=IFR_REFRESH; return;
            }
            selected=fs::canonical(path);
            action.action=IFR_CANCEL; return;
        }
        if(d.focus>=first) {
            if(view.mode==IFR_FOLDER && d.fields[d.focus].tick) input=d.fields[d.focus].name;
            else {command(d.focus);return;}
        }
        action.action=IFR_SUBMIT;action.text=input.c_str();
    }
    static void present(void *ctx,const IfrViewV1 *v,IfrActionV1 *a) noexcept {
        auto &p=*static_cast<Picker*>(ctx);
        try { p.show(*v,*a); }
        catch(...) {p.failure=std::current_exception(); a->action=IFR_CANCEL;}
    }
};
}
Path requestFile(Window &parent,unsigned mode,const Text &title,const Path &directory,bool combined) {
    void *lib=dlopen(INFILTRATR_FILE_REQUESTER_PATH,RTLD_NOW|RTLD_LOCAL);
    if(!lib) {
        ask(parent,"Open image unavailable","FileRequester is unavailable. You can still drop a picture or a folder on the window.");
        return {};
    }
    std::shared_ptr<void> hold(lib,dlclose);
    auto request=reinterpret_cast<IfrRequestFnV1>(dlsym(lib,INFILTRATR_FILE_REQUESTER_SYMBOL));
    if(!request) throw std::runtime_error("FileRequester is incompatible.");
    Picker p(parent,combined);
    char path[4096]{};
    IfrRequestV1 q{sizeof(q),mode,title.c_str(),directory.c_str(),Picker::present,&p};
    int result=request(&q,path,sizeof(path));
    if(p.failure) std::rethrow_exception(p.failure);
    if(result==IFR_CANCELLED) return p.selected;
    if(result!=IFR_OK) throw std::runtime_error("That location could not be opened.");
    return path;
}

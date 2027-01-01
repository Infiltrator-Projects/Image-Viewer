// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include "pictures.hpp"
#include <iterator>
namespace fs=std::filesystem;
namespace {
gint64 frameDelay(uint64_t duration) {
    // A manually started, untimed sequence should still be readable.
    return duration?std::clamp<uint64_t>(duration,20000,60000000):1000000;
}
bool is(const Text &id,std::initializer_list<const char *> choices) {
    return std::find(choices.begin(),choices.end(),id)!=choices.end();
}
std::shared_ptr<infiltratr::requester::OpenFiles> pictures() { return std::make_shared<Pictures>(); }
struct Guard {
    bool &flag, old;
    explicit Guard(bool &value):flag(value),old(value) { flag=true; }
    ~Guard() { flag=old; }
};
}

void Viewer::message(const Text &title,const Text &body,GtkMessageType type) {
    Guard guard(busy);
    auto *d=gtk_message_dialog_new(win(),GTK_DIALOG_MODAL,type,GTK_BUTTONS_CLOSE,"%s",body.c_str());
    gtk_window_set_title(GTK_WINDOW(d),title.c_str());
    gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
}
bool Viewer::confirm(const Text &title,const Text &body,const char *accept) {
    Guard guard(busy);
    auto *d=gtk_message_dialog_new(win(),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_NONE,"%s",body.c_str());
    gtk_window_set_title(GTK_WINDOW(d),title.c_str());
    gtk_dialog_add_buttons(GTK_DIALOG(d),"_Cancel",GTK_RESPONSE_CANCEL,accept,GTK_RESPONSE_ACCEPT,nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_CANCEL);
    auto result=gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return result==GTK_RESPONSE_ACCEPT;
}
bool Viewer::leave() {
    if (!doc.dirty()) return true;
    Guard guard(busy);
    auto *d=gtk_message_dialog_new(win(),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_NONE,
        "Save changes to “%s”?",display(doc.path.filename()).c_str());
    gtk_window_set_title(GTK_WINDOW(d),"Unsaved changes");
    gtk_dialog_add_buttons(GTK_DIALOG(d),"_Discard",GTK_RESPONSE_REJECT,"_Cancel",GTK_RESPONSE_CANCEL,
                           "_Save",GTK_RESPONSE_ACCEPT,nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_ACCEPT);
    int answer=gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return answer==GTK_RESPONSE_REJECT || (answer==GTK_RESPONSE_ACCEPT && save(false));
}
void Viewer::request(bool directory) {
    char path[4096]{};
    const char *start=folder.empty()?g_get_user_special_dir(G_USER_DIRECTORY_PICTURES):folder.c_str();
    int result=infiltratr::request_path(win(),directory?IFR_FOLDER:IFR_OPEN,
        directory?"Open folder":"Open image",start,path,sizeof path,directory?nullptr:pictures);
    if (result==IFR_OK) open({path});
    else if (result!=IFR_CANCELLED)
        message("Open image unavailable",result==IFR_UNAVAILABLE?
                "FileRequester is unavailable. You can still drop a picture here.":
                "The selected path or folder could not be opened.");
}
void Viewer::open(Paths selection) {
    if (selection.empty() || !leave()) return;
    ImageProviders providers;
    if (providers.empty()) throw std::runtime_error("No image providers are installed.");
    Paths list;
    const bool selected=selection.size()>1;
    Path target;
    for (auto &file:selection) {
        file=fs::absolute(file);
        if (fs::is_directory(file)) {
            auto entries=pictures_in(providers,file,prefs.hidden);
            list.insert(list.end(),entries.begin(),entries.end());
        } else if (!selected) {
            target=file;
            try { list=pictures_in(providers,file.parent_path(),prefs.hidden); }
            catch (const std::system_error &) { list.clear(); }
            if (std::find(list.begin(),list.end(),file)==list.end()) list.insert(list.begin(),file);
        } else if (providers.accepts(file)) list.push_back(file);
    }
    if (list.empty()) throw std::runtime_error("No installed provider recognises any pictures here.");
    Document loaded;
    size_t n=target.empty()?0:size_t(std::find(list.begin(),list.end(),target)-list.begin());
    for (;;) {
        try { loaded.open(providers,list[n]); break; }
        catch (const std::runtime_error &) {
            if (!target.empty() || list.size()==1) throw;
            list.erase(list.begin());
        }
    }
    paths=std::move(list);
    index=n; first=0; fixedList=selected;
    ++epoch; thumbs.clear();
    install(std::move(loaded));
}
void Viewer::install(Document loaded) {
    doc=std::move(loaded);
    folder=doc.path.parent_path();
    marked.clear(); anchor=index;
    frame=0;
    // Pages have no frame time. Only timed sequences start automatically.
    playFrames=doc.image.frame && doc.image.duration>0;
    nextFrame=g_get_monotonic_time()+frameDelay(doc.image.duration);
    nextCheck=g_get_monotonic_time()+1000000;
    if (prefs.remember) {
        auto &recent=prefs.recent;
        recent.erase(std::remove(recent.begin(),recent.end(),doc.path.string()),recent.end());
        if (g_utf8_validate(doc.path.c_str(),-1,nullptr)) recent.insert(recent.begin(),doc.path.string());
        if (recent.size()>12) recent.resize(12);
    }
    refreshFrame(true);
    schedule(); reveal(); recentLists(); update();
}
void Viewer::change(size_t which) {
    if (which>=paths.size()) return;
    if (which==index) { marked.clear(); anchor=index; update(); return; }
    const Path target=paths[which];
    if (!leave()) { slideshow(false); return; }
    Document next;
    next.open(ImageProviders(),target);
    auto found=std::find(paths.begin(),paths.end(),target);
    if (found==paths.end()) { paths.push_back(target); index=paths.size()-1; }
    else index=size_t(found-paths.begin());
    install(std::move(next));
}
void Viewer::step(int delta) {
    if (paths.size()<2) return;
    if (delta>0 && index+1==paths.size() && slides && !prefs.loop) { slideshow(false); return; }
    auto next=index;
    for (size_t i=1;i<paths.size();++i) {
        next=delta>0?(next+1)%paths.size():(next?next-1:paths.size()-1);
        try { change(next); return; }
        catch (const std::runtime_error &) {
            if (doc.dirty() || i+1==paths.size()) throw;
        }
    }
}
void Viewer::reload(bool automatic) {
    if (doc.empty() || (automatic && doc.dirty())) return;
    if (!automatic && doc.dirty() && !confirm("Reload picture","Discard your edits and reload from disk?","_Reload")) return;
    Document next;
    ImageProviders providers;
    next.open(providers,doc.path);
    if (!fixedList) {
        auto fresh=pictures_in(providers,folder,prefs.hidden);
        auto here=std::find(fresh.begin(),fresh.end(),doc.path);
        if (here!=fresh.end()) { index=size_t(here-fresh.begin()); paths=std::move(fresh); }
    }
    ++epoch; thumbs.clear(); install(std::move(next));
}
void Viewer::schedule() { nextSlide=g_get_monotonic_time()+gint64(prefs.seconds)*1000000; }
void Viewer::full(bool enable) {
    fullscreen=enable;
    if (enable) gtk_window_fullscreen(win());
    else { slides=paused=false; gtk_window_unfullscreen(win()); }
    update();
}
void Viewer::slideshow(bool enable) {
    if (enable && (doc.empty() || !leave())) return;
    slides=enable; paused=false; schedule();
    full(enable); fit(Zoom::fit);
}
void Viewer::tick() {
    Guard guard(busy);
    auto now=g_get_monotonic_time();
    requestThumb();
    if (doc.empty()) return;
    if (slides && !paused && now>=nextSlide) {
        schedule();
        if (prefs.shuffle && paths.size()>1)
            change((index+g_random_int_range(1,int(paths.size())))%paths.size());
        else if (paths.size()==1 && !prefs.loop) slideshow(false);
        else step(1);
    }
    auto &image=doc.image;
    if (image.frame && playFrames && now>=nextFrame && !paused) {
        frame=(frame+1)%image.frames;
        if (!image.frame(image,frame)) image.frame=nullptr;
        else refreshFrame(false);
        nextFrame=now+frameDelay(image.duration);
    }
    if (now>=nextCheck && !doc.dirty()) {
        nextCheck=now+1000000;
        try {
            if (!doc.original.matches(doc.path)) reload(true);
        } catch (const std::exception &) {
            // Editors can replace a picture in several steps. Leave our pixels visible.
            nextCheck=now+3000000;
            label(details,"File unavailable or changing on disk  ·  "+display(doc.path.filename()));
        }
    }
}

bool Viewer::allowed(const Text &id) const {
    if (is(id,{"open","folder","close","preferences","customise","help","about","status",
               "toolbar","fullscreen","gallery","sidebar"})) return true;
    if (doc.empty()) return false;
    if (id=="undo") return doc.cursor>0;
    if (id=="redo") return doc.cursor<doc.history.size();
    if (id=="save") return doc.dirty();
    if (id=="pause") return slides;
    if (id=="playframes") return bool(doc.image.frame);
    if (id=="prevpage") return doc.image.frame && !playFrames && frame>0;
    if (id=="nextpage") return doc.image.frame && !playFrames && frame+1<doc.image.frames;
    if (is(id,{"horizontal","vertical","left","right"})) return !doc.image.frame && !slides;
    if (is(id,{"first","last","next","previous","random","all"})) return paths.size()>1;
    return true;
}
void Viewer::update() {
    syncing=true;
    auto active=[&](const Text &id) {
        if (id=="toolbar") return prefs.toolbar;
        if (id=="status") return prefs.status;
        if (id=="gallery") return prefs.gallery && !transientGallery;
        if (id=="sidebar") return prefs.sidebar;
        if (id=="fullscreen") return fullscreen;
        if (id=="slides") return slides;
        if (id=="pause") return paused;
        if (id=="playframes") return playFrames;
        return std::find(prefs.favourites.begin(),prefs.favourites.end(),doc.path.string())!=prefs.favourites.end();
    };
    for (const auto &[id,w]:menuItems) {
        gtk_widget_set_sensitive(w,allowed(id));
        if (GTK_IS_CHECK_MENU_ITEM(w)) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(w),active(id));
    }
    for (const auto &[id,w]:buttons) {
        gtk_widget_set_sensitive(w,allowed(id));
        if (GTK_IS_TOGGLE_BUTTON(w)) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w),active(id));
    }
    syncing=false;
    visible(menus,!fullscreen);
    visible(tools,prefs.toolbar && !fullscreen);
    visible(status,prefs.status && !fullscreen && !doc.empty());
    visible(sidebar,prefs.sidebar && !fullscreen && !doc.empty());
    visible(strip,prefs.gallery && !transientGallery && !fullscreen && !doc.empty());
    gtk_stack_set_visible_child(GTK_STACK(stack),doc.empty()?welcome:canvas);
    Text title="Image Viewer";
    if (!doc.empty()) {
        auto &im=doc.image;
        const Text name=display(doc.path.filename());
        title+=" — "+name+(doc.dirty()?" *":"");
        if (im.frame && !playFrames)
            title+=" — Page "+std::to_string(frame+1)+" of "+std::to_string(im.frames);
        label(position,std::to_string(index+1)+" / "+std::to_string(paths.size()));
        Text description=im.name+"  ·  "+std::to_string(im.cols)+" × "+std::to_string(im.rows)+"  ·  "+name;
        if (marked.size()>1) description=std::to_string(marked.size())+" selected  ·  "+description;
        label(details,description);
        if (prefs.sidebar) updateDetails(properties);
    }
    gtk_window_set_title(win(),title.c_str());
    gtk_widget_queue_draw(canvas); gtk_widget_queue_draw(strip);
    updateZoom();
}
void Viewer::dispatch(const Text &id) {
    if (busy || closing || syncing || !allowed(id)) { if (!busy && !closing && !syncing) update(); return; }
    Guard guard(busy);
    try {
        if (id=="open" || id=="folder") request(id=="folder");
        else if (id=="close") {
            if (leave()) { prefs.store(); gtk_widget_destroy(window); return; }
        } else if (id=="next" || id=="previous") step(id=="next"?1:-1);
        else if (id=="playframes") {
            playFrames=!playFrames;
            nextFrame=g_get_monotonic_time()+frameDelay(doc.image.duration);
        } else if (id=="prevpage" || id=="nextpage") {
            const unsigned page=id=="nextpage"?frame+1:frame-1;
            if (!doc.image.frame(doc.image,page)) throw std::runtime_error("This page could not be displayed.");
            frame=page;
            refreshFrame(false);
        } else if (id=="first") change(0);
        else if (id=="last") change(paths.size()-1);
        else if (id=="random") change((index+g_random_int_range(1,int(paths.size())))%paths.size());
        else if (id=="reload") reload();
        else if (id=="in" || id=="out") magnify(id=="in"?1.25:.8);
        else if (id=="normal") fit(Zoom::actual);
        else if (id=="fit") fit(Zoom::fit);
        else if (id=="width" || id=="height") fit(id=="width"?Zoom::width:Zoom::height);
        else if (id=="fullscreen") full(!fullscreen);
        else if (id=="slides") slideshow(!slides);
        else if (id=="pause") { paused=!paused; schedule(); }
        else if (id=="all") {
            for (size_t i=0;i<paths.size();++i) marked.insert(i);
            prefs.gallery=true; transientGallery=false;
        } else if (is(id,{"undo","redo","left","right","vertical","horizontal"})) {
            if (id=="undo") doc.undo();
            else if (id=="redo") doc.redo();
            else doc.edit(id=="left"?Edit::counterclockwise:id=="right"?Edit::clockwise:
                          id=="vertical"?Edit::vertical:Edit::horizontal);
            refreshFrame(true);
        } else if (id=="saveas" && marked.size()>1) batch();
        else if (id=="save" || id=="saveas") save(id=="saveas");
        else if (id=="copy") copy();
        else if (id=="print") print();
        else if (id=="location") showFolder();
        else if (id=="with") openWith();
        else if (id=="wallpaper") background();
        else if (id=="properties") info();
        else if (id=="favourite" || id=="bookmark") {
            auto &list=prefs.favourites;
            auto it=std::find(list.begin(),list.end(),doc.path.string());
            if (it==list.end()) list.push_back(doc.path.string()); else list.erase(it);
            recentLists(); prefs.store();
        } else if (id=="trash" || id=="delete") removeSelected(id=="delete");
        else if (id=="preferences") preferences();
        else if (id=="customise") editTools();
        else if (id=="help") help();
        else if (id=="about") gtk_show_about_dialog(win(),"program-name","Infiltrator Image Viewer",
            "version",VIEWER_VERSION,"logo-icon-name","image-x-generic",
            "comments","View pictures with the installed InfiltratorOS image providers.",
            "license-type",GTK_LICENSE_GPL_3_0,nullptr);
        else {
            if (id=="toolbar") prefs.toolbar=!prefs.toolbar;
            if (id=="status") prefs.status=!prefs.status;
            if (id=="gallery") {
                prefs.gallery=transientGallery || !prefs.gallery;
                transientGallery=false;
                if (!prefs.gallery) marked.clear();
                reveal();
            }
            if (id=="sidebar") prefs.sidebar=!prefs.sidebar;
            prefs.store();
        }
    } catch (const std::exception &error) {
        if (slides) slideshow(false);
        message("Image Viewer",error.what());
    }
    if (!closing) update();
}

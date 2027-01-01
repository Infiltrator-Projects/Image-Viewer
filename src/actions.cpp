// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <random>
#include <iterator>
namespace {
int64_t frameDelay(uint64_t duration) {
    // A manually started, untimed sequence should still be readable.
    return duration?std::clamp<uint64_t>(duration,20000,60000000):1000000;
}
bool is(const Text &id,std::initializer_list<const char *> choices) {
    return std::find(choices.begin(),choices.end(),id)!=choices.end();
}

size_t randomOther(size_t total) {
    static std::mt19937 engine(std::random_device{}());
    return std::uniform_int_distribution<size_t>(1,total-1)(engine);
}
struct Guard {
    bool &flag, old;
    explicit Guard(bool &value):flag(value),old(value) { flag=true; }
    ~Guard() { flag=old; }
};
}


bool Viewer::leave() {
    if(!doc.dirty()) return true;
    int response=desktop::EasyRequestArgs(window,"Unsaved changes","Save changes to “"+display(doc.path.filename())+"”?",
                     {"_Discard","_Cancel","_Save"},2);
    paint=true;
    return response==0 || (response==2 && save(false));
}
void Viewer::request(bool directory) {
    auto start=folder.empty()?Path(env("HOME","/")):folder;
    if(folder.empty() && fs::is_directory(start/"Pictures")) start/="Pictures";
    auto p=requestFile(window,directory?ASL_FOLDER:ASL_OPEN,directory?"Open folder":"Open image",start,!directory);
    if(!p.empty()) open({p});
}
void Viewer::cancelFolder() {
    if(cancelScan) cancelScan->store(true,std::memory_order_relaxed);
    scanPending=false;
    candidates.clear();
}
void Viewer::scanFolder() {
    // A new drop cancels the old work. Never wait on the UI thread for an
    // earlier directory walk or let it change the current document.
    if(neighbours.valid()) {
        if(neighbours.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        auto found=neighbours.get();
        if(!cancelScan->load() && !doc.empty() && !found.empty()) {
            auto pos=std::find(found.begin(),found.end(),doc.path);
            if(pos==found.end()) {found.insert(found.begin(),doc.path);index=0;}
            else index=size_t(pos-found.begin());
            paths=std::move(found);
            first=0;anchor=index;marked.clear();
            reveal();update();
        }
        cancelScan.reset();
    }
    if(!scanPending || doc.empty()) return;
    scanPending=false;
    cancelScan=std::make_shared<std::atomic_bool>(false);
    neighbours=std::async(std::launch::async,[stop=cancelScan,current=doc.path,dir=folder,
                          hidden=prefs.hidden,items=std::move(candidates)]() mutable -> Paths {
        try {
            if(items.empty()) items=folder_entries(dir,hidden,stop.get());
            if(stop->load()) return {};
            ImageProviders providers;
            Paths result;
            result.reserve(items.size());
            for(auto &file:items) {
                if(stop->load(std::memory_order_relaxed)) return {};
                if(file==current || providers.accepts(file)) result.push_back(std::move(file));
            }
            return result;
        } catch(const std::system_error &) {
            // A file can be readable even when listing its parent is denied.
            return {};
        }
    });
}
void Viewer::open(Paths selection) {
    if(selection.empty() || !leave()) return;
    ImageProviders providers;
    if(providers.empty()) throw std::runtime_error("No image providers are installed.");
    const bool multiple=selection.size()>1;
    Paths list;
    bool singleFile=false;
    for(auto &file:selection) {
        file=fs::absolute(file);
        if(fs::is_directory(file)) {
            auto entries=folder_entries(file,prefs.hidden);
            list.insert(list.end(),std::make_move_iterator(entries.begin()),std::make_move_iterator(entries.end()));
        } else {
            singleFile=!multiple;
            list.push_back(file);
        }
    }

    Document loaded;
    size_t firstImage=0;
    for(;firstImage<list.size();++firstImage) {
        try {loaded.open(providers,list[firstImage]);break;}
        catch(const std::runtime_error &) {if(singleFile) throw;}
    }
    if(loaded.empty()) throw std::runtime_error("No installed provider recognises any pictures here.");

    cancelFolder();
    paths={loaded.path};index=first=0;fixedList=multiple;
    ++epoch;thumbs.clear();
    install(std::move(loaded));
    // Display a named file immediately. When opening a folder or group,
    // keep the existing natural order and skip any unreadable leading files.
    if(singleFile) scanPending=true;
    else if(firstImage+1<list.size()) {
        list.erase(list.begin(),list.begin()+firstImage);
        candidates=std::move(list);
        scanPending=true;
    }
}
void Viewer::install(Document loaded) {
    doc=std::move(loaded);
    sideOffset=0; folder=doc.path.parent_path();
    marked.clear(); anchor=index;
    frame=0;
    // Pages have no frame time. Only timed sequences start automatically.
    playFrames=doc.image.frame && doc.image.duration>0;
    nextFrame=nowUs()+frameDelay(doc.image.duration);
    nextCheck=nowUs()+1000000;
    if (prefs.remember) {
        auto &recent=prefs.recent;
        recent.erase(std::remove(recent.begin(),recent.end(),doc.path.string()),recent.end());
        recent.insert(recent.begin(),doc.path.string());
        if (recent.size()>12) recent.resize(12);
    }
    refreshFrame(true);
    schedule(); reveal(); update();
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
    cancelFolder();
    ++epoch; thumbs.clear(); install(std::move(next));
}
void Viewer::schedule() { nextSlide=nowUs()+int64_t(prefs.seconds)*1000000; }
void Viewer::full(bool enable) {
    fullscreen=enable;
    if (!enable) slides=paused=false;
    displayServer.fullscreen(window.id,enable);
    update();
}
void Viewer::slideshow(bool enable) {
    if (enable && (doc.empty() || !leave())) return;
    slides=enable; paused=false; schedule();
    full(enable); fit(Zoom::fit);
}
void Viewer::tick() {
    Guard guard(busy);
    auto now=nowUs();
    scanFolder();
    requestThumb();
    if (doc.empty()) return;
    if (slides && !paused && now>=nextSlide && !scanPending && !neighbours.valid()) {
        schedule();
        if (prefs.shuffle && paths.size()>1)
            change((index+randomOther(paths.size()))%paths.size());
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
            description="File unavailable or changing on disk  ·  "+display(doc.path.filename()); paint=true;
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

bool Viewer::active(const Text &id) const {
    if (id=="toolbar") return prefs.toolbar;
    if (id=="status") return prefs.status;
    if (id=="gallery") return prefs.gallery && !transientGallery;
    if (id=="sidebar") return prefs.sidebar;
    if (id=="fullscreen") return fullscreen;
    if (id=="slides") return slides;
    if (id=="pause") return paused;
    if (id=="playframes") return playFrames;
    return id=="bookmark" && std::find(prefs.favourites.begin(),prefs.favourites.end(),doc.path.string())!=prefs.favourites.end();
}
void Viewer::update() {
    paint=true;
    Text title="Image Viewer";
    if(!doc.empty()) {
        auto &im=doc.image;
        Text name=display(doc.path.filename());
        title+=" — "+name+(doc.dirty()?" *":"");
        if(im.frame && !playFrames)
            title+=" — Page "+std::to_string(frame+1)+" of "+std::to_string(im.frames);
        position=std::to_string(index+1)+" / "+std::to_string(paths.size());
        description=im.name+"  ·  "+std::to_string(im.cols)+" × "+std::to_string(im.rows)+"  ·  "+name;
        if(marked.size()>1) description=std::to_string(marked.size())+" selected  ·  "+description;
    }
    window.title(title);
}
void Viewer::dispatch(const Text &id) {
    if (busy || closing || !allowed(id)) return;
    Guard guard(busy);
    try {
        if (id=="open" || id=="folder") request(id=="folder");
        else if (id=="close") {
            if (leave()) { closing=true; prefs.store(); return; }
        } else if (id=="next" || id=="previous") step(id=="next"?1:-1);
        else if (id=="playframes") {
            playFrames=!playFrames;
            nextFrame=nowUs()+frameDelay(doc.image.duration);
        } else if (id=="prevpage" || id=="nextpage") {
            const unsigned page=id=="nextpage"?frame+1:frame-1;
            if (!doc.image.frame(doc.image,page)) throw std::runtime_error("This page could not be displayed.");
            frame=page;
            refreshFrame(false);
        } else if (id=="first") change(0);
        else if (id=="last") change(paths.size()-1);
        else if (id=="random") change((index+randomOther(paths.size()))%paths.size());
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
            prefs.store();
        } else if (id=="trash" || id=="delete") removeSelected(id=="delete");
        else if (id=="preferences") preferences();
        else if (id=="customise") editTools();
        else if (id=="help") help();
        else if (id=="about") about();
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

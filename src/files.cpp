// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <iomanip>
#include <fcntl.h>
#include <sstream>
#include <ctime>
bool Viewer::save(bool as) {
    ImageProviders providers;
    if (doc.dirty() && !providers.writes(doc.image.module)) as=true;
    const auto formats=providers.extensions(true);
    if (doc.dirty() && formats.empty())
        throw std::runtime_error("No installed image provider can save edits. The original is unchanged.");
    Path target=doc.path;
    if (as) {
        Text title=formats.empty()?"Save a copy":"Save As — "+join(formats,", ");
        target=requestFile(window,ASL_SAVE_AS,title,folder,false,doc.path.filename().string());
        if (target.empty()) return false;
    }
    const bool same=target==doc.path;
    const auto before=same?doc.original:Identity(target);
    const auto output=same || !target.has_extension()?doc.image.module:providers.format(target.extension());
    const bool converting=doc.dirty() || output!=doc.image.module;
    if (same && !doc.dirty()) return true;
    if (converting && !providers.writes(output))
        throw std::runtime_error("Choose a writable extension. Installed writers support "+join(formats,", ")+".");
    if (converting && (before.present || doc.image.frames>1 || doc.image.depth>8 || doc.image.alpha ||
                        !doc.image.tags.empty())) {
        Text body=(before.present?"Replace “"+display(target.filename())+"”?":"Save the displayed picture?");
        body+="\n\nSaving writes the displayed page as 8-bit pixels. Editable shapes and metadata are omitted. "
              "Lossy formats may change colours, "
              "and a format without transparency will flatten transparent pixels.";
        if (!confirm("Save picture",body,before.present?"_Replace":"_Save")) return false;
    }
    doc.save(providers,target,before);
    Document next;
    next.open(providers,target);
    if (fixedList || target.parent_path()!=folder) {
        if (!fixedList) { paths={target}; index=0; }
        else {
            auto found=std::find(paths.begin(),paths.end(),target);
            if (found==paths.end()) { paths.push_back(target); index=paths.size()-1; }
            else index=size_t(found-paths.begin());
        }
    } else if (!same) {
        try { paths=pictures_in(providers,folder,prefs.hidden); }
        catch (const std::system_error &) { paths.clear(); }
        auto it=std::find(paths.begin(),paths.end(),target);
        index=size_t(it-paths.begin());
        if (it==paths.end()) paths.push_back(target);
    }
    if(!same) cancelFolder();
    thumbs.erase(target); ++epoch;
    install(std::move(next));
    return true;
}
void Viewer::batch() {
    // A numbered export never renames, removes or overwrites any input.
    if (doc.dirty()) throw std::runtime_error("Save or undo the current edit before exporting a group.");
    auto dir=requestFile(window,ASL_FOLDER,"Choose a destination for the selected pictures",folder);
    if (dir.empty()) return;
    ImageProviders providers;
    Dialog dialog(window,"Save selected pictures",484,308,{"_Cancel","_Save copies"});
    dialog.def=1;
    CreateGadgetA(dialog,{Field::note,"",std::to_string(marked.size())+" pictures   ·   "+display(dir)});
    int prefix=CreateGadgetA(dialog,{Field::input,"Filename prefix","Picture "});
    int start=CreateGadgetA(dialog,{Field::input,"Start numbering at","1"});
    Strings formats{"Original files including metadata"};
    auto ext=providers.extensions(true);
    for(auto &e:ext) formats.push_back("Convert to ."+e);
    int type=CreateGadgetA(dialog,{Field::select,"File format","",false,0,formats});
    CreateGadgetA(dialog,{Field::note,"","Converted copies contain only the displayed pixels."});
    GT_SetGadgetAttrsA(dialog,prefix,{{GadgetAttr::Focused,1}});
    if(dialog.run()!=1) return;
    Text pre=dialog.fields[prefix].value;
    int n=number(dialog.fields[start].value,-1);
    if(n<0 || n>999999) throw std::runtime_error("Choose a number from 0 to 999999.");
    int choice=dialog.fields[type].choice;
    Text format=choice?ext.at(choice-1):"original";
    if (pre.find('/')!=Text::npos) throw std::runtime_error("Use a prefix without a directory separator.");
    std::vector<std::pair<Path,Path>> jobs;
    for (auto i:marked) {
        const auto &source=paths.at(i);
        std::ostringstream basename;
        basename<<pre<<std::setw(4)<<std::setfill('0')<<n++;
        auto dest=dir/(basename.str()+(format=="original"?source.extension().string():"."+format));
        if (Identity(dest).present) throw std::runtime_error("Already exists — "+display(dest));
        jobs.emplace_back(source,dest);
    }
    size_t done=0;
    try {
        for (auto &job:jobs) {
            Document photo;
            photo.open(providers,job.first);
            photo.save(providers,job.second,Identity(),format=="original");
            ++done;
        }
    } catch (const std::exception &e) {
        throw std::runtime_error(std::to_string(done)+" copies saved before the error. "+e.what());
    }
    marked.clear();
    if (!fixedList && dir==folder) reload();
    message("Export complete",std::to_string(done)+" pictures saved in "+display(dir));
}

void Viewer::copy() {
    ImageProviders providers;
    auto png=providers.format("png");
    if(!providers.writes(png)) throw std::runtime_error("Copy Image requires the PNG provider.");
    Bytes buffer;
    InfiltratrFileSinkV1 sink{&buffer,[](void *ctx,uint64_t offset,const void *data,size_t count)->int32_t{
        auto &b=*static_cast<Bytes *>(ctx);
        constexpr size_t limit=512u*1024*1024;
        if(offset>limit || count>limit-offset) return INFILTRATR_FILE_LIMIT;
        try {
            if(b.size()<offset+count) b.resize(offset+count);
            if(count) std::memcpy(b.data()+offset,data,count);
            return 0;
        } catch(...) {return INFILTRATR_FILE_LIMIT;}
    },nullptr};
    providers.encode(png,doc.image,sink);
    if(buffer.empty()) throw std::runtime_error("Cannot copy this image.");
    displayServer.copy(window.id,std::move(buffer));
}

namespace {
void toTrash(const Path &source,const Identity &id) {
    const Path trash=Path(env("XDG_DATA_HOME",env("HOME")+"/.local/share"))/"Trash";
    for(auto &p:{trash,trash/"info",trash/"files"}) {
        fs::create_directories(p);
        Identity dir(p);
        if(!dir.present || !S_ISDIR(dir.st.st_mode) || dir.st.st_uid!=geteuid())
            throw std::runtime_error("The Trash folder is unavailable.");
    }
    std::time_t t=std::time(nullptr);
    std::tm tm{};
    localtime_r(&t,&tm);
    std::ostringstream info;
    info<<"[Trash Info]\nPath="<<encodePath(source.string())<<"\nDeletionDate="<<std::put_time(&tm,"%Y-%m-%dT%H:%M:%S")<<'\n';
    auto bytes=info.str();
    for(unsigned i=0;i<10000;++i) {
        Text name=source.filename().string();
        if(i) name+="."+std::to_string(i);
        auto meta=trash/"info"/(name+".trashinfo"),dest=trash/"files"/name;
        int fd=::open(meta.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
        if(fd<0) {
            if(errno==EEXIST) continue;
            throw std::system_error(errno,std::generic_category(),"Cannot create Trash information");
        }
        bool ok=write(fd,bytes.data(),bytes.size())==ssize_t(bytes.size()) && !fsync(fd);
        if(close(fd) || !ok) {
            unlink(meta.c_str());
            throw std::runtime_error("Could not record the original location.");
        }
        try {
            if(!id.matches(source)) throw std::runtime_error("The picture changed on disk.");
            if(!renameat2(AT_FDCWD,source.c_str(),AT_FDCWD,dest.c_str(),RENAME_NOREPLACE)) return;
            if(errno!=EEXIST) throw std::system_error(errno,std::generic_category(),"Cannot move this file to Trash");
        } catch(...) {unlink(meta.c_str());throw;}
        unlink(meta.c_str());
    }
    throw std::runtime_error("Cannot allocate a name in Trash.");
}
}
void Viewer::removeSelected(bool permanent) {
    if (doc.dirty()) throw std::runtime_error("Save or undo your edits first.");
    const auto targets=marked.empty()?std::set<size_t>{index}:marked;
    std::vector<std::pair<Path,Identity>> files;
    for (size_t i:targets) {
        auto &path=paths.at(i);
        files.emplace_back(path,path==doc.path?doc.original:Identity(path));
    }
    Text names=files.size()==1?"“"+display(files[0].first.filename())+"”":std::to_string(files.size())+" selected pictures";
    Text prompt=permanent?"Permanently delete "+names+"? This cannot be undone.":"Move "+names+" to Trash?";
    if (!confirm(permanent?"Delete pictures":"Move to Trash",prompt,permanent?"_Delete permanently":"_Move to Trash")) return;
    Text reason;
    for (auto &[path,identity]:files) {
        if (!identity.present || !S_ISREG(identity.st.st_mode) || !identity.matches(path)) {
            reason="A selected file was changed, missing or linked."; break;
        }
        try {
            if(permanent) {
                if(unlink(path.c_str())) throw std::system_error(errno,std::generic_category(),"Cannot delete this file");
            } else toTrash(path,identity);
        } catch(const std::exception &error) {reason=error.what();break;}
        auto &fav=prefs.favourites;
        fav.erase(std::remove(fav.begin(),fav.end(),path.string()),fav.end());
        paths.erase(std::remove(paths.begin(),paths.end(),path),paths.end());
        auto &recent=prefs.recent;
        recent.erase(std::remove(recent.begin(),recent.end(),path.string()),recent.end());
        thumbs.erase(path);
    }
    cancelFolder();
    ++epoch; marked.clear();
    const auto at=std::find(paths.begin(),paths.end(),doc.path);
    if (at==paths.end()) {
        doc=Document{};
        playFrames=false;
        first=0;
        index=paths.empty()?0:std::min(index,paths.size()-1);
        while (!paths.empty()) {
            Document next;
            try { next.open(ImageProviders(),paths[index]); }
            catch (const std::exception &) { paths.erase(paths.begin()+index); index=0; continue; }
            install(std::move(next)); break;
        }
        if (paths.empty()) { if (slides) slideshow(false); }
    } else index=size_t(at-paths.begin());
    anchor=index; reveal(); prefs.store();
    if (!reason.empty()) throw std::runtime_error(reason);
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <cstdio>

Colour parseColour(const Text &s,Colour fallback) {
    unsigned r,g,b;
    if(s.size()==7 && s[0]=='#' && s.find_first_not_of("0123456789abcdefABCDEF",1)==Text::npos)
        return std::stoul(s.substr(1),nullptr,16);
    if(std::sscanf(s.c_str(),"rgb(%3u,%3u,%3u)",&r,&g,&b)==3 && r<256 && g<256 && b<256)
        return r<<16|g<<8|b;
    return fallback;
}

#include <ctime>
#include <iomanip>
#include <fcntl.h>

Path configRoot() { return Path(env("XDG_CONFIG_HOME",env("HOME")+"/.config")); }
void atomicText(const Path &dest,const Text &value) {
    fs::create_directories(dest.parent_path());
    Text tmp=(dest.parent_path()/".image-viewer-XXXXXX").string();
    int fd=mkostemp(tmp.data(),O_CLOEXEC);
    if(fd<0) throw std::system_error(errno,std::generic_category(),"Cannot create the file");
    size_t n=0;
    while(n<value.size()) {
        ssize_t amount=write(fd,value.data()+n,value.size()-n);
        if(amount<0 && errno==EINTR) continue;
        if(amount<=0) break;
        n+=size_t(amount);
    }
    bool good=n==value.size() && !fsync(fd);
    if(close(fd) || !good || rename(tmp.c_str(),dest.c_str())) {
        int reason=errno;unlink(tmp.c_str());
        throw std::system_error(reason?reason:EIO,std::generic_category(),"Cannot save "+dest.string());
    }
}
namespace {
Path settingsPath() {return configRoot()/"infiltrator"/"image-viewer.ini";}
constexpr auto group="Image Viewer";
struct Option { const char *name; bool Settings::*member; };
const Option options[]={
    {"Toolbar",&Settings::toolbar},{"Status",&Settings::status},{"Gallery",&Settings::gallery},
    {"Sidebar",&Settings::sidebar},{"Show hidden pictures",&Settings::hidden},
    {"Smooth scaled pictures",&Settings::smooth},{"Mouse wheel zooms instead of browsing",&Settings::wheel},
    {"Remember recent pictures",&Settings::remember},{"Repeat slideshow",&Settings::loop},
    {"Shuffle pictures",&Settings::shuffle},{"Enlarge small pictures during a slideshow",&Settings::expand}
};
Strings parseList(const Text &s) {
    Strings items;Text current;
    bool escape=false;
    for(char ch:s) {
        if(escape) {current+=ch=='n'?'\n':ch=='r'?'\r':ch=='t'?'\t':ch=='s'?' ':ch;escape=false;}
        else if(ch=='\\') escape=true;
        else if(ch==';') {if(!current.empty()) items.push_back(current);current.clear();}
        else current+=ch;
    }
    if(!current.empty()) items.push_back(current);
    return items;
}
Text makeList(const Strings &items) {
    Text out;
    for(auto &item:items) {
        for(char ch:item) {
            if(ch=='\n') out+="\\n";
            else if(ch=='\r') out+="\\r";
            else {if(ch=='\\' || ch==';') out+='\\';out+=ch;}
        }
        out+=';';
    }
    return out;
}
bool validColour(const Text &s) {
    return parseColour(s,0x1000000)<0x1000000;
}
}
void Settings::load() {
    std::ifstream f(settingsPath());
    Text line;bool reading=false;
    while(std::getline(f,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.empty() || line[0]=='#') continue;
        if(line.front()=='[') {reading=line=="["+Text(group)+"]";continue;}
        auto eq=line.find('=');
        if(!reading || eq==Text::npos) continue;
        auto key=line.substr(0,eq),v=line.substr(eq+1);
        for(auto opt:options) if(opt.name==key) this->*opt.member=v=="true" || v=="1";
        if(key=="Interval") seconds=std::clamp(number(v,5),1,100);
        if(key=="Transparency") transparent=std::clamp(number(v,1),0,2);
        if(key=="Background" && validColour(v)) background=v;
        if(key=="Matte" && validColour(v)) matte=v;
        if(key=="Recent") recent=parseList(v);
        if(key=="Favourites") favourites=parseList(v);
        if(key=="Buttons") {
            Strings next;
            for(auto &id:parseList(v)) for(auto a=actions;a->id;++a)
                if(id==a->id && a->tool && std::find(next.begin(),next.end(),id)==next.end()) next.push_back(id);
            if(!next.empty()) tools=std::move(next);
        }
    }
    if(!remember) recent.clear();
}
void Settings::store() const {
    std::ostringstream f;
    f<<"["<<group<<"]\n";
    for(auto opt:options) f<<opt.name<<'='<<(this->*opt.member?"true":"false")<<'\n';
    f<<"Interval="<<seconds<<"\nTransparency="<<transparent<<"\nBackground="<<background<<"\nMatte="<<matte<<'\n';
    if(remember) f<<"Recent="<<makeList(recent)<<"\n";
    f<<"Favourites="<<makeList(favourites)<<"\nButtons="<<makeList(tools)<<"\n";
    atomicText(settingsPath(),f.str());
}
Fields Viewer::properties() const {
    auto &im=doc.image;
    auto &st=doc.original.st;
    Fields result={{"Filename",display(doc.path.filename())},{"Dimensions",std::to_string(im.cols)+" × "+std::to_string(im.rows)+" pixels"},
                   {"File size",std::to_string(st.st_size)+" bytes"},{"Format",im.name},{"Folder",display(doc.path.parent_path())}};
    std::tm time{};
    if(localtime_r(&st.st_mtime,&time)) {
        std::ostringstream timeText;timeText<<std::put_time(&time,"%d %b %Y, %H:%M:%S");
        result.emplace_back("Modified",timeText.str());
    }
    if(im.depth) result.emplace_back("Depth",std::to_string(im.depth)+" bits per channel");
    result.emplace_back("Alpha channel",im.alpha?"Yes":"No");
    if(im.frames>1) result.emplace_back("Page",std::to_string(frame+1)+" of "+std::to_string(im.frames));
    result.insert(result.end(),im.tags.begin(),im.tags.end());
    result.emplace_back("Provider",im.module);
    return result;
}
void Viewer::info() {
    Dialog d(window,"Image Properties",496,550);
    for(auto &[label,value]:properties()) {
        Strings lines;
        IntuiTextLength(value,14,450,&lines);
        for(size_t i=0;i<lines.size();++i) CreateGadgetA(d,{Field::note,i?"":label,lines[i]});
    }
    d.run();
}
void Viewer::preferences() {
    Dialog d(window,"Preferences",514,637,{"_Cancel","_Apply"});
    d.def=1;
    for(auto opt:options) CreateGadgetA(d,{Field::check,opt.name,"",prefs.*opt.member});
    auto seconds=CreateGadgetA(d,{Field::input,"Slideshow interval in seconds",std::to_string(prefs.seconds)});
    auto alpha=CreateGadgetA(d,{Field::select,"Transparency","",false,prefs.transparent,{"Background","Chequerboard","Solid colour"}});
    auto bg=CreateGadgetA(d,{Field::input,"Background colour",prefs.background});
    auto matte=CreateGadgetA(d,{Field::input,"Solid colour",prefs.matte});
    auto defaults=CreateGadgetA(d,{Field::button,"Set default image _formats…"});
    auto clear=CreateGadgetA(d,{Field::button,"Clear recent pictures"});
    bool forget=false;
    d.activate=[&](int i) {
        if(i==defaults) makeDefault(d.win);
        if(i==clear) {forget=true;d.status="Recent pictures will be cleared when you apply.";}
        return false;
    };
    while(d.run()==1) {
        int delay=number(d.fields[seconds].value,0);
        if(delay<1 || delay>100) {d.status="Choose an interval from 1 to 100 seconds.";d.dirty=true;continue;}
        if(!validColour(d.fields[bg].value) || !validColour(d.fields[matte].value)) {
            d.status="Use a colour such as #101318.";d.dirty=true;continue;
        }
        bool hidden=prefs.hidden;
        int i=0;
        for(auto opt:options) prefs.*opt.member=d.fields[i++].tick;
        prefs.seconds=delay;prefs.transparent=d.fields[alpha].choice;
        prefs.matte=d.fields[matte].value;prefs.background=d.fields[bg].value;
        if(!prefs.remember || forget) prefs.recent.clear();
        if(!prefs.gallery) marked.clear();
        prefs.store();schedule();
        if(hidden!=prefs.hidden && !fixedList && !doc.empty() && !doc.dirty()) reload(true);
        return;
    }
}
void Viewer::editTools() {
    Dialog d(window,"Edit Toolbar",448,552,{"_Reset","_Cancel","_Apply"});
    d.def=2;
    d.status="Tick to show a tool. Drag or use the arrows to move it.";
    auto fill=[&](const Strings &tools){
        CreateContext(d,d.commands);
        for(auto &id:tools) CreateGadgetA(d,{Field::order,menuEntry(id).label,id,true});
        for(auto a=actions;a->id;++a) if(a->tool && std::find(tools.begin(),tools.end(),a->id)==tools.end())
            CreateGadgetA(d,{Field::order,menuEntry(a->id).label,a->id,false});
    };
    fill(prefs.tools);
    for(;;) {
        int answer=d.run();
        if(answer==0) {fill(Settings{}.tools);continue;}
        if(answer!=2) return;
        Strings tools;
        for(auto &f:d.fields) if(f.tick) tools.push_back(f.value);
        if(tools.empty()) {d.status="Select at least one tool.";d.dirty=true;continue;}
        prefs.tools=std::move(tools);prefs.store();return;
    }
}
void Viewer::help() {
    Dialog d(window,menuEntry("help").label,458,562);
    for(auto a=actions;a->id;++a) {
        const auto &entry=menuEntry(a->id);
        if(!entry.shortcut.empty()) CreateGadgetA(d,{Field::note,entry.label,entry.shortcut});
    }
    CreateGadgetA(d,{Field::note,"Leave full screen","Escape"});
    d.run();
}
void Viewer::about() {
    Dialog d(window,menuEntry("about").label,366,270);
    CreateGadgetA(d,{Field::logo,""});CreateGadgetA(d,{Field::heading,"Image Viewer"});
    CreateGadgetA(d,{Field::note,"","Version " VIEWER_VERSION});
    d.run();
}

void Viewer::makeDefault(Window &parent) {
    std::map<Text,Strings> types;
    std::map<Text,Text> mime;
    std::ifstream globs("/usr/share/mime/globs2");
    Text line;
    while(std::getline(globs,line)) {
        auto start=line.find(":image/"),pattern=line.find(":*.");
        if(start==Text::npos || pattern==Text::npos || pattern<=start+1) continue;
        Text suffix=lower(line.substr(pattern+3));
        suffix=suffix.substr(0,suffix.find(':'));
        mime.emplace(suffix,line.substr(start+1,pattern-start-1));
    }
    for(auto &ext:ImageProviders().extensions()) {
        auto found=mime.find(ext);
        if(found!=mime.end()) types[found->second].push_back("."+ext);
    }
    if(types.empty()) throw std::runtime_error("No supported image types are installed.");
    Dialog d(parent,"Default image viewer",460,435,{"_Cancel","_Set defaults"});
    CreateGadgetA(d,{Field::note,"","Use Image Viewer for the selected file types."});
    for(auto &[type,names]:types) CreateGadgetA(d,{Field::check,join(names,", ")+"    ·    "+type,type,true});
    if(d.run()!=1) return;
    std::set<Text> selectedTypes;
    for(auto &f:d.fields) if(f.tick) selectedTypes.insert(f.value);
    if(selectedTypes.empty()) return;
    auto path=configRoot()/"mimeapps.list";
    auto original=Identity(path);
    std::ifstream input(path);
    if(original.present && (!input || !S_ISREG(original.st.st_mode) || original.st.st_uid!=geteuid()))
        throw std::runtime_error("Cannot update your desktop preferences.");
    bool in=false,found=false;
    std::ostringstream output;
    auto insert=[&]{
        for(auto &type:selectedTypes) output<<type<<"=image-viewer.desktop;\n";
        selectedTypes.clear();
    };
    while(std::getline(input,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(!line.empty() && line.front()=='[') {
            if(in) insert();
            in=line=="[Default Applications]";
            if(in) found=true;
        }
        if(in && selectedTypes.count(line.substr(0,line.find('=')))) continue;
        output<<line<<'\n';
    }
    if(!found) output<<"[Default Applications]\n";
    insert();
    if(input.bad() || !original.matches(path)) throw std::runtime_error("The desktop settings changed. Please try again.");
    atomicText(path,output.str());
}

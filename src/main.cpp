// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog.hpp"
#include <sstream>
namespace {
struct App {
    desktop::Display screen;
    Window window{screen,"Image Viewer",912,640};
    Document doc;
    Paths files;
    size_t current=0;
    uint32_t frame=0;
    double zoom=0,dx=0,dy=0;
    bool full=false,slides=false,dirty=true,drag=false,playing=false;
    int x=0,y=0;
    int64_t deadline=0,nextFrame=0;
    std::vector<std::pair<Box,Text>> buttons;
    void load(size_t n) {
        if(n>=files.size()) return;
        doc.open(ImageProviders(),files[n]);
        current=n;zoom=dx=dy=0;frame=0;dirty=true;
        playing=doc.image.frame && doc.image.duration;
        nextFrame=nowUs()+std::max<uint64_t>(20000,doc.image.duration);
        deadline=nowUs()+5000000;
        window.title("Image Viewer — "+doc.path.filename().string());
    }
    void open(Paths input) {
        if(input.empty()) return;
        ImageProviders providers;
        if(providers.empty()) throw std::runtime_error("No image providers are installed.");
        Paths list;
        size_t n=0;
        for(auto &file:input) {
            file=fs::absolute(file);
            if(fs::is_directory(file)) {
                auto p=pictures_in(providers,file,false);list.insert(list.end(),p.begin(),p.end());
            } else if(input.size()==1) {
                list=pictures_in(providers,file.parent_path(),false);
                n=std::find(list.begin(),list.end(),file)-list.begin();
                if(n==list.size()) list.push_back(file);
            } else if(providers.accepts(file)) list.push_back(file);
        }
        if(list.empty()) throw std::runtime_error("No supported pictures here.");
        files.swap(list);
        try { load(n); } catch(...) {files.swap(list);throw;}
    }
    void choose(bool folder) {
        Path start=doc.empty()?Path(env("HOME","/")):doc.path.parent_path();
        auto p=requestFile(window,folder?IFR_FOLDER:IFR_OPEN,folder?"Open folder":"Open image",start,!folder);
        if(!p.empty()) open({p});
        dirty=true;
    }
    double scale() const {
        if(doc.empty()) return 1;
        return zoom>0?zoom:std::min(double(window.w)/doc.image.cols,double(window.h-(full?0:72))/doc.image.rows);
    }
    void render() {
        Canvas c(window.w,window.h);
        c.fill(c.clip,full?0:0x101318);
        buttons.clear();
        if(!full) {
            int left=8;c.fill({0,0,c.w,42},raised);
            for(Text cmd:{"open","previous","next","out","in","normal","fit","left","right","fullscreen","slides","About"}) {
                int w=cmd=="open"?82:cmd=="About"?68:40;
                if(left+w>c.w) break;
                Box b{left,4,w,34};
                buttons.emplace_back(b,cmd);
                if(cmd=="open") {
                    c.icon({left,4,36,34},cmd,ink);
                    c.text({left+34,4,w-34,34},"Open",ink,14);
                } else c.icon(b,cmd,doc.empty() && cmd!="About"?muted:ink);
                left+=w;
            }
        }
        if(doc.empty()) {
            int mid=c.h/2;
            c.brand(c.w/2-36,mid-100,72);
            c.text({0,mid-12,c.w,38},"Open a picture",ink,24,0);
            c.text({0,mid+28,c.w,24},"Drop pictures or a folder here, or press Ctrl+O",faint,14,0);
            Box b{c.w/2-75,mid+72,150,38};c.round(b,6,0x10668a);
            c.text(b,"Open image",ink,14,0);buttons.emplace_back(b,"open");
        } else {
            auto &im=doc.image;
            double s=scale();
            Box area=full?c.clip:Box{0,42,c.w,c.h-72};
            auto mx=std::max(0.,(im.cols*s-area.w)/2),my=std::max(0.,(im.rows*s-area.h)/2);
            dx=std::clamp(dx,-mx,mx);dy=std::clamp(dy,-my,my);
            c.image(area,im,s,dx,dy,s<=4,1);
            if(!full) {
                c.fill({0,c.h-30,c.w,30},panel);
                Text status=std::to_string(current+1)+" / "+std::to_string(files.size())+"     "+im.name+
                    "   ·   "+std::to_string(im.cols)+" × "+std::to_string(im.rows)+"   ·   "+doc.path.filename().string();
                c.text({12,c.h-30,c.w-128,30},status,ink,13);
                c.text({c.w-111,c.h-30,98,30},(zoom?Text(""):Text("Fit  ·  "))+std::to_string(std::lround(s*100))+"%",faint,13,1);
            }
        }
        window.paint(c);dirty=false;
    }
    void command(Text cmd) {
        dirty=true;
        if(cmd=="open") {choose(false);return;}
        if(cmd=="About") {
            Dialog d(window,"About Image Viewer",366,270);
            d.add({Field::logo,""});d.add({Field::heading,"Image Viewer"});d.add({Field::note,"","Version " VIEWER_VERSION});
            d.run();return;
        }
        if(doc.empty()) return;
        if(cmd=="previous") load(current?current-1:files.size()-1);
        if(cmd=="next") load((current+1)%files.size());
        if(cmd=="in" || cmd=="out") zoom=std::clamp(scale()*(cmd=="in"?1.25:.8),.001,256.);
        if(cmd=="normal" || cmd=="fit") { zoom=cmd=="fit"?0:1;dx=dy=0; }
        if(cmd=="fullscreen" || cmd=="slides") {
            bool start=cmd=="slides"?!slides:!full;
            slides=cmd=="slides" && start;full=start;deadline=nowUs()+5000000;screen.fullscreen(window.id,full);
        }
        if(cmd=="left" || cmd=="right") doc.edit(cmd=="left"?Edit::counterclockwise:Edit::clockwise);
        if(cmd=="horizontal" || cmd=="vertical") doc.edit(cmd=="horizontal"?Edit::horizontal:Edit::vertical);
    }
    void run(Paths input,bool chooseFolder,bool show,bool maximise) {
        namespace k=desktop;
        for(;;) try {
            if(!input.empty()) {Paths copy;input.swap(copy);open(std::move(copy));}
            if(chooseFolder) {chooseFolder=false;choose(true);}
            if(show || maximise) {command(show?"slides":"fullscreen");show=maximise=false;}
            if(dirty) render();
            auto e=screen.pollEvent(35);
            if(slides && nowUs()>=deadline) command("next");
            auto &im=doc.image;
            if(playing && im.frame && nowUs()>=nextFrame) {
                frame=(frame+1)%im.frames;playing=im.frame(im,frame);
                nextFrame=nowUs()+std::max<uint64_t>(20000,im.duration);dirty=true;
            }
            if(e.window!=window.id) continue;
            if(e.kind==Event::close) return;
            if(window.resized(e) || e.kind==Event::redraw) dirty=true;
            if(e.kind==Event::drop) {
                std::istringstream items(e.data);Text line;
                while(std::getline(items,line)) {
                    if(!line.empty() && line.back()=='\r') line.pop_back();
                    auto file=fromUri(line);if(!file.empty()) input.push_back(file);
                }
            }
            if(e.kind==Event::button) {
                if(e.code==4 || e.code==5) command(e.code==4?"in":"out");
                if(e.code==2) command(zoom?"fit":"normal");
                if(e.code==1) {
                    x=e.x;y=e.y;drag=true;
                    for(auto &[b,id]:buttons) if(b.contains(x,y)) {drag=false;command(id);break;}
                }
            }
            if(e.kind==Event::motion && drag) {dx+=e.x-x;dy+=e.y-y;x=e.x;y=e.y;dirty=true;}
            if(e.kind==Event::release) drag=false;
            if(e.kind!=Event::key) continue;
            if(e.has(k::ctrl) && (e.letter()=='w'||e.letter()=='q')) return;
            if(e.has(k::ctrl) && e.letter()=='o') choose(e.has(k::shift));
            if(e.has(k::ctrl) && e.letter()=='r') command(e.has(k::shift)?"left":"right");
            if(e.has(k::ctrl) && e.letter()=='z') {if(e.has(k::shift))doc.redo();else doc.undo();dirty=true;}
            if(e.code==k::right || e.code==k::next || e.code==' ') command("next");
            if(e.code==k::left || e.code==k::prior) command("previous");
            if(e.code==k::home) load(0);
            if(e.code==k::end && !files.empty()) load(files.size()-1);
            if(e.code==k::f11 || (full && e.code==k::escape)) command("fullscreen");
            if(e.code==k::f5) command("slides");
            if(e.code=='+' || e.code=='=') command("in");
            if(e.code=='-') command("out");
            if(e.code=='0' || e.code=='f') command(e.has(k::ctrl)?"normal":"fit");
            if(e.code=='1') command(zoom?"fit":"normal");
        } catch(const std::exception &e) {
            slides=false;dirty=true;ask(window,"Image Viewer",e.what());
        }
    }
};
}
int main(int argc,char **argv) {
    try {
        Paths paths;bool folder=false,start=false,full=false,options=true;
        for(int i=1;i<argc;i++) {
            Text s=argv[i];
            if(options && s=="--") options=false;
            else if(options && s=="--open-folder") folder=true;
            else if(options && (s=="--slide-show" || s=="-s" || s=="--slideshow")) start=true;
            else if(options && (s=="--fullscreen" || s=="-f")) full=true;
            else if(!options || s.empty() || s.front()!='-') paths.push_back(s.rfind("file:",0)==0?fromUri(s):Path(s));
        }
        App app;
        app.run(std::move(paths),folder,start,full);
    } catch(const std::exception &) {return 1;}
    return 0;
}

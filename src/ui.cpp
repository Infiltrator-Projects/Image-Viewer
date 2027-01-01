// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
const Action actions[]={
    {"open","_Open…","<Primary>o","tool"},
    {"with","Open _With…","","tool"},
    {"save","_Save","<Primary>s","tool"},
    {"saveas","Save _As…","<Primary><Shift>s","tool"},
    {"print","_Print…","<Primary>p","tool"},
    {"wallpaper","Set as Desktop _Background","<Primary>F8","tool"},
    {"location","Open Containing _Folder","<Primary>l","tool"},
    {"properties","Propert_ies","<Alt>Return","tool"},
    {"bookmark","_Favourite","<Primary>d","tool"},
    {"close","_Close","<Primary>w","tool"},
    {"undo","_Undo","<Primary>z","tool"},
    {"redo","_Redo","<Primary><Shift>z","tool"},
    {"copy","_Copy Image","<Primary>c","tool"},
    {"all","Select _All","<Primary>a","tool"},
    {"horizontal","Flip _Horizontally","","tool"},
    {"vertical","Flip _Vertically","","tool"},
    {"left","Rotate _Left","<Primary><Shift>r","tool"},
    {"right","Rotate _Right","<Primary>r","tool"},
    {"trash","Move to _Trash","Delete","tool"},
    {"delete","Delete _Permanently…","<Shift>Delete","tool"},
    {"customise","Edit _Toolbar…","","tool"},
    {"preferences","_Preferences…","<Primary>comma","tool"},
    {"toolbar","_Toolbar","",""},
    {"status","_Status Bar","",""},
    {"gallery","Image _Gallery","F9","tool"},
    {"sidebar","Side _Pane","<Primary>F9","tool"},
    {"fullscreen","_Full Screen","F11","tool"},
    {"slides","Slide_show","F5","tool"},
    {"pause","_Pause Slideshow","p","tool"},
    {"in","Zoom _In","plus","tool"},
    {"out","Zoom _Out","minus","tool"},
    {"normal","_Actual Size","<Primary>0","tool"},
    {"fit","_Best Fit","f","tool"},
    {"width","Fit to _Width","w","tool"},
    {"height","Fit to _Height","h","tool"},
    {"reload","_Reload","r","tool"},
    {"previous","_Previous Image","Left","tool"},
    {"next","_Next Image","Right","tool"},
    {"prevpage","Previous _Page","<Primary>Page_Up","tool"},
    {"nextpage","Next P_age","<Primary>Page_Down","tool"},
    {"playframes","Play _Frames","<Primary>space","tool"},
    {"first","_First Image","<Alt>Home","tool"},
    {"last","_Last Image","<Alt>End","tool"},
    {"random","_Random Image","<Primary>m","tool"},
    {"help","_Keyboard Shortcuts","F1","tool"},
    {"about","_About Image Viewer","","tool"},
    {nullptr,nullptr,nullptr,nullptr}
};
const Action &action(const Text &id) {
    for (auto a=actions;a->id;++a) if (id==a->id) return *a;
    throw std::logic_error("Unknown command");
}

namespace {
const std::vector<Text> tops={"File","Edit","View","Go","Help"};
const std::map<Text,Strings> groups={
    {"File",{"open","with","recent","saved","-","save","saveas","print","-","wallpaper","location","properties","bookmark","-","close"}},
    {"Edit",{"undo","redo","-","copy","all","-","horizontal","vertical","left","right","-","trash","delete","-","customise","preferences"}},
    {"View",{"toolbar","status","gallery","sidebar","-","fullscreen","slides","pause","-","in","out","normal","fit","width","height","-","reload"}},
    {"Go",{"previous","next","first","last","random","-","prevpage","nextpage","playframes"}},
    {"Help",{"help","about"}},
    {"Context",{"previous","next","-","with","location","wallpaper","properties","-","copy","saveas","print","-",
                "left","right","fit","normal","fullscreen","-","trash"}}
};
Text labelFor(const Text &id) {
    if(id=="recent") return "Open _Recent";
    if(id=="saved") return "Fa_vourites";
    if(id=="empty") return "No pictures";
    if(id=="-" || id.empty()) return "";
    if(id.front()=='@') return id.substr(1);
    return action(id).title;
}
constexpr int tile=108;
int rowHeight(const Text &id) {return id=="-"?7:26;}
}
Text pretty(const Action &a) {return withoutKey(a.title);}
Text hotkey(const Action &a) {
    Text s=a.keys;
    auto change=[&](Text before,Text after){auto i=s.find(before);if(i!=Text::npos)s.replace(i,before.size(),after);};
    change("<Primary>","Ctrl+");change("<Alt>","Alt+");change("<Shift>","Shift+");
    change("comma",",");change("plus","+");change("minus","−");change("space","Space");change("_"," ");
    if(s.size() && (s.size()==1 || s[s.size()-2]=='+')) s.back()=std::toupper(uint8_t(s.back()));
    return s;
}
Strings Viewer::entries() const {
    if(menu.empty()) return {};
    if(menu=="recent" || menu=="saved") {
        Strings result;
        for(auto &p:menu=="recent"?prefs.recent:prefs.favourites) result.push_back("@"+p);
        if(result.empty()) result.push_back("empty");
        return result;
    }
    if(menu=="overflow") return prefs.tools;
    return groups.at(menu);
}
void Viewer::switchMenu(Text target,int x,int y) {
    menu=std::move(target);menuRow=-1;menuOffset=0;paint=true;tip.clear();
    menuBox={std::clamp(x,1,std::max(1,window.w-293)),y,292,0};
    for(auto &id:entries()) menuBox.h+=rowHeight(id);
    menuBox.h=std::min(menuBox.h+8,window.h-4);
    menuBox.y=std::clamp(y,1,std::max(1,window.h-menuBox.h-2));
}
void Viewer::execute(Text id) {
    if(id=="recent" || id=="saved") {switchMenu(id,menuBox.x,menuBox.y);return;}
    switchMenu("");
    if(id.empty() || id=="-" || id=="empty") return;
    if(id.front()=='@') {open({id.substr(1)});return;}
    dispatch(id);
}
void Viewer::drawMenu(Canvas &c) {
    if(menu.empty()) return;
    auto items=entries();
    auto old=c.clip;
    c.round({menuBox.x+2,menuBox.y+4,menuBox.w,menuBox.h},6,0x101215);
    c.round(menuBox,6,edge);c.round(menuBox.inset(1),5,panel);
    c.clip=menuBox.inset(2);
    int y=menuBox.y+4;
    for(int i=menuOffset;i<int(items.size()) && y<menuBox.bottom();++i) {
        auto &id=items[i];
        int h=rowHeight(id);
        Box r{menuBox.x+4,y,menuBox.w-8,h}; y+=h;
        if(id=="-") {c.fill({r.x+8,r.y+3,r.w-16,1},edge);continue;}
        bool branch=id=="recent" || id=="saved";
        bool file=id.front()=='@';
        bool on=file || branch || (id!="empty" && allowed(id));
        if(i==menuRow && on) c.round(r,4,selected);
        Text key=branch?"›":file || id=="empty"?"":hotkey(action(id));
        Text name=file?labelFor(id):withoutKey(labelFor(id));
        c.text({r.x+24,r.y,r.w-37-widthOf(key,12),h},name,on?ink:muted,13);
        c.text({r.x+5,r.y,r.w-13,h},key,on?faint:muted,12,1);
        if(active(id)) c.icon({r.x,r.y,24,h},"check",accent);
    }
    c.clip=old;
}
Viewer::Viewer() {prefs.load();update();}
void Viewer::refreshFrame(bool reset) {
    if(reset) {mode=Zoom::fit;dx=dy=0;}
    paint=true;
}
void Viewer::fit(Zoom which) {mode=which;dx=dy=0;paint=true;}
double Viewer::scale() const {
    if(doc.empty()) return 1;
    auto sx=double(std::max(1,canvas.w))/doc.image.cols,sy=double(std::max(1,canvas.h))/doc.image.rows;
    if(mode==Zoom::width) return sx;
    if(mode==Zoom::height) return sy;
    if(mode==Zoom::actual) return 1;
    if(mode==Zoom::custom) return custom;
    return slides && !prefs.expand?std::min({sx,sy,1.}):std::min(sx,sy);
}
void Viewer::magnify(double factor,double x,double y) {
    if(doc.empty()) return;
    double old=scale();
    custom=std::clamp(old*factor,.001,256.);
    dx=x+(dx-x)*custom/old;dy=y+(dy-y)*custom/old;
    mode=Zoom::custom;paint=true;
}
size_t Viewer::capacity() const { return size_t(std::max(1,window.w/tile)); }
void Viewer::reveal() {
    size_t n=capacity();
    if(index<first) first=index;
    if(index>=first+n) first=index-n+1;
    first=std::min(first,paths.size()>n?paths.size()-n:0);paint=true;
}
void Viewer::requestThumb() {
    if(pending.valid()) {
        if(pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        auto r=pending.get();
        if(r.epoch==epoch) {thumbs[r.file]=std::move(r.thumb);paint=true;}
    }
    if(!strip.h) return;
    size_t end=std::min(paths.size(),first+capacity());
    if(thumbs.size()>96) {
        for(auto i=thumbs.begin();i!=thumbs.end();) {
            if(std::find(paths.begin()+first,paths.begin()+end,i->first)==paths.begin()+end) i=thumbs.erase(i);
            else ++i;
        }
    }
    for(size_t i=first;i<end;++i) if(!thumbs.count(paths[i])) {
        pending=std::async(std::launch::async,[file=paths[i],generation=epoch]{
            ThumbResult r{file,{},generation};
            try {r.thumb=std::make_shared<Image>(ImageProviders().load(file,90));} catch(const std::exception &) {}
            return r;
        });
        break;
    }
}
void Viewer::select(size_t i,unsigned state) {
    if(i>=paths.size()) return;
    if(state&desktop::shift) {
        marked.clear();
        for(size_t j=std::min(i,anchor);j<=std::max(i,anchor);++j) marked.insert(j);
    } else if(state&desktop::ctrl) {
        if(marked.empty()) marked.insert(index);
        if(!marked.erase(i)) marked.insert(i);
        anchor=i;
    } else {change(i);return;}
    if(marked.size()==1) {auto p=*marked.begin();marked.clear();change(p);}
    update();
}
void Viewer::draw() {
    Canvas c(window.w,window.h);c.fill(c.clip,panel);
    buttons.clear();
    int y=0;
    if(!fullscreen) {
        int x=6;
        for(auto &name:tops) {
            Box b{x,0,widthOf(name,13)+21,28}; menuStart[name]=x;
            if(menu==name || hover==name) c.round(b.inset(2),5,raised);
            c.text(b,name,ink,13,0);
            buttons.emplace_back(b,name);x+=b.w;
        }
        y=28;
        if(prefs.toolbar) {
            c.fill({0,y,c.w,42},raised);x=8;
            size_t remaining=prefs.tools.size();
            for(auto &id:prefs.tools) {
                --remaining;
                if(id=="gallery" && remaining<=2) x=std::max(x,c.w-int(remaining+1)*39-9);
                const auto standard=Settings{}.tools;
                bool symbol=std::find(standard.begin(),standard.end(),id)!=standard.end();
                Text name=pretty(action(id));
                int w=symbol?(id=="open"?77:38):widthOf(name,13)+22;
                if(x+w>c.w-(remaining?40:2)) {
                    Box b{c.w-37,y+4,32,34};c.text(b,"…",ink,18,0);buttons.emplace_back(b,"overflow");break;
                }
                Box b{x,y+4,w,34};buttons.emplace_back(b,id);
                Colour col=allowed(id)?ink:muted;
                if(active(id) || hover==id) c.round(b,6,active(id)?selected:edge);
                if(symbol) c.icon({x,y+4,38,34},id,col);
                if(id=="open") c.text({x+33,y+4,w-33,34},"Open",ink,13);
                else if(!symbol) c.text(b,name,col,13,0);
                x+=w+1;
            }
            y+=42;
        }
    }
    int bottom=c.h;
    if(!doc.empty() && prefs.status && !fullscreen) bottom-=30;
    strip={};side={};
    if(!doc.empty() && active("gallery") && !fullscreen) {bottom-=86;strip={0,bottom,c.w,86};}
    canvas={0,y,c.w,std::max(1,bottom-y)};
    if(!doc.empty() && prefs.sidebar && !fullscreen) {
        int sw=std::min(260,c.w/2);canvas.w-=sw;side={canvas.w,y,sw,canvas.h};
    }
    c.fill(canvas,fullscreen?0:parseColour(prefs.background,0x11151a));
    if(doc.empty()) {
        int mid=y+canvas.h/2;
        c.brand(c.w/2-34,mid-102,68);
        c.text({0,mid-22,c.w,42},"Open a picture",ink,24,0);
        c.text({0,mid+22,c.w,28},"Drop pictures or a folder here, or press Ctrl+O",faint,14,0);
        Box b{c.w/2-72,mid+68,144,36};
        c.round(b,6,hover=="open"?0x1788b9:0x0c698e);
        c.text(b,"Open image",ink,14,0);buttons.emplace_back(b,"open");
    } else {
        double s=scale();
        auto &im=doc.image;
        double mx=std::max(0.,(im.cols*s-canvas.w)/2),my=std::max(0.,(im.rows*s-canvas.h)/2);
        dx=std::clamp(dx,-mx,mx);dy=std::clamp(dy,-my,my);
        c.image(canvas,im,s,dx,dy,prefs.smooth,prefs.transparent,parseColour(prefs.matte,0xffffff));
        if(slides && paused) {c.round({14,14,92,34},5,panel);c.text({14,14,92,34},"Paused",ink,14,0);}
        if(side.w) {
            auto clip=c.clip;c.clip=side;c.fill(side,panel);
            int top=side.y+10-sideOffset;
            for(auto &field:properties()) {
                c.text({side.x+14,top,side.w-28,20},field.first,accent,12);top+=21;
                for(auto &value:wrap(field.second,side.w-28,13)) {
                    c.text({side.x+14,top,side.w-28,19},value,ink,13);top+=19;
                }
                top+=10;
            }
            sideOffset=std::min(sideOffset,std::max(0,sideOffset+top-side.bottom()));
            c.clip=clip;
        }
        if(strip.h) {
            c.fill(strip,0x181c22);
            for(size_t i=first;i<std::min(first+capacity(),paths.size());++i) {
                int x=tile*int(i-first),t=strip.y;
                if(i==index || marked.count(i)) {
                    c.round({x+2,t+3,tile-4,80},5,selected);
                    c.fill({x+6,t+81,tile-12,2},accent);
                }
                auto p=thumbs.find(paths[i]);
                if(p!=thumbs.end() && p->second) {
                    auto &pic=*p->second;
                    c.image({x+5,t+7,tile-10,53},pic,std::min(94./pic.cols,53./pic.rows));
                }
                c.text({x+6,t+60,tile-12,21},display(paths[i].filename()),ink,12,0);
            }
        }
        if(prefs.status && !fullscreen) {
            Text value=s<.01?"<1%":std::to_string(std::lround(s*100))+"%";
            if(mode==Zoom::fit) value="Fit  ·  "+value;
            c.text({13,c.h-30,c.w-26,30},position+"    "+description,faint,13);
            c.fill({c.w-120,c.h-30,120,30},panel);
            c.text({c.w-120,c.h-30,108,30},value,ink,13,1);
        }
    }
    if(!tip.empty() && menu.empty()) {
        int width=widthOf(tip,13)+22;
        Box b{std::clamp(int(lastX)-8,3,std::max(3,c.w-width-4)),74,width,29};
        c.round(b,4,panel);c.text(b,tip,ink,13,0);
    }
    drawMenu(c);window.paint(c);paint=false;
}

void Viewer::key(const Event &e) {
    namespace k=desktop;
    auto c=e.letter();
    auto n=e.code;
    bool ctrl=e.has(k::ctrl),alt=e.has(k::alt),shift=e.has(k::shift);
    if(alt && !ctrl) {
        for(auto &name:tops) if(c==std::tolower(name[0])) {
            switchMenu(name,menuStart[name],28);menuRow=0;return;
        }
        if(n==k::enter) {execute("properties");return;}
    }
    if(!menu.empty()) {
        auto rows=entries();
        int count=int(rows.size());
        if(n==k::escape) {switchMenu("");return;}
        if(n==k::right && menuRow>=0 && (rows.at(menuRow)=="recent" || rows.at(menuRow)=="saved")) {
            execute(rows[menuRow]);menuRow=0;return;
        }
        if(n==k::left && (menu=="recent" || menu=="saved")) {switchMenu("File",menuStart["File"],28);return;}
        if(n==k::left || n==k::right) {
            int i=int(std::find(tops.begin(),tops.end(),menu)-tops.begin());
            auto &name=tops[(i+(n==k::left?4:1))%5];switchMenu(name,menuStart[name],28);menuRow=0;return;
        }
        if(n==k::down || n==k::up || n==k::home || n==k::end) {
            if(!count) return;
            int d=(n==k::down || n==k::home)?1:-1;
            if(n==k::home || n==k::end || menuRow<0) menuRow=d>0?-1:0;
            do {menuRow=(menuRow+count+d)%count;} while(rows[menuRow]=="-");
            int fitRows=std::max(1,(menuBox.h-8)/26);
            menuOffset=std::clamp(menuOffset,std::max(0,menuRow-fitRows+1),menuRow);
            paint=true;return;
        }
        if((n==k::enter || c==' ') && menuRow>=0 && menuRow<count) {execute(rows[menuRow]);return;}
        if(!ctrl && c) for(auto &id:rows) {
            if(id.front()!='@' && shortcut(labelFor(id))==c) {execute(id);return;}
        }
        if(!ctrl) return;
        switchMenu("");
    }
    if(n==k::menu || (n==k::f9+1 && shift)) {switchMenu("Context",int(lastX),int(lastY));return;}
    if(alt) {
        if(n==k::home || n==k::end) dispatch(n==k::home?"first":"last");
        if(n==k::left) dx+=60;
        if(n==k::right) dx-=60;
        if(n==k::up) dy+=60;
        if(n==k::down) dy-=60;
        paint=true;return;
    }
    if(n=='+' || n=='=' || n=='-') {dispatch(n=='-'?"out":"in");return;}
    if(ctrl) {
        if(c=='o') dispatch(shift?"folder":"open");
        else if(c=='s') dispatch(shift?"saveas":"save");
        else if(c=='w' || c=='q') dispatch("close");
        else if(c=='r') dispatch(shift?"left":"right");
        else if(c=='z' || c=='y') dispatch(shift || c=='y'?"redo":"undo");
        else if(c=='p') dispatch("print");
        else if(c=='c') dispatch("copy");
        else if(c=='a') dispatch("all");
        else if(c=='m') dispatch("random");
        else if(c=='l') dispatch("location");
        else if(c=='d') dispatch("bookmark");
        else if(c==',') dispatch("preferences");
        else if(c=='0') dispatch("normal");
        else if(c==' ') dispatch("playframes");
        else if(n==k::f8) dispatch("wallpaper");
        else if(n==k::f9) dispatch("sidebar");
        else if(n==k::prior || n==k::next) dispatch(n==k::prior?"prevpage":"nextpage");
        return;
    }
    if(n==k::escape) {
        if(fullscreen) full(false);
        else if(!marked.empty()) {marked.clear();update();}
        else fit(Zoom::fit);
    } else if(n==k::home || n==k::end) dispatch(n==k::home?"first":"last");
    else if(n==k::prior || n==k::left || n==k::back) dispatch("previous");
    else if(n==k::next || n==k::right) dispatch("next");
    else if(c==' ') dispatch(slides?"pause":shift?"previous":"next");
    else if(c=='p') dispatch("pause");
    else if(c=='f' || c=='0') dispatch("fit");
    else if(c=='1') dispatch(mode==Zoom::actual?"fit":"normal");
    else if(c=='r') dispatch("reload");
    else if(c=='w') dispatch("width");
    else if(c=='h') dispatch("height");
    else if(n==k::f5) dispatch("slides");
    else if(n==k::f1) dispatch("help");
    else if(n==k::f9) dispatch("gallery");
    else if(n==k::f11) dispatch("fullscreen");
    else if(n==k::del) dispatch(shift?"delete":"trash");
}
void Viewer::handle(const Event &e) {
    if(e.window!=window.id) return;
    if(e.kind==Event::close) {dispatch("close");return;}
    if(window.resized(e)) {switchMenu("");reveal();return;}
    if(e.kind==Event::redraw) {paint=true;return;}
    if(e.kind==Event::release) {dragging=false;return;}
    if(e.kind==Event::key) {key(e);return;}
    if(e.kind==Event::blur || e.kind==Event::leave) {
        tip.clear();hover.clear();hintTime=0;paint=true;
        if(e.kind==Event::blur) {switchMenu("");dragging=false;}
        return;
    }
    if(e.kind==Event::drop) {
        std::istringstream data(e.data);Text line;Paths files;
        while(std::getline(data,line)) {
            if(!line.empty() && line.back()=='\r') line.pop_back();
            Path p=fromUri(line);if(!p.empty()) files.push_back(p);
        }
        switchMenu("");open(std::move(files));return;
    }
    if(e.kind!=Event::button && e.kind!=Event::motion) return;
    bool wheel=e.kind==Event::button && (e.code==4 || e.code==5);
    auto hit=[&](Box b){return b.contains(e.x,e.y);};
    if(e.kind==Event::motion && dragging) {
        dx+=e.x-lastX;dy+=e.y-lastY;lastX=e.x;lastY=e.y;paint=true;return;
    }
    lastX=e.x;lastY=e.y;
    auto button=std::find_if(buttons.begin(),buttons.end(),[&](auto &b){return hit(b.first);});
    Text id=button==buttons.end()?"":button->second;
    bool title=menuStart.count(id);
    if(!menu.empty() && hit(menuBox)) {
        Strings rows=entries();int i=-1,y=menuBox.y+4;
        if(wheel) {
            int limit=std::max(0,int(rows.size())-std::max(1,(menuBox.h-8)/26));
            menuOffset=std::clamp(menuOffset+(e.code==4?-2:2),0,limit);
            menuRow=-1;paint=true;return;
        }
        for(int j=menuOffset;j<int(rows.size());++j) {
            int h=rowHeight(rows[j]);
            if(e.y>=y && e.y<y+h && rows[j]!="-") {i=j;break;}
            y+=h;
        }
        if(menuRow!=i) {menuRow=i;paint=true;}
        if(e.kind==Event::button && e.code==1 && i>=0) execute(rows[i]);
        return;
    }
    if(e.kind==Event::motion) {
        if(hover!=id) {tip.clear();hover=id;paint=true;hintTime=nowUs()+500000;}
        if(!menu.empty() && title && menu!=id) switchMenu(id,menuStart[id],28);
        return;
    }
    tip.clear();hintTime=0;
    if(!menu.empty()) {
        bool same=id==menu;switchMenu("");
        if(!title || same) return;
    }
    if(wheel) {
        int d=e.code==4?-1:1;
        if(hit(strip)) {
            size_t max=paths.size()>capacity()?paths.size()-capacity():0;
            first=d<0?(first?first-1:0):std::min(max,first+1);paint=true;
        } else if(hit(side)) {sideOffset=std::max(0,sideOffset+d*50);paint=true;}
        else if(hit(canvas)) {
            if(prefs.wheel!=e.has(desktop::ctrl))
                magnify(d<0?1.25:.8,e.x-canvas.x-canvas.w*.5,e.y-canvas.y-canvas.h*.5);
            else dispatch(d<0?"previous":"next");
        }
        return;
    }
    if(e.code==3 && !doc.empty()) {
        if(hit(strip)) {
            size_t i=first+size_t(e.x/tile);if(i<paths.size() && !marked.count(i)) change(i);
        }
        switchMenu("Context",e.x,e.y);return;
    }
    if(e.code==2 && hit(canvas)) {dispatch(mode==Zoom::actual?"fit":"normal");return;}
    if(e.code==8 || e.code==9) {dispatch(e.code==8?"previous":"next");return;}
    if(e.code!=1) return;
    if(title) {switchMenu(id,menuStart[id],28);return;}
    if(id=="overflow") {switchMenu(id,e.x,70);return;}
    if(!id.empty()) {dispatch(id);return;}
    if(hit(strip)) {select(first+size_t(e.x/tile),e.state);return;}
    if(hit(canvas) && !doc.empty()) {
        if(lastClick && e.time-lastClick<340 && std::abs(clickX-e.x)<6 && std::abs(clickY-e.y)<6) {
            lastClick=0;dispatch("fullscreen");
        } else {dragging=true;lastClick=e.time;clickX=e.x;clickY=e.y;}
    }
}
void Viewer::run() {
    while(!closing) {
        try {
            if(hintTime && nowUs()>=hintTime) {
                hintTime=0;
                if(!hover.empty() && !menuStart.count(hover) && hover!="overflow" && menu.empty()) {
                    const auto &a=action(hover);tip=pretty(a);
                    if(*a.keys) tip+="  ("+hotkey(a)+")";
                    paint=true;
                }
            }
            if(menu.empty()) tick();
            if(paint) draw();
            handle(displayServer.pollEvent(25));
        } catch(const std::exception &ex) {
            playFrames=false;slides=false;dragging=false;switchMenu("");message("Image Viewer",ex.what());
        }
    }
}

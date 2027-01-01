// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
// A bare command inherits its caption, mnemonic and shortcut from GadTools.
// Image-specific captions can still use the standard shortcut.
const Action actions[]={
    {"open","","",false},
    {"with","Open _With…"},
    {"save"},
    {"saveas"},
    {"print"},
    {"wallpaper","Set as Desktop _Background","Ctrl+F8"},
    {"location","Open Containing _Folder","Ctrl+L"},
    {"properties","Propert_ies","Alt+Return"},
    {"bookmark","_Favourite","Ctrl+D"},
    {"close"},
    {"undo"},
    {"redo"},
    {"copy","_Copy Image"},
    {"all"},
    {"horizontal","Flip _Horizontally"},
    {"vertical","Flip _Vertically"},
    {"left","Rotate _Left","Ctrl+Shift+R"},
    {"right","Rotate _Right","Ctrl+R"},
    {"trash","Move to _Trash","Delete"},
    {"delete","Delete _Permanently…","Shift+Delete"},
    {"customise","Edit _Toolbar…"},
    {"preferences"},
    {"toolbar","","",false},
    {"status","","",false},
    {"gallery","Image _Gallery","F9"},
    {"sidebar","Side _Pane","Ctrl+F9"},
    {"fullscreen"},
    {"slides","Slide_show","F5"},
    {"pause","_Pause Slideshow","P"},
    {"in"},
    {"out"},
    {"normal"},
    {"fit"},
    {"width","Fit to _Width","W"},
    {"height","Fit to _Height","H"},
    {"reload","_Reload","R"},
    {"previous","_Previous Image"},
    {"next","_Next Image"},
    {"prevpage","Previous _Page","Ctrl+Page Up"},
    {"nextpage","Next P_age","Ctrl+Page Down"},
    {"playframes","Play _Frames","Ctrl+Space"},
    {"first","_First Image"},
    {"last","_Last Image"},
    {"random","_Random Image","Ctrl+M"},
    {"help"},
    {"about","_About Image Viewer"},
    {nullptr}
};
const MenuEntry &Viewer::menuEntry(const Text &id) const {
    if(const auto *entry=menus.command(id)) return *entry;
    throw std::logic_error("Missing menu command: "+id);
}

namespace {
const std::map<Text,Strings> groups={
    {"File",{"open","with","recent","saved","-","save","saveas","print","-","wallpaper","location","properties","bookmark","-","close"}},
    {"Edit",{"undo","redo","-","copy","all","-","horizontal","vertical","left","right","-","trash","delete","-","customise","preferences"}},
    {"View",{"toolbar","status","gallery","sidebar","-","fullscreen","slides","pause","-","in","out","normal","fit","width","height","-","reload"}},
    {"Go",{"previous","next","first","last","random","-","prevpage","nextpage","playframes"}},
    {"Help",{"help","about"}},
    {"Context",{"previous","next","-","with","location","wallpaper","properties","-","copy","saveas","print","-",
                "left","right","fit","normal","fullscreen","-","trash"}}
};
constexpr int tile=108;
}
void viewerLogo(Canvas &canvas,int x,int y,int size) {
    canvas.round({x,y,size,size},size/5,0x105976);
    double d=size/48.;
    auto l=[&](int a,int b,int u,int v,Colour c){canvas.line(x+a*d,y+b*d,x+u*d,y+v*d,c,3*d);};
    canvas.line(x+16*d,y+15*d,x+16*d,y+15*d,0xffc960,7*d);
    l(6,33,17,22,0x70ebc9); l(17,22,27,32,0x70ebc9);
    l(15,36,32,17,ink); l(32,17,42,29,ink);
}

void Viewer::syncMenus() {
    if(menuWidth!=window.w || menuHeight!=window.h || menuFullscreen!=fullscreen ||
       recentMenu!=prefs.recent || savedMenu!=prefs.favourites || toolMenu!=prefs.tools) {
        std::vector<MenuGroup> definitions;
        auto group=[&](const Text &name,const Strings &items) {
            MenuGroup menu{name,{}};
            for(auto &id:items) {
                if(id=="-") menu.entries.emplace_back("-");
                else if(id=="recent") menu.entries.emplace_back(id,"Open _Recent","","recent");
                else if(id=="saved") menu.entries.emplace_back(id,"Fa_vourites","","saved");
                else {
                    auto a=actions;
                    while(a->id && id!=a->id) ++a;
                    if(!a->id) throw std::logic_error("Unknown menu command: "+id);
                    menu.entries.emplace_back(id,a->title,a->keys);
                }
            }
            definitions.push_back(std::move(menu));
        };
        for(const auto &[name,items]:groups) if(name!="Context") group(name,items);
        const int count=int(definitions.size());
        group("Context",groups.at("Context"));
        auto files=[&](const Text &name,const Strings &paths) {
            MenuGroup menu{name,{}};
            for(auto &path:paths) {
                if(path.empty()) continue;
                menu.entries.emplace_back("@"+path,path,"","",true);
                if(menu.entries.size()==IF_MENU_ITEM_LIMIT) break;
            }
            if(menu.entries.empty()) menu.entries.emplace_back("empty","No pictures");
            definitions.push_back(std::move(menu));
        };
        files("recent",prefs.recent);
        files("saved",prefs.favourites);
        group("overflow",prefs.tools);
        if(!CreateMenusA(menus,std::move(definitions),fullscreen?0:count,window.w,window.h,292))
            return;
        recentMenu=prefs.recent;savedMenu=prefs.favourites;toolMenu=prefs.tools;
        menuWidth=window.w;menuHeight=window.h;menuFullscreen=fullscreen;
    }
    menus.update([this](const Text &id) {return id!="empty" && (id.front()=='@' || allowed(id));},
                 [this](const Text &id) {return active(id);});
}
void Viewer::dismissMenus() {
    menus.dismiss();tip.clear();hintTime=0;paint=true;
}
void Viewer::popup(const Text &name,int x,int y) {
    syncMenus();
    menus.popup(name,x,y);tip.clear();hintTime=0;paint=true;
}
bool Viewer::menuEvent(const Event &e) {
    Text id;
    unsigned result=menus.handle(e,id);
    if(result&IF_MENU_REPAINT) paint=true;
    if(!(result&IF_MENU_CONSUMED)) return false;
    if(!tip.empty() || !hover.empty()) paint=true;
    tip.clear();hover.clear();hintTime=0;
    if((result&IF_MENU_COMMAND) && !id.empty()) {
        if(id.front()=='@') open({id.substr(1)});
        else dispatch(id);
    }
    return true;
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
    auto frame=BeginRefresh(window); auto &c=*frame;c.fill(c.clip,panel);
    syncMenus();
    toolbar.clear();
    int y=menus.barHeight();
    if(!fullscreen && prefs.toolbar) {
        std::vector<ToolButton> tools;
        static const auto standard=Settings{}.tools;
        int alignRight=-1;
        for(auto &id:prefs.tools) {
            if(id=="gallery" && prefs.tools.size()-tools.size()<=3) alignRight=int(tools.size());
            bool symbol=std::find(standard.begin(),standard.end(),id)!=standard.end();
            tools.push_back({id,menuEntry(id).label,symbol,allowed(id),active(id)});
        }
        GT_RefreshWindow(ToolbarView{toolbar,c,y,tools,hover,alignRight});
        y+=42;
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
    if(!doc.empty()) {
        double s=scale();
        auto &im=doc.image;
        double mx=std::max(0.,(im.cols*s-canvas.w)/2),my=std::max(0.,(im.rows*s-canvas.h)/2);
        dx=std::clamp(dx,-mx,mx);dy=std::clamp(dy,-my,my);
        DrawImage(c,canvas,im,s,dx,dy,prefs.smooth,prefs.transparent,parseColour(prefs.matte,0xffffff));
        if(slides && paused) {c.round({14,14,92,34},5,panel);PrintIText(c,{14,14,92,34},"Paused",ink,14,0);}
        if(side.w) {
            auto clip=c.clip;c.clip=side;c.fill(side,panel);
            int top=side.y+10-sideOffset;
            for(auto &field:properties()) {
                PrintIText(c,{side.x+14,top,side.w-28,20},field.first,accent,12);top+=21;
                Strings lines;
                IntuiTextLength(field.second,13,side.w-28,&lines);
                for(auto &value:lines) {
                    PrintIText(c,{side.x+14,top,side.w-28,19},value,ink,13);top+=19;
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
                    DrawImage(c,{x+5,t+7,tile-10,53},pic,std::min(94./pic.cols,53./pic.rows));
                }
                PrintIText(c,{x+6,t+60,tile-12,21},display(paths[i].filename()),ink,12,0);
            }
        }
        if(prefs.status && !fullscreen) {
            Text value=s<.01?"<1%":std::to_string(std::lround(s*100))+"%";
            if(mode==Zoom::fit) value="Fit  ·  "+value;
            PrintIText(c,{13,c.h-30,c.w-26,30},position+"    "+description,faint,13);
            c.fill({c.w-120,c.h-30,120,30},panel);
            PrintIText(c,{c.w-120,c.h-30,108,30},value,ink,13,1);
        }
    }
    if(!tip.empty() && !menus.open()) {
        int width=IntuiTextLength(tip,13)+22;
        Box b{std::clamp(int(lastX)-8,3,std::max(3,c.w-width-4)),74,width,29};
        c.round(b,4,panel);PrintIText(c,b,tip,ink,13,0);
    }
    menus.paint(c);EndRefresh(window,c);paint=false;
}

void Viewer::key(const Event &e) {
    namespace k=desktop;
    auto c=e.letter();
    auto n=e.code;
    bool ctrl=e.has(k::ctrl),alt=e.has(k::alt),shift=e.has(k::shift);
    if(alt && !ctrl && n==k::enter) {dismissMenus();dispatch("properties");return;}
    if(ctrl && menus.open()) dismissMenus();
    // GadTools and Intuition handle the shared shortcuts first.
    if(menuEvent(e)) return;
    if(n==k::menu || (n==k::f9+1 && shift)) {popup("Context",int(lastX),int(lastY));return;}
    if(alt) {
        if(n==k::home || n==k::end) dispatch(n==k::home?"first":"last");
        if(n==k::left) dx+=60;
        if(n==k::right) dx-=60;
        if(n==k::up) dy+=60;
        if(n==k::down) dy-=60;
        paint=true;return;
    }
    if(ctrl) {
        if(c=='o' && shift) dispatch("folder");
        else if(c=='q') dispatch("close");
        else if(c=='r') dispatch(shift?"left":"right");
        else if(c=='y') dispatch("redo");
        else if(c=='m') dispatch("random");
        else if(c=='l') dispatch("location");
        else if(c=='d') dispatch("bookmark");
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
    } else if(n==k::prior || n==k::back) dispatch("previous");
    else if(n==k::next) dispatch("next");
    else if(c==' ') dispatch(slides?"pause":shift?"previous":"next");
    else if(c=='p') dispatch("pause");
    else if(c=='0') dispatch("fit");
    else if(c=='1') dispatch(mode==Zoom::actual?"fit":"normal");
    else if(c=='r') dispatch("reload");
    else if(c=='w') dispatch("width");
    else if(c=='h') dispatch("height");
    else if(n==k::f5) dispatch("slides");
    else if(n==k::f9) dispatch("gallery");
    else if(n==k::del) dispatch(shift?"delete":"trash");
}
void Viewer::handle(const Event &e) {
    if(e.window!=window.id) return;
    if(e.kind==Event::close) {dispatch("close");return;}
    if(window.resized(e)) {dismissMenus();reveal();return;}
    if(e.kind==Event::redraw) {paint=true;return;}
    if(e.kind==Event::release) {dragging=false;return;}
    if(e.kind==Event::key) {key(e);return;}
    if(e.kind==Event::blur || e.kind==Event::leave) {
        tip.clear();hover.clear();hintTime=0;paint=true;
        if(e.kind==Event::blur || !menus.open()) dismissMenus();
        if(e.kind==Event::blur) dragging=false;
        return;
    }
    if(e.kind==Event::drop) {
        dragging=false;lastClick=0;hover.clear();tip.clear();hintTime=0;
        dismissMenus();open(e.dropped);return;
    }
    if(e.kind!=Event::button && e.kind!=Event::motion) return;
    bool wheel=e.kind==Event::button && (e.code==4 || e.code==5);
    auto hit=[&](Box b){return b.contains(e.x,e.y);};
    if(e.kind==Event::motion && dragging) {
        dx+=e.x-lastX;dy+=e.y-lastY;lastX=e.x;lastY=e.y;paint=true;return;
    }
    lastX=e.x;lastY=e.y;
    if(menuEvent(e)) return;
    Text id=toolbar.hit(e.x,e.y);
    if(e.kind==Event::motion) {
        if(hover!=id) {tip.clear();hover=id;paint=true;hintTime=nowUs()+500000;}
        return;
    }
    tip.clear();hintTime=0;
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
        popup("Context",e.x,e.y);return;
    }
    if(e.code==2 && hit(canvas)) {dispatch(mode==Zoom::actual?"fit":"normal");return;}
    if(e.code==8 || e.code==9) {dispatch(e.code==8?"previous":"next");return;}
    if(e.code!=1) return;
    if(id=="overflow") {popup(id,e.x,70);return;}
    if(!id.empty()) {dispatch(id);return;}
    if(hit(strip)) {select(first+size_t(e.x/tile),e.state);return;}
    if(hit(canvas) && !doc.empty()) {
        if(lastClick && desktop::DoubleClick(lastClick,e.time,340) && std::abs(clickX-e.x)<6 && std::abs(clickY-e.y)<6) {
            lastClick=0;dispatch("fullscreen");
        } else {dragging=true;lastClick=e.time;clickX=e.x;clickY=e.y;}
    }
}
void Viewer::run() {
    while(!closing) {
        try {
            if(hintTime && nowUs()>=hintTime) {
                hintTime=0;
                if(!hover.empty() && hover!="overflow" && !menus.open()) {
                    const auto &entry=menuEntry(hover);
                    tip=entry.label;
                    if(!entry.shortcut.empty()) tip+="  ("+entry.shortcut+")";
                    paint=true;
                }
            }
            if(!menus.open()) tick();
            if(paint) draw();
            handle(GT_GetIMsg(displayServer,25));
        } catch(const std::exception &ex) {
            playFrames=false;slides=false;dragging=false;dismissMenus();message("Image Viewer",ex.what());
        }
    }
}

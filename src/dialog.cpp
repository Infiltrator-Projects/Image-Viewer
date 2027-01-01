// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog.hpp"

int Dialog::height(const Field &f) const {
    if(f.kind==Field::logo) return 100;
    if(f.kind==Field::heading) return 37;
    if(f.kind==Field::file) return 52;
    if(f.kind==Field::note) return f.name.empty()?22:42;
    if(f.kind==Field::input || f.kind==Field::select) return 40;
    return 31;
}
void Dialog::highlight(int index,bool all) {
    focus=index;dirty=true;selectAll=all;
    if(index<0 || index>=int(fields.size())) return;
    cursor=fields[index].value.size();
    int pos=0;
    for(int i=0;i<focus;i++) pos+=height(fields[i]);
    int available=win.h-87;
    scroll=std::max(0,std::min(pos,std::max(scroll,pos+height(fields[index])-available)));
}
void Dialog::draw() {
    Canvas c(win.w,win.h);
    c.fill(c.clip,panel);
    int content=0;
    for(auto &f:fields) content+=height(f);
    int view=c.h-87;
    scroll=std::clamp(scroll,0,std::max(0,content-view));
    int y=12-scroll;
    c.clip={0,12,c.w,view};
    for(int i=0;i<int(fields.size());++i) {
        auto &f=fields[i];
        int h=height(f);
        Box b=f.box={14,y,c.w-28,h-2};y+=h;
        if(b.bottom()<12 || b.y>=c.h-75) continue;
        bool chosen=i==focus;
        if(f.interactive() && (chosen || hover==i || f.kind==Field::button))
            c.round(b,5,chosen?selected:raised);
        if(f.kind==Field::logo) {
            c.brand(c.w/2-38,b.y+9,76);
        } else if(f.kind==Field::note || f.kind==Field::heading) {
            int start=5;
            if(!f.value.empty() && !f.name.empty()) {
                c.text({b.x+start,b.y,b.w-10,18},f.name,accent,12);
                b.y+=17;b.h-=17;
            }
            c.text({b.x+start,b.y,b.w-10,b.h},f.value.empty()?f.name:f.value,ink,
                   f.kind==Field::heading?18:14,fields.front().kind==Field::logo?0:-1);
        } else if(f.kind==Field::input || f.kind==Field::select) {
            int offset=f.name.empty()?0:std::min(b.w/2,widthOf(f.name)+23);
            if(offset) c.text({b.x+6,b.y,offset-9,b.h},f.name);
            Box r={b.x+offset+2,b.y+3,b.w-offset-4,b.h-6};
            c.round(r,4,chosen&&selectAll?0x235579:0x11151b);
            Box text=r.inset(6);
            if(f.kind==Field::select) {
                c.icon({r.right()-25,r.y,22,r.h},"next",faint);
                text.w-=22; c.text(text,f.items.at(f.choice));
            } else if(chosen) {
                auto old=c.clip; c.clip=c.clip.cut(text);
                int caret=widthOf(f.value.substr(0,cursor));
                int x=text.x-std::max(0,caret-text.w+2);
                c.text({x,text.y,std::max(text.w,widthOf(f.value)+1),text.h},f.value);
                c.fill({x+caret,text.y,1,text.h},accent);
                c.clip=old;
            } else c.text(text,f.value);
        } else if(f.kind==Field::file) {
            if(f.thumbnail) c.image({b.x+4,b.y+3,60,44},*f.thumbnail,
                std::min(60./f.thumbnail->cols,44./f.thumbnail->rows));
            else if(f.tick) c.icon({b.x+4,b.y,60,b.h},"folder",accent);
            c.text({b.x+73,b.y,b.w-82,b.h},f.name);
        } else if(f.kind==Field::button) c.text(b,withoutKey(f.name),ink,14,0);
        else {
            Box check={b.x+6,b.y+(b.h-16)/2,16,16};
            c.round(check,3,f.tick?accent:0x11151b);
            if(f.tick) c.icon(check,"check",0x101820);
            c.text({b.x+31,b.y,b.w-70,b.h},f.name);
            if(f.kind==Field::order) c.text({b.right()-60,b.y,50,b.h},"↑     ↓",faint,15,0);
        }
    }
    c.clip={0,0,c.w,c.h};
    if(content>view) c.round({c.w-8,12+view*scroll/content,4,std::max(8,view*view/content)},2,faint);
    c.fill({0,c.h-70,c.w,1},edge);
    c.text({16,c.h-68,c.w-32,20},status,faint,12);
    int x=c.w-14;
    buttons.resize(commands.size());
    for(int i=int(commands.size())-1;i>=0;--i) {
        Text name=withoutKey(commands[i]);
        int width=std::max(80,widthOf(name)+26);
        Box b=buttons[i]={x-width,c.h-44,width,32}; x-=width+8;
        c.round(b,5,i==def?0x10668a:raised);
        c.text(b,name,ink,14,0);
    }
    win.paint(c);dirty=false;
}
int Dialog::hit(int x,int y) const {
    if(y>=12 && y<win.h-75)
        for(int i=0;i<int(fields.size());++i)
            if(fields[i].interactive() && fields[i].box.contains(x,y)) return i;
    return -1;
}
bool Dialog::edit(const Event &e) {
    if(focus<0 || fields[focus].kind!=Field::input) return false;
    auto &v=fields[focus].value;
    cursor=std::min(cursor,v.size());
    auto prev=[&](){ size_t p=cursor;if(p) --p;
        while(p && (v[p]&192)==128) --p;
        return p; };
    auto next=[&](){ size_t p=cursor;if(p<v.size()) codepoint(v,p);return p; };
    namespace k=desktop;
    if(e.kind==Event::key && e.has(k::ctrl)) {
        if(e.letter()=='a') {selectAll=true;dirty=true;return true;}
        if(e.letter()=='v') {win.display.paste(win.id);return true;}
        return false;
    }
    if(e.kind==Event::key && e.has(k::alt)) return false;
    if(e.code==k::home) cursor=0;
    else if(e.code==k::end) cursor=v.size();
    else if(e.code==k::left) cursor=prev();
    else if(e.code==k::right) cursor=next();
    else if(e.code==k::back || e.code==k::del || !e.data.empty()) {
        if(selectAll) { v.clear();cursor=0; }
        if(!e.data.empty()) {
            Text input=e.data;
            input.erase(std::remove_if(input.begin(),input.end(),[](unsigned char c){return c<32 || c==127;}),input.end());
            if(v.size()+input.size()<=4095) { v.insert(cursor,input);cursor+=input.size(); }
        } else if(e.code==k::del) v.erase(cursor,next()-cursor);
        else { size_t p=prev();v.erase(p,cursor-p);cursor=p; }
    } else return false;
    dirty=true;selectAll=false;
    return true;
}
int Dialog::run() {
    namespace k=desktop;
    bool moved=false;
    int last=-1;unsigned lastTime=0;
    for(;;) {
        if(tick) tick();
        if(dirty) draw();
        auto e=win.display.pollEvent(tick?35:250);
        if(e.kind==Event::idle) continue;
        if(e.window!=win.id) continue;
        if(e.kind==Event::close || (e.kind==Event::key && e.code==k::escape)) return -1;
        if(e.kind==Event::redraw || win.resized(e)) {dirty=true;continue;}
        if(intercept && intercept(e)) return -2;
        int i=hit(e.x,e.y);
        bool fire=false;
        if(e.kind==Event::motion) {
            if(i!=hover) {hover=i;dirty=true;}
            if(pressed>=0 && i>=0 && i!=pressed && fields[i].kind==Field::order && fields[pressed].kind==Field::order) {
                std::swap(fields[pressed],fields[i]); pressed=i;highlight(i);moved=true;
            }
            continue;
        }
        if(e.kind==Event::button && (e.code==4 || e.code==5)) {
            scroll+=e.code==4?-90:90;dirty=true;continue;
        }
        if(e.kind==Event::release) { pressed=-1;moved=false;continue; }
        if(e.kind==Event::button && e.code==1) {
            for(int j=0;j<int(buttons.size());++j) if(buttons[j].contains(e.x,e.y)) return j;
            if(i<0) continue;
            highlight(i); pressed=i; moved=false;
            auto &f=fields[i];
            if(f.kind==Field::order && e.x>f.box.right()-60) {
                int dest=i+(e.x<f.box.right()-30?-1:1);
                if(dest>=0 && dest<int(fields.size()) && fields[dest].kind==Field::order) {
                    std::swap(f,fields[dest]);highlight(dest);
                }
                continue;
            }
            fire=f.kind!=Field::file || (i==last && e.time-lastTime<420);
            last=i;lastTime=e.time;
        } else if(e.kind==Event::key || e.kind==Event::paste) {
            if(e.has(k::alt) && e.letter()) {
                for(int j=0;j<int(commands.size());++j) if(shortcut(commands[j])==e.letter()) return j;
                for(int j=0;j<int(fields.size());++j) if(fields[j].kind==Field::button && shortcut(fields[j].name)==e.letter()) {
                    highlight(j);fire=true;break;
                }
            }
            if(!fire && edit(e)) continue;
            if(e.code==k::tab || e.code==k::down || e.code==k::up) {
                int n=int(fields.size()),d=(e.code==k::up || (e.code==k::tab && e.has(k::shift)))?-1:1;
                int j=focus;
                for(int count=0;count<n;++count) {
                    j=(j+d+n)%n;
                    if(fields[j].interactive()) {highlight(j,true);break;}
                }
                if(focus<0) {scroll+=d*40;dirty=true;}
                continue;
            }
            if(e.code==k::prior || e.code==k::next) {scroll+=(e.code==k::prior?-1:1)*(win.h-110);dirty=true;continue;}
            if(e.code==k::enter && (focus<0 || (fields[focus].kind!=Field::button && fields[focus].kind!=Field::file))) return def;
            fire=fire || e.code==k::enter || e.code==' ' || (focus>=0 && fields[focus].kind==Field::select &&
                                                        (e.code==k::right || e.code==k::left));
        }
        if(!fire || focus<0 || moved) continue;
        auto &f=fields[focus];
        if(f.kind==Field::check || f.kind==Field::order) f.tick=!f.tick;
        else if(f.kind==Field::select) {
            int n=int(f.items.size()); f.choice=(f.choice+(e.code==k::left?-1:1)+n)%n;
        } else if(activate && activate(focus)) return -2;
        dirty=true;
    }
}
int ask(Window &parent,const Text &title,const Text &message,Strings commands,int def) {
    auto lines=wrap(message,410);
    Dialog d(parent,title,466,std::clamp(110+int(lines.size())*22,152,516),std::move(commands));
    for(auto &line:lines) d.add({Field::note,"",line});
    d.def=def;
    return d.run();
}

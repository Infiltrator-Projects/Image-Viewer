// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include "pictures.hpp"
#include <chrono>
namespace {
constexpr int tile=104;
void colour(cairo_t *cr,const Text &value) {
    GdkRGBA rgba{0.06,0.07,0.09,1};
    gdk_rgba_parse(&rgba,value.c_str());
    gdk_cairo_set_source_rgba(cr,&rgba);
}
void premultiply(const Image &im,std::vector<uint32_t> &pixels) {
    pixels.clear();
    if (!im.alpha) return;
    pixels.reserve(im.pixels.size());
    for (auto p:im.pixels) {
        const unsigned a=p>>24;
        auto channel=[a](unsigned n){ return ((n&255)*a+127)/255; };
        pixels.push_back((a<<24)|(channel(p>>16)<<16)|(channel(p>>8)<<8)|channel(p));
    }
}
}
void Viewer::refreshFrame(bool reset) {
    premultiply(doc.image,premultiplied);
    if (reset) { mode=Zoom::fit; dx=dy=0; }
    gtk_widget_queue_draw(canvas);
    updateZoom();
}
double Viewer::scale() const {
    if (doc.empty()) return 1;
    auto w=std::max(1,gtk_widget_get_allocated_width(canvas));
    auto h=std::max(1,gtk_widget_get_allocated_height(canvas));
    const double sx=double(w)/doc.image.cols,sy=double(h)/doc.image.rows;
    switch (mode) {
        case Zoom::fit: return slides && !prefs.expand ? std::min({sx,sy,1.0}) : std::min(sx,sy);
        case Zoom::width: return sx;
        case Zoom::height: return sy;
        case Zoom::actual: return 1;
        case Zoom::custom: return custom;
    }
    return 1;
}
void Viewer::updateZoom() {
    if (doc.empty()) { label(zoom,""); return; }
    double percent=scale()*100;
    Text value=percent<1?"<1%":std::to_string(std::lround(percent))+"%";
    if (mode==Zoom::fit) value="Fit  ·  "+value;
    if (value!=gtk_label_get_text(GTK_LABEL(zoom))) label(zoom,value);
}
void Viewer::fit(Zoom which) {
    mode=which; dx=dy=0;
    updateZoom(); gtk_widget_queue_draw(canvas);
}
void Viewer::magnify(double factor,double x,double y) {
    if (doc.empty()) return;
    double old=scale();
    custom=std::clamp(old*factor,0.001,256.);
    dx=x+(dx-x)*custom/old;
    dy=y+(dy-y)*custom/old;
    mode=Zoom::custom;
    updateZoom(); gtk_widget_queue_draw(canvas);
}
void Viewer::paintImage(cairo_t *cr,bool smooth) {
    auto &im=doc.image;
    auto *bits=premultiplied.empty()?im.pixels.data():premultiplied.data();
    // Cairo has a dimension limit for a single surface. Draw long panoramas in strips.
    for (int top=0;top<im.rows;top+=32000) for (int left=0;left<im.cols;left+=32000) {
        int cw=std::min(32000,im.cols-left), ch=std::min(32000,im.rows-top);
        auto *surface=cairo_image_surface_create_for_data(
            reinterpret_cast<unsigned char *>(bits+size_t(top)*im.cols+left),
            CAIRO_FORMAT_ARGB32,cw,ch,im.cols*4);
        cairo_set_source_surface(cr,surface,left,top);
        auto *pattern=cairo_get_source(cr);
        cairo_pattern_set_extend(pattern,CAIRO_EXTEND_PAD);
        cairo_pattern_set_filter(pattern,smooth ? CAIRO_FILTER_GOOD:CAIRO_FILTER_NEAREST);
        cairo_rectangle(cr,left,top,cw,ch); cairo_fill(cr);
        cairo_surface_destroy(surface);
    }
}

void Viewer::draw(cairo_t *cr) {
    colour(cr,fullscreen?"#000000":prefs.background);
    cairo_paint(cr);
    auto &im=doc.image;
    if (doc.empty()) return;
    const double w=gtk_widget_get_allocated_width(canvas), h=gtk_widget_get_allocated_height(canvas);
    const double s=scale(), width=im.cols*s, height=im.rows*s;
    double bx=std::max(0.,(width-w)/2), by=std::max(0.,(height-h)/2);
    dx=std::clamp(dx,-bx,bx); dy=std::clamp(dy,-by,by);
    double x=std::round((w-width)/2+dx), y=std::round((h-height)/2+dy);
    cairo_save(cr);
    cairo_rectangle(cr,x,y,width,height); cairo_clip(cr);
    if (im.alpha && prefs.transparent==1) {
        cairo_set_source_rgb(cr,.38,.39,.4); cairo_paint(cr);
        cairo_set_source_rgb(cr,.5,.51,.52);
        for (int j=0;j<h;j+=12) for (int i=j%24;i<w;i+=24)
            cairo_rectangle(cr,i,j,12,12);
        cairo_fill(cr);
    } else if (im.alpha && prefs.transparent==2) { colour(cr,prefs.matte); cairo_paint(cr); }
    cairo_translate(cr,x,y); cairo_scale(cr,s,s);
    paintImage(cr,prefs.smooth && s<=4);
    cairo_restore(cr);
    if (slides && paused) {
        cairo_set_source_rgba(cr,0,0,0,.65); cairo_rectangle(cr,18,18,76,30); cairo_fill(cr);
        cairo_set_source_rgb(cr,1,1,1); cairo_set_font_size(cr,14); cairo_move_to(cr,30,38);
        cairo_show_text(cr,"Paused");
    }
}

bool Viewer::pointer(GdkEvent *e) {
    if (busy || doc.empty()) return false;
    double w=gtk_widget_get_allocated_width(canvas),h=gtk_widget_get_allocated_height(canvas);
    if (e->type==GDK_SCROLL) {
        auto &wheel=e->scroll;
        double d=wheel.direction==GDK_SCROLL_SMOOTH ? wheel.delta_y :
            wheel.direction==GDK_SCROLL_UP || wheel.direction==GDK_SCROLL_LEFT ? -1 : 1;
        if (!d) return false;
        if (prefs.wheel != bool(wheel.state&GDK_CONTROL_MASK))
            magnify(std::pow(0.8,d),wheel.x-w/2,wheel.y-h/2);
        else dispatch(d>0?"next":"previous");
    } else if (e->type==GDK_2BUTTON_PRESS && e->button.button==1) {
        dragging=false;
        dispatch("fullscreen");
    } else if (e->type==GDK_BUTTON_PRESS) {
        switch (e->button.button) {
            case 1: dragging=true; lastX=e->button.x; lastY=e->button.y; break;
            case 2: fit(mode==Zoom::actual?Zoom::fit:Zoom::actual); break;
            case 3: gtk_menu_popup_at_pointer(GTK_MENU(popup),e); break;
            case 8: dispatch("previous"); break;
            case 9: dispatch("next"); break;
            default: return false;
        }
    } else if (e->type==GDK_BUTTON_RELEASE) dragging=false;
    else if (e->type==GDK_MOTION_NOTIFY) {
        if (dragging) {
            dx+=e->motion.x-lastX; dy+=e->motion.y-lastY;
            lastX=e->motion.x; lastY=e->motion.y;
        } else if (mode==Zoom::width) dy=(.5-e->motion.y/h)*std::max(0.,scale()*doc.image.rows-h);
        else if (mode==Zoom::height) dx=(.5-e->motion.x/w)*std::max(0.,scale()*doc.image.cols-w);
        else return false;
        gtk_widget_queue_draw(canvas);
    } else return false;
    return true;
}
bool Viewer::key(GdkEventKey *e) {
    if (busy) return false;
    auto k=e->keyval;
    const bool ctrl=e->state&GDK_CONTROL_MASK,alt=e->state&GDK_MOD1_MASK;
    if (alt && (k==GDK_KEY_Left || k==GDK_KEY_Right || k==GDK_KEY_Up || k==GDK_KEY_Down)) {
        if (k==GDK_KEY_Left) dx+=60;
        if (k==GDK_KEY_Right) dx-=60;
        if (k==GDK_KEY_Up) dy+=60;
        if (k==GDK_KEY_Down) dy-=60;
        gtk_widget_queue_draw(canvas); return true;
    }
    if (alt) return false;
    if (ctrl) {
        if (k==GDK_KEY_q) dispatch("close");
        else if (k==GDK_KEY_KP_0 || k==GDK_KEY_0) dispatch("normal");
        else if (k==GDK_KEY_KP_Add || k==GDK_KEY_plus || k==GDK_KEY_equal) dispatch("in");
        else if (k==GDK_KEY_KP_Subtract || k==GDK_KEY_minus) dispatch("out");
        else return false;
        return true;
    }
    switch (k) {
        case GDK_KEY_Escape:
            if (slides) slideshow(false);
            else if (fullscreen) full(false);
            else if (marked.size()>1) { marked.clear(); update(); }
            else fit(Zoom::fit);
            break;
        case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add: dispatch("in"); break;
        case GDK_KEY_minus: case GDK_KEY_KP_Subtract: dispatch("out"); break;
        case GDK_KEY_0: case GDK_KEY_KP_0: dispatch("fit"); break;
        case GDK_KEY_1: case GDK_KEY_KP_1: dispatch(mode==Zoom::actual?"fit":"normal"); break;
        case GDK_KEY_Left: case GDK_KEY_BackSpace: case GDK_KEY_Page_Up: dispatch("previous"); break;
        case GDK_KEY_Right: case GDK_KEY_Page_Down: dispatch("next"); break;
        case GDK_KEY_space: dispatch(slides?"pause":(e->state&GDK_SHIFT_MASK?"previous":"next")); break;
        case GDK_KEY_Home: dispatch("first"); break;
        case GDK_KEY_End: dispatch("last"); break;
        case GDK_KEY_F11: dispatch("fullscreen"); break;
        case GDK_KEY_F5: dispatch("slides"); break;
        case GDK_KEY_F9: dispatch("gallery"); break;
        case GDK_KEY_p: if (slides) dispatch("pause"); else return false; break;
        default: return false;
    }
    return true;
}

size_t Viewer::capacity() const { return std::max(1,gtk_widget_get_allocated_width(strip)/tile); }
void Viewer::reveal() {
    auto n=capacity();
    if (index<first) first=index;
    if (index>=first+n) first=index-n+1;
    first=std::min(first,paths.size()>n ? paths.size()-n : size_t(0));
    gtk_widget_queue_draw(strip);
}
void Viewer::drawStrip(cairo_t *cr) {
    cairo_set_source_rgb(cr,.095,.11,.135); cairo_paint(cr);
    const size_t end=std::min(first+capacity(),paths.size());
    for (size_t i=first;i<end;++i) {
        int x=tile*int(i-first);
        bool selected=marked.count(i)!=0;
        if (i==index || selected) {
            cairo_set_source_rgb(cr,.11,.31,.41);
            cairo_rectangle(cr,x+3,4,tile-6,82); cairo_fill(cr);
            cairo_set_source_rgb(cr,.21,.77,.96);
            cairo_rectangle(cr,x+3,83,tile-6,3); cairo_fill(cr);
        }
        auto found=thumbs.find(paths[i]);
        if (found!=thumbs.end() && found->second) {
            auto *p=found->second.get();
            gdk_cairo_set_source_pixbuf(cr,p,x+(tile-gdk_pixbuf_get_width(p))/2,
                                       35-gdk_pixbuf_get_height(p)/2);
            cairo_paint(cr);
        }
        auto *layout=gtk_widget_create_pango_layout(strip,display(paths[i].filename()).c_str());
        pango_layout_set_width(layout,(tile-14)*PANGO_SCALE);
        pango_layout_set_ellipsize(layout,PANGO_ELLIPSIZE_MIDDLE);
        pango_layout_set_alignment(layout,PANGO_ALIGN_CENTER);
        cairo_set_source_rgb(cr,.91,.94,.97);
        gtk_render_layout(gtk_widget_get_style_context(strip),cr,x+7,64,layout);
        g_object_unref(layout);
    }
}
void Viewer::requestThumb() {
    if (pending.valid()) {
        if (pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        auto result=pending.get();
        if (result.epoch==epoch) {
            thumbs[result.file]=std::move(result.thumb);
            gtk_widget_queue_draw(strip);
        }
    }
    if (!gtk_widget_get_visible(strip)) return;
    const auto end=std::min(first+capacity(),paths.size());
    if (thumbs.size()>96) {
        auto begin=paths.begin()+first;
        for (auto it=thumbs.begin();it!=thumbs.end();) {
            if (std::find(begin,paths.begin()+end,it->first)==paths.begin()+end) it=thumbs.erase(it);
            else ++it;
        }
    }
    for (size_t i=first;i<end;++i) if (!thumbs.count(paths[i])) {
        pending=std::async(std::launch::async,[file=paths[i],current=epoch]{
            ThumbResult result{file,{},current};
            try {
                auto *thumb=Pictures().thumbnail(file,58);
                if (thumb) result.thumb=Thumb(thumb,g_object_unref);
            } catch (const std::exception &) {}
            return result;
        });
        break;
    }
}
void Viewer::select(size_t which,GdkModifierType state) {
    if (which>=paths.size()) return;
    if (state&GDK_SHIFT_MASK) {
        marked.clear();
        for (size_t i=std::min(anchor,which);i<=std::max(anchor,which);++i) marked.insert(i);
    } else if (state&GDK_CONTROL_MASK) {
        if (marked.empty()) marked.insert(index);
        if (!marked.erase(which)) marked.insert(which);
        anchor=which;
    } else { change(which); return; }
    if (marked.size()==1) { auto only=*marked.begin(); marked.clear(); change(only); }
    update();
}
bool Viewer::stripEvent(GdkEvent *e) {
    if (busy) return false;
    if (e->type==GDK_BUTTON_PRESS && e->button.button==1) {
        select(first+size_t(std::max(0.,e->button.x))/tile,GdkModifierType(e->button.state));
    } else if (e->type==GDK_SCROLL) {
        auto &s=e->scroll;
        const double d=s.direction==GDK_SCROLL_SMOOTH?s.delta_x+s.delta_y:
            s.direction==GDK_SCROLL_UP || s.direction==GDK_SCROLL_LEFT?-1:1;
        if (d>0 && first+capacity()<paths.size()) ++first;
        if (d<0 && first) --first;
        gtk_widget_queue_draw(strip);
    } else return false;
    return true;
}

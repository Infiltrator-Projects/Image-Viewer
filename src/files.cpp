// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <infiltratr/file_requester_gtk3.hpp>
#include <iomanip>
#include <sstream>

namespace fs=std::filesystem;
namespace {
void checkError(GError *error) {
    if (!error) return;
    Text text=error->message;
    g_error_free(error);
    throw std::runtime_error(text);
}
Path destination(GtkWindow *parent,const Path &folder,uint32_t mode,const Text &title) {
    char path[4096]{};
    int rc=infiltratr::request_path(parent,mode,title.c_str(),folder.c_str(),path,sizeof path);
    if (rc==IFR_CANCELLED) return {};
    if (rc!=IFR_OK) throw std::runtime_error("FileRequester could not select a destination. Check the library and folder.");
    return path;
}
void showList(GtkWidget *menu,const std::vector<Text> &files,Viewer *viewer) {
    auto *children=gtk_container_get_children(GTK_CONTAINER(menu));
    for (auto it=children;it;it=it->next) gtk_widget_destroy(GTK_WIDGET(it->data));
    g_list_free(children);
    if (files.empty()) {
        auto *empty=gtk_menu_item_new_with_label("No pictures");
        gtk_widget_set_sensitive(empty,FALSE);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),empty);
    }
    for (const auto &entry:files) {
        auto *item=gtk_menu_item_new_with_label(display(Path(entry).filename()).c_str());
        gtk_widget_set_tooltip_text(item,display(entry).c_str());
        g_object_set_data_full(G_OBJECT(item),"path",g_strdup(entry.c_str()),g_free);
        g_signal_connect(item,"activate",G_CALLBACK(+[](GtkWidget *w,Viewer *v) {
            if (v->busy) return;
            Path file=static_cast<const char *>(g_object_get_data(G_OBJECT(w),"path"));
            v->busy=true;
            try { v->open({file}); }
            catch (const std::exception &e) { v->message("Cannot open picture",e.what()); }
            v->busy=false;
        }),viewer);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
    }
    gtk_widget_show_all(menu);
}
}
void Viewer::recentLists() {
    showList(recentMenu,prefs.recent,this);
    showList(savedMenu,prefs.favourites,this);
}
bool Viewer::save(bool as) {
    ImageProviders providers;
    if (doc.dirty() && !providers.writes(doc.image.module)) as=true;
    const auto formats=providers.extensions(true);
    if (doc.dirty() && formats.empty())
        throw std::runtime_error("No installed image provider can save edits. The original is unchanged.");
    Path target=doc.path;
    if (as) {
        Text title=formats.empty()?"Save a copy":"Save As — "+join(formats,", ");
        target=destination(win(),folder,IFR_SAVE_AS,title);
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
        body+="\n\nEncoding saves a single 8-bit picture. Metadata is omitted. Lossy formats may change colours, "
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
    thumbs.erase(target); ++epoch;
    install(std::move(next));
    return true;
}
void Viewer::batch() {
    // A numbered export never renames, removes or overwrites any input.
    if (doc.dirty()) throw std::runtime_error("Save or undo the current edit before exporting a group.");
    auto dir=destination(win(),folder,IFR_FOLDER,"Choose a destination for the selected pictures");
    if (dir.empty()) return;
    ImageProviders providers;
    auto *d=gtk_dialog_new_with_buttons("Save selected pictures",win(),GTK_DIALOG_MODAL,
        "_Cancel",GTK_RESPONSE_CANCEL,"_Save copies",GTK_RESPONSE_ACCEPT,nullptr);
    auto *box=column(10); margin(box,18);
    auto *prefix=gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(prefix),"Picture ");
    auto *number=gtk_spin_button_new_with_range(0,999999,1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(number),1);
    auto *type=gtk_combo_box_text_new();
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(type),"original","Original files including metadata");
    for (auto &ext:providers.extensions(true))
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(type),ext.c_str(),("Convert to ."+ext).c_str());
    gtk_combo_box_set_active(GTK_COMBO_BOX(type),0);
    pack(box,gtk_label_new((std::to_string(marked.size())+" pictures   ·   "+display(dir)).c_str()));
    pack(box,gtk_label_new("Filename prefix")); pack(box,prefix);
    pack(box,gtk_label_new("Start numbering at")); pack(box,number); pack(box,type);
    pack(box,gtk_label_new("Converted copies contain only the displayed pixels."));
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),box);
    gtk_widget_show_all(d);
    int result=gtk_dialog_run(GTK_DIALOG(d));
    Text pre=gtk_entry_get_text(GTK_ENTRY(prefix));
    int n=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(number));
    Text format=gtk_combo_box_get_active_id(GTK_COMBO_BOX(type));
    gtk_widget_destroy(d);
    if (result!=GTK_RESPONSE_ACCEPT) return;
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
    message("Export complete",std::to_string(done)+" pictures saved in "+display(dir),GTK_MESSAGE_INFO);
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
    GError *error=nullptr;
    Text reason;
    for (auto &[path,identity]:files) {
        if (!identity.present || !S_ISREG(identity.st.st_mode) || !identity.matches(path)) {
            reason="A selected file was changed, missing or linked."; break;
        }
        GFile *file=g_file_new_for_path(path.c_str());
        gboolean ok=permanent?g_file_delete(file,nullptr,&error):g_file_trash(file,nullptr,&error);
        g_object_unref(file);
        if (!ok) break;
        paths.erase(std::remove(paths.begin(),paths.end(),path),paths.end());
        auto &recent=prefs.recent;
        recent.erase(std::remove(recent.begin(),recent.end(),path.string()),recent.end());
        thumbs.erase(path);
    }
    ++epoch; marked.clear();
    const auto at=std::find(paths.begin(),paths.end(),doc.path);
    if (at==paths.end()) {
        doc=Document{};
        premultiplied.clear();
        first=0;
        index=paths.empty()?0:std::min(index,paths.size()-1);
        while (!paths.empty()) {
            Document next;
            try { next.open(ImageProviders(),paths[index]); }
            catch (const std::exception &) { paths.erase(paths.begin()+index); index=0; continue; }
            install(std::move(next)); break;
        }
        if (paths.empty()) { recentLists(); if (slides) slideshow(false); }
    } else index=size_t(at-paths.begin());
    anchor=index; reveal(); prefs.store();
    checkError(error);
    if (!reason.empty()) throw std::runtime_error(reason);
}

void Viewer::openWith() {
    auto *file=g_file_new_for_path(doc.path.c_str());
    auto *d=gtk_app_chooser_dialog_new(win(),GTK_DIALOG_MODAL,file);
    gtk_app_chooser_dialog_set_heading(GTK_APP_CHOOSER_DIALOG(d),"Open the saved picture with another application");
    GError *error=nullptr;
    if (gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_OK) {
        auto *app=gtk_app_chooser_get_app_info(GTK_APP_CHOOSER(d));
        if (app) {
            GList files{file,nullptr,nullptr};
            g_app_info_launch(app,&files,nullptr,&error);
            g_object_unref(app);
        }
    }
    g_object_unref(file);
    gtk_widget_destroy(d);
    checkError(error);
}
void Viewer::showFolder() {
    auto uri=consume(g_filename_to_uri(folder.c_str(),nullptr,nullptr));
    GError *error=nullptr;
    gtk_show_uri_on_window(win(),uri.c_str(),GDK_CURRENT_TIME,&error);
    checkError(error);
}
void Viewer::background() {
    if (doc.dirty()) throw std::runtime_error("Save the changes before setting the desktop background.");
    auto *source=g_settings_schema_source_get_default();
    const char *desktop=g_getenv("XDG_CURRENT_DESKTOP");
    const Text session=desktop?desktop:"";
    const char *schema=session.find("Cinnamon")!=Text::npos?"org.cinnamon.desktop.background":
                       session.find("MATE")!=Text::npos?"org.mate.background":
                       session.find("GNOME")!=Text::npos?"org.gnome.desktop.background":nullptr;
    auto *definition=source && schema?g_settings_schema_source_lookup(source,schema,TRUE):nullptr;
    if (!definition) throw std::runtime_error("Desktop background settings are unavailable in this session.");
    bool uri=g_settings_schema_has_key(definition,"picture-uri");
    const char *key=uri?"picture-uri":"picture-filename";
    if (!g_settings_schema_has_key(definition,key)) {
        g_settings_schema_unref(definition);
        throw std::runtime_error("This desktop does not expose a picture setting.");
    }
    if (confirm("Desktop background","Use “"+display(doc.path.filename())+"” as your desktop background?","_Set background")) {
        auto *settings=g_settings_new_full(definition,nullptr,nullptr);
        Text value=uri?consume(g_filename_to_uri(doc.path.c_str(),nullptr,nullptr)):doc.path.string();
        bool written=!value.empty() && g_settings_set_string(settings,key,value.c_str());
        if (written && g_settings_schema_has_key(definition,"picture-uri-dark"))
            written=g_settings_set_string(settings,"picture-uri-dark",value.c_str());
        g_object_unref(settings);
        g_settings_schema_unref(definition);
        if (!written) throw std::runtime_error("The desktop did not accept the new background.");
        return;
    }
    g_settings_schema_unref(definition);
}
void Viewer::copy() {
    const auto &im=doc.image;
    auto *pix=gdk_pixbuf_new(GDK_COLORSPACE_RGB,TRUE,8,im.cols,im.rows);
    if (!pix) throw std::runtime_error("Insufficient space for the clipboard.");
    for (int y=0;y<im.rows;++y) {
        auto *row=gdk_pixbuf_get_pixels(pix)+size_t(y)*gdk_pixbuf_get_rowstride(pix);
        for (int x=0;x<im.cols;++x) {
            const uint32_t p=im.pixels[size_t(y)*im.cols+x];
            *row++=p>>16; *row++=p>>8; *row++=p; *row++=p>>24;
        }
    }
    auto *clipboard=gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_image(clipboard,pix);
    gtk_clipboard_set_can_store(clipboard,nullptr,0);
    g_object_unref(pix);
}
void Viewer::print() {
    auto *job=gtk_print_operation_new();
    gtk_print_operation_set_job_name(job,display(doc.path.filename()).c_str());
    gtk_print_operation_set_n_pages(job,1);
    gtk_print_operation_set_embed_page_setup(job,TRUE);
    if (printSettings) gtk_print_operation_set_print_settings(job,printSettings);
    g_signal_connect(job,"draw-page",G_CALLBACK(+[](GtkPrintOperation *,GtkPrintContext *ctx,gint,Viewer *v){
        auto &im=v->doc.image;
        auto *cr=gtk_print_context_get_cairo_context(ctx);
        const double w=gtk_print_context_get_width(ctx);
        const double h=gtk_print_context_get_height(ctx);
        const double s=std::min(w/im.cols,h/im.rows);
        auto *bits=v->premultiplied.empty()?im.pixels.data():v->premultiplied.data();
        auto *page=cairo_image_surface_create_for_data(reinterpret_cast<unsigned char *>(bits),
                         CAIRO_FORMAT_ARGB32,im.cols,im.rows,im.cols*4);
        cairo_translate(cr,(w-s*im.cols)/2,(h-s*im.rows)/2);
        cairo_scale(cr,s,s);
        cairo_set_source_surface(cr,page,0,0);
        cairo_paint(cr); cairo_surface_destroy(page);
    }),this);
    GError *error=nullptr;
    auto result=gtk_print_operation_run(job,GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG,win(),&error);
    if (result==GTK_PRINT_OPERATION_RESULT_APPLY) {
        if (printSettings) g_object_unref(printSettings);
        printSettings=gtk_print_operation_get_print_settings(job);
        if (printSettings) g_object_ref(printSettings);
    }
    g_object_unref(job);
    checkError(error);
}

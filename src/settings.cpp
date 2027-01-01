// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <cstring>

namespace {
Path settingsPath() { return Path(g_get_user_config_dir())/"infiltrator"/"image-viewer.ini"; }
constexpr auto group="Image Viewer";
struct Option { const char *name; bool Settings::*member; };
const Option options[]={
    {"Toolbar",&Settings::toolbar},{"Status",&Settings::status},{"Gallery",&Settings::gallery},
    {"Sidebar",&Settings::sidebar},{"Show hidden pictures",&Settings::hidden},
    {"Smooth scaled pictures",&Settings::smooth},{"Mouse wheel zooms instead of browsing",&Settings::wheel},
    {"Remember recent pictures",&Settings::remember},{"Repeat slideshow",&Settings::loop},
    {"Shuffle pictures",&Settings::shuffle},{"Enlarge small pictures during a slideshow",&Settings::expand}
};
Text pretty(const Action &a) {
    Text text=a.title;
    text.erase(std::remove(text.begin(),text.end(),'_'),text.end());
    return text;
}
GtkWidget *intro(const char *title) {
    auto *widget=gtk_label_new(nullptr);
    gtk_label_set_markup(GTK_LABEL(widget),(Text("<b>")+title+"</b>").c_str());
    gtk_label_set_xalign(GTK_LABEL(widget),0);
    return widget;
}
GtkWidget *pairRow(GtkWidget *parent,const char *name,GtkWidget *control) {
    auto *line=row(10);
    auto *field=gtk_label_new(name);
    gtk_label_set_xalign(GTK_LABEL(field),0);
    pack(line,field,true); pack(line,control); pack(parent,line);
    return control;
}
GtkWidget *colourButton(const Text &name) {
    GdkRGBA colour{};
    gdk_rgba_parse(&colour,name.c_str());
    return gtk_color_button_new_with_rgba(&colour);
}
Text readColour(GtkWidget *button) {
    GdkRGBA rgba{};
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(button),&rgba);
    return consume(gdk_rgba_to_string(&rgba));
}
std::vector<Text> readList(GKeyFile *file,const char *name) {
    auto **items=g_key_file_get_string_list(file,group,name,nullptr,nullptr);
    std::vector<Text> result;
    for (size_t k=0;items && items[k] && k<256;++k)
        if (*items[k] && std::find(result.begin(),result.end(),items[k])==result.end())
            result.emplace_back(items[k]);
    g_strfreev(items);
    return result;
}
bool historyEnabled() {
    gboolean enabled=TRUE;
    g_object_get(gtk_settings_get_default(),"gtk-recent-files-enabled",&enabled,nullptr);
    return enabled;
}
}
void Settings::load() {
    auto *file=g_key_file_new();
    if (g_key_file_load_from_file(file,settingsPath().c_str(),G_KEY_FILE_NONE,nullptr)) {
        auto has=[&](const char *key){return g_key_file_has_key(file,group,key,nullptr);};
        for (auto option:options) if (has(option.name))
            this->*option.member=g_key_file_get_boolean(file,group,option.name,nullptr);
        if (has("Interval")) seconds=std::clamp(g_key_file_get_integer(file,group,"Interval",nullptr),1,100);
        if (has("Transparency")) transparent=std::clamp(g_key_file_get_integer(file,group,"Transparency",nullptr),0,2);
        if (has("Background")) background=consume(g_key_file_get_string(file,group,"Background",nullptr));
        if (has("Matte")) matte=consume(g_key_file_get_string(file,group,"Matte",nullptr));
        if (remember && historyEnabled()) recent=readList(file,"Recent");
        favourites=readList(file,"Favourites");
        std::vector<Text> order;
        for (auto &item:readList(file,"Buttons"))
            for (auto a=actions;a->id;++a) if (item==a->id && *a->icon) order.push_back(item);
        if (!order.empty()) tools=std::move(order);
    }
    if (!historyEnabled()) remember=false;
    g_key_file_unref(file);
}
void Settings::store() const {
    Path name=settingsPath();
    if (g_mkdir_with_parents(name.parent_path().c_str(),0700)) return;
    auto *file=g_key_file_new();
    for (auto option:options) g_key_file_set_boolean(file,group,option.name,this->*option.member);
    g_key_file_set_integer(file,group,"Interval",seconds);
    g_key_file_set_integer(file,group,"Transparency",transparent);
    g_key_file_set_string(file,group,"Background",background.c_str());
    g_key_file_set_string(file,group,"Matte",matte.c_str());
    auto storeList=[&](const char *key,const std::vector<Text> &list) {
        std::vector<const char *> values;
        for (auto &item:list) if (g_utf8_validate(item.c_str(),-1,nullptr)) values.push_back(item.c_str());
        if (!values.empty()) g_key_file_set_string_list(file,group,key,values.data(),values.size());
    };
    if (remember && historyEnabled()) storeList("Recent",recent);
    storeList("Favourites",favourites); storeList("Buttons",tools);
    gsize n=0;
    auto *data=g_key_file_to_data(file,&n,nullptr);
    g_file_set_contents_full(name.c_str(),data,n,G_FILE_SET_CONTENTS_CONSISTENT,0600,nullptr);
    g_free(data); g_key_file_unref(file);
}

void Viewer::updateDetails(GtkWidget *box) {
    auto *fields=gtk_container_get_children(GTK_CONTAINER(box));
    for (auto *item=fields;item;item=item->next) gtk_widget_destroy(GTK_WIDGET(item->data));
    g_list_free(fields);
    auto field=[&](const Text &name,const Text &value) {
        auto *pair=column(2);
        auto *tag=gtk_label_new(name.c_str());
        gtk_widget_set_name(tag,"field"); gtk_label_set_xalign(GTK_LABEL(tag),0);
        auto *line=gtk_label_new(value.c_str());
        gtk_label_set_selectable(GTK_LABEL(line),TRUE);
        gtk_label_set_xalign(GTK_LABEL(line),0);
        gtk_label_set_line_wrap(GTK_LABEL(line),TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(line),PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(GTK_LABEL(line),26);
        pack(pair,tag); pack(pair,line); pack(box,pair);
    };
    pack(box,intro("Picture details"));
    auto &im=doc.image;
    field("Filename",display(doc.path.filename()));
    field("Dimensions",std::to_string(im.cols)+" × "+std::to_string(im.rows)+" pixels");
    field("File size",consume(g_format_size_full(doc.original.st.st_size,G_FORMAT_SIZE_IEC_UNITS)));
    field("Format",im.name);
    field("Folder",display(doc.path.parent_path()));
    auto *date=g_date_time_new_from_unix_local(doc.original.st.st_mtime);
    if (date) { field("Modified",consume(g_date_time_format(date,"%x %X"))); g_date_time_unref(date); }
    if (im.depth) field("Depth",std::to_string(im.depth)+" bits per channel");
    field("Alpha channel",im.alpha?"Yes":"No");
    if (im.frames>1) field("Frames",std::to_string(im.frames));
    if (!im.tags.empty()) pack(box,intro("Metadata"));
    for (auto &[k,v]:im.tags)
        if (g_utf8_validate(k.c_str(),-1,nullptr) && g_utf8_validate(v.c_str(),-1,nullptr)) field(k,v);
    field("Provider",im.module);
    gtk_widget_show_all(box);
}
void Viewer::info() {
    auto *d=gtk_dialog_new_with_buttons("Image Properties",win(),GTK_DIALOG_MODAL,"_Close",GTK_RESPONSE_CLOSE,nullptr);
    auto *scroll=gtk_scrolled_window_new(nullptr,nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    auto *box=column(10); margin(box,18);
    gtk_container_add(GTK_CONTAINER(scroll),box);
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),scroll,true);
    gtk_window_set_default_size(GTK_WINDOW(d),390,500);
    updateDetails(box);
    gtk_widget_show_all(d); gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
}

void Viewer::makeDefault(GtkWindow *parent) {
    const auto extensions=ImageProviders().extensions();
    if (extensions.empty()) throw std::runtime_error("Install an image provider before choosing default formats.");
    GList *apps=g_app_info_get_all();
    GAppInfo *ourApp=nullptr;
    for (auto i=apps;i;i=i->next) {
        auto *app=G_APP_INFO(i->data);
        if (!g_strcmp0(g_app_info_get_id(app),"image-viewer.desktop") &&
            !g_strcmp0(g_app_info_get_executable(app),"/Programs/image-viewer")) {
            ourApp=G_APP_INFO(g_object_ref(app)); break;
        }
    }
    g_list_free_full(apps,g_object_unref);
    if (!ourApp) throw std::runtime_error("The installed Image Viewer desktop entry is unavailable.");
    Fields types;
    for (const auto &ext:extensions) {
        Text mime=consume(g_content_type_guess(("picture."+ext).c_str(),nullptr,0,nullptr));
        if (mime.rfind("image/",0)!=0) continue;
        auto it=std::find_if(types.begin(),types.end(),[&](auto &pair){ return pair.first==mime; });
        if (it==types.end()) types.emplace_back(mime,"."+ext);
        else it->second+=", ."+ext;
    }
    auto *d=gtk_dialog_new_with_buttons("Default image viewer",parent,GTK_DIALOG_MODAL,
        "_Cancel",GTK_RESPONSE_CANCEL,"_Set defaults",GTK_RESPONSE_ACCEPT,nullptr);
    auto *contents=column(10); margin(contents,16);
    pack(contents,gtk_label_new("Use Infiltrator Image Viewer for these file types in your account."));
    std::vector<GtkWidget *> checks;
    for (auto &[type,ext]:types) {
        auto *check=gtk_check_button_new_with_label((ext+"    ·    "+type).c_str());
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check),TRUE);
        checks.push_back(check); pack(contents,check);
    }
    gtk_dialog_set_response_sensitive(GTK_DIALOG(d),GTK_RESPONSE_ACCEPT,!types.empty());
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),contents);
    gtk_widget_show_all(d);
    std::vector<Text> failed;
    if (gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_ACCEPT)
        for (size_t i=0;i<types.size();++i) if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(checks[i]))) {
            auto *mime=types[i].first.c_str();
            bool ok=g_app_info_set_as_default_for_type(ourApp,mime,nullptr);
            auto *selected=g_app_info_get_default_for_type(mime,FALSE);
            if (!ok || !selected || !g_app_info_equal(ourApp,selected)) failed.push_back(types[i].second);
            if (selected) g_object_unref(selected);
        }
    g_object_unref(ourApp); gtk_widget_destroy(d);
    if (!failed.empty()) throw std::runtime_error("Could not set defaults for "+join(failed,", "));
}
void Viewer::preferences() {
    auto *d=gtk_dialog_new_with_buttons("Preferences",win(),GTK_DIALOG_MODAL,"_Cancel",GTK_RESPONSE_CANCEL,
                                        "_Apply",GTK_RESPONSE_ACCEPT,nullptr);
    auto *box=column(8); margin(box,16);
    pack(box,intro("Viewing"));
    auto *bg=pairRow(box,"Background",colourButton(prefs.background));
    auto *trans=gtk_combo_box_text_new();
    for (auto item:{"Background","Checkerboard","Custom colour"}) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(trans),item);
    gtk_combo_box_set_active(GTK_COMBO_BOX(trans),prefs.transparent);
    pairRow(box,"Transparent pixels",trans);
    auto *matte=pairRow(box,"Custom colour",colourButton(prefs.matte));
    std::map<bool *,GtkWidget *> bindings;
    for (size_t i=4;i<std::size(options);++i) {
        if (i==8) pack(box,intro("Slideshow"));
        auto *check=gtk_check_button_new_with_label(options[i].name);
        auto *value=&(prefs.*options[i].member);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check),*value);
        if (value==&prefs.remember && !historyEnabled()) gtk_widget_set_sensitive(check,FALSE);
        bindings[value]=check; pack(box,check);
    }
    auto *interval=pairRow(box,"Seconds per picture",gtk_spin_button_new_with_range(1,100,1));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(interval),prefs.seconds);
    auto *defaults=gtk_button_new_with_mnemonic("Choose _default image formats…");
    g_signal_connect(defaults,"clicked",G_CALLBACK(+[](GtkWidget *button,Viewer *v){
        try { v->makeDefault(GTK_WINDOW(gtk_widget_get_toplevel(button))); } catch (const std::exception &e) { v->message("Desktop defaults",e.what()); }
    }),this);
    pack(box,defaults);
    auto *clear=gtk_button_new_with_label("Clear recent pictures");
    g_signal_connect_swapped(clear,"clicked",G_CALLBACK(+[](Viewer *v){
        v->prefs.recent.clear(); v->recentLists(); v->prefs.store();
    }),this);
    pack(box,clear);
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),box);
    gtk_widget_show_all(d);
    bool rescan=false;
    if (gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_ACCEPT) {
        bool was=prefs.hidden;
        for (auto &[option,control]:bindings) *option=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(control));
        rescan=was!=prefs.hidden;
        prefs.background=readColour(bg);
        prefs.matte=readColour(matte);
        prefs.transparent=gtk_combo_box_get_active(GTK_COMBO_BOX(trans));
        prefs.seconds=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(interval));
        if (!prefs.remember) { prefs.recent.clear(); recentLists(); }
        prefs.store(); schedule();
    }
    gtk_widget_destroy(d);
    if (rescan && !doc.dirty()) reload(true);
}
void Viewer::editTools() {
    auto *d=gtk_dialog_new_with_buttons("Edit Toolbar",win(),GTK_DIALOG_MODAL,"_Reset",1,
                                        "_Cancel",GTK_RESPONSE_CANCEL,"_Apply",GTK_RESPONSE_ACCEPT,nullptr);
    auto *box=column(6); margin(box,14);
    pack(box,gtk_label_new("Tick the commands to show. Drag rows to change the order."));
    GtkListStore *list=gtk_list_store_new(3,G_TYPE_BOOLEAN,G_TYPE_STRING,G_TYPE_STRING);
    auto *view=gtk_tree_view_new_with_model(GTK_TREE_MODEL(list));
    g_object_unref(list);
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(view),FALSE);
    gtk_tree_view_set_reorderable(GTK_TREE_VIEW(view),TRUE);
    auto *toggle=gtk_cell_renderer_toggle_new();
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(view),0,"Show",toggle,"active",0,nullptr);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(view),1,"Command",gtk_cell_renderer_text_new(),"text",1,nullptr);
    g_signal_connect(toggle,"toggled",G_CALLBACK(+[](GtkCellRendererToggle *,gchar *path,GtkListStore *model){
        GtkTreeIter iter;
        if (gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(model),&iter,path)) {
            gboolean active=FALSE;
            gtk_tree_model_get(GTK_TREE_MODEL(model),&iter,0,&active,-1);
            gtk_list_store_set(model,&iter,0,!active,-1);
        }
    }),list);
    auto fill=[&](const std::vector<Text> &ids) {
        gtk_list_store_clear(list);
        auto add=[&](const Action &a,bool selected) {
            GtkTreeIter it;
            gtk_list_store_insert_with_values(list,&it,-1,0,selected,1,pretty(a).c_str(),2,a.id,-1);
        };
        for (auto &id:ids) add(action(id),true);
        for (auto a=actions;a->id;++a)
            if (*a->icon && std::find(ids.begin(),ids.end(),a->id)==ids.end()) add(*a,false);
    };
    fill(prefs.tools);
    auto *scroll=gtk_scrolled_window_new(nullptr,nullptr);
    gtk_widget_set_size_request(scroll,350,350);
    gtk_container_add(GTK_CONTAINER(scroll),view);
    pack(box,scroll,true);
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),box,true);
    gtk_widget_show_all(d);
    for (;;) {
        int result=gtk_dialog_run(GTK_DIALOG(d));
        if (result==1) { fill(Settings{}.tools); continue; }
        if (result==GTK_RESPONSE_ACCEPT) {
            std::vector<Text> order;
            GtkTreeIter it;
            auto *model=GTK_TREE_MODEL(list);
            if (gtk_tree_model_get_iter_first(model,&it)) do {
                gboolean active=FALSE; char *id=nullptr;
                gtk_tree_model_get(model,&it,0,&active,2,&id,-1);
                if (active) order.push_back(id);
                g_free(id);
            } while (gtk_tree_model_iter_next(model,&it));
            if (order.empty()) continue;
            prefs.tools=order; prefs.toolbar=true; prefs.store(); buildToolbar();
        }
        break;
    }
    gtk_widget_destroy(d);
}
void Viewer::help() {
    auto *d=gtk_dialog_new_with_buttons("Keyboard Shortcuts",win(),GTK_DIALOG_MODAL,"_Close",GTK_RESPONSE_CLOSE,nullptr);
    auto *view=gtk_scrolled_window_new(nullptr,nullptr);
    auto *box=column(8); margin(box,18);
    gtk_container_add(GTK_CONTAINER(view),box);
    pack(gtk_dialog_get_content_area(GTK_DIALOG(d)),view,true);
    for (auto a=actions;a->id;++a) if (*a->keys) {
        guint key=0; GdkModifierType mods{};
        gtk_accelerator_parse(a->keys,&key,&mods);
        pairRow(box,pretty(*a).c_str(),gtk_label_new(consume(gtk_accelerator_get_label(key,mods)).c_str()));
    }
    pairRow(box,"Toggle fit and actual size",gtk_label_new("1"));
    pairRow(box,"Pan when zoomed",gtk_label_new("Alt + arrows"));
    pairRow(box,"Leave full screen or slideshow",gtk_label_new("Esc"));
    gtk_window_set_default_size(GTK_WINDOW(d),425,480);
    gtk_widget_show_all(d); gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
}

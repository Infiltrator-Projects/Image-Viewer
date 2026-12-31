// SPDX-License-Identifier: GPL-3.0-or-later
// Optional projection into an application's existing GTK 3 window.
// Only the host compiles this adapter. FileRequester.so owns each session.
#pragma once
#include <infiltratr/file_requester_v1.h>
#include <gtk/gtk.h>
#include <dlfcn.h>
#include <algorithm>
#include <deque>
#include <vector>
#include <memory>
#include <string>

namespace infiltratr {
namespace requester {
/* Optional presentation for Open only. The application supplies a fresh
 * instance on each navigation / refresh. Calls run serially on a worker.
 * Return a new pixbuf (or null) with both dimensions at most 'edge'. */
struct OpenFiles {
    virtual ~OpenFiles() = default;
    virtual bool accepts(const std::string &path) = 0;
    virtual GdkPixbuf *thumbnail(const std::string &path, int edge) = 0;
    virtual const char *empty_message() const { return "No matching files in this folder."; }
};
using OpenFactory = std::shared_ptr<OpenFiles> (*)();

class Window {
    GtkWindow *parent;
    GtkWidget *dialog{}, *location{}, *name{}, *tree{}, *notice{}, *hidden{}, *up{};
    GtkListStore *store{};
    std::string last_dir, typed;
    enum { ICON, LABEL, ROW, DIRECTORY, THUMB, PREVIEW, READY };
    OpenFactory factory;
    GtkWidget *preview{}, *caption{};
    const IfrViewV1 *view{};
    std::shared_ptr<OpenFiles> files;
    size_t next{}, included{};
    bool busy{};
    std::deque<GtkTreeIter> recent;

    void append(size_t i) {
        const auto &item = view->entries[i];
        GtkTreeIter it;
        char *label = g_filename_display_name(item.name);
        gtk_list_store_insert_with_values(store, &it, -1,
            ICON, item.folder ? "folder-symbolic" : "text-x-generic-symbolic",
            LABEL, label, ROW, static_cast<guint>(i), DIRECTORY, item.folder != 0, -1);
        g_free(label);
    }
    void selection() {
        if (!preview) return;
        GtkTreeIter it;
        auto *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
        GdkPixbuf *pix = nullptr;
        char *label = nullptr;
        gboolean folder = FALSE, ready = FALSE;
        if (gtk_tree_selection_get_selected(sel, nullptr, &it))
            gtk_tree_model_get(GTK_TREE_MODEL(store), &it, PREVIEW, &pix, LABEL, &label,
                               DIRECTORY, &folder, READY, &ready, -1);
        if (pix) {
            gtk_image_set_from_pixbuf(GTK_IMAGE(preview), pix);
            g_object_unref(pix);
        } else {
            gtk_image_set_from_icon_name(GTK_IMAGE(preview), folder ?
                "folder-symbolic" : "image-x-generic-symbolic", GTK_ICON_SIZE_DIALOG);
        }
        gtk_label_set_text(GTK_LABEL(caption), !label ? "Select a file to preview" :
                           ready && !pix ? "Preview unavailable" : label);
        g_free(label);
    }
    struct Work {
        Window *owner;
        std::weak_ptr<int> session;
        std::shared_ptr<OpenFiles> files;
        std::vector<std::pair<size_t, std::string>> rows;
        std::string path;
        GtkTreeIter iter{};
        GdkPixbuf *pix{};
        ~Work() { if (pix) g_object_unref(pix); }
    };
    // All GTK state stays on the UI thread. Never keep a borrowed directory
    // or row name in a background job after the dialog changes location.
    std::shared_ptr<int> session;
    static void run(GTask *task, gpointer, gpointer data, GCancellable *) {
        auto &job = *static_cast<Work *>(data);
        try {
            if (!job.path.empty()) job.pix = job.files->thumbnail(job.path, 208);
            else for (auto &entry : job.rows) {
                if (job.session.expired()) break;
                if (!job.files->accepts(entry.second)) entry.second.clear();
            }
            g_task_return_boolean(task, TRUE);
        } catch (...) { g_task_return_boolean(task, FALSE); }
    }
    static void done(GObject *, GAsyncResult *result, gpointer) {
        auto &job = *static_cast<Work *>(g_task_get_task_data(G_TASK(result)));
        if (job.session.expired()) return;
        auto &self = *job.owner;
        bool success = g_task_propagate_boolean(G_TASK(result), nullptr);
        if (job.path.empty()) {
            if (success) for (const auto &entry : job.rows) {
                if (entry.second.empty()) continue;
                self.append(entry.first);
                ++self.included;
            }
            if (self.next == self.view->count) self.status();
        } else {
            auto *p = job.pix;
            if (p) {
                int w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
                double ratio = std::min(60.0 / w, 46.0 / h);
                auto *small = gdk_pixbuf_scale_simple(p, std::max(1, int(w * ratio + 0.5)),
                    std::max(1, int(h * ratio + 0.5)), GDK_INTERP_BILINEAR);
                gtk_list_store_set(self.store, &job.iter, THUMB, small, PREVIEW, p, -1);
                g_object_unref(small);
            }
            gtk_list_store_set(self.store, &job.iter, READY, TRUE, -1);
            self.recent.push_back(job.iter);
            if (self.recent.size() > std::max<size_t>(48, gtk_widget_get_allocated_height(self.tree) / 56 + 6)) {
                gtk_list_store_set(self.store, &self.recent.front(), THUMB, nullptr,
                                   PREVIEW, nullptr, READY, FALSE, -1);
                self.recent.pop_front();
            }
            self.selection();
        }
        self.busy = false;
        self.pump();
    }
    bool pending(GtkTreeIter &it) {
        gboolean folder = FALSE, ready = FALSE;
        gtk_tree_model_get(GTK_TREE_MODEL(store), &it, DIRECTORY, &folder, READY, &ready, -1);
        return !folder && !ready;
    }
    bool visible(GtkTreeIter &it) {
        auto *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
        if (gtk_tree_selection_get_selected(sel, nullptr, &it) && pending(it)) return true;
        GtkTreePath *start = nullptr, *end = nullptr;
        if (!gtk_tree_view_get_visible_range(GTK_TREE_VIEW(tree), &start, &end)) return false;
        int n = gtk_tree_path_get_indices(end)[0] - gtk_tree_path_get_indices(start)[0] + 1;
        bool found = gtk_tree_model_get_iter(GTK_TREE_MODEL(store), &it, start);
        gtk_tree_path_free(start);
        gtk_tree_path_free(end);
        while (found && n-- > 0) {
            if (pending(it)) return true;
            found = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &it);
        }
        return false;
    }
    void status() {
        if (*view->message) return;
        auto text = included ? std::to_string(included) + (included == 1 ? " file" : " files") :
                                std::string(files->empty_message());
        if (text != gtk_label_get_text(GTK_LABEL(notice))) gtk_label_set_text(GTK_LABEL(notice), text.c_str());
    }
    void pump() {
        if (!session || busy) return;
        busy = true;
        auto job = std::make_unique<Work>();
        job->owner = this;
        job->session = session;
        job->files = files;
        auto prefix = last_dir == "/" ? last_dir : last_dir + "/";
        if (visible(job->iter)) {
            guint row{};
            gtk_tree_model_get(GTK_TREE_MODEL(store), &job->iter, ROW, &row, -1);
            job->path = prefix + view->entries[row].name;
        } else {
            while (next < view->count && job->rows.size() < 64) {
                const auto &item = view->entries[next];
                if (item.folder) append(next);
                else job->rows.emplace_back(next, prefix + item.name);
                ++next;
            }
            if (job->rows.empty()) {
                status();
                busy = false;
                return;
            }
        }
        auto *task = g_task_new(nullptr, nullptr, done, nullptr);
        g_task_set_task_data(task, job.release(), +[](void *p) { delete static_cast<Work *>(p); });
        g_task_run_in_thread(task, run);
        g_object_unref(task);
    }
    static void enter(GtkEntry *, gpointer data) {
        gtk_dialog_response(GTK_DIALOG(data), IFR_ENTER);
    }
    static void activate(GtkTreeView *, GtkTreePath *, GtkTreeViewColumn *, gpointer data) {
        gtk_dialog_response(GTK_DIALOG(data), IFR_ACTIVATE);
    }
    static gboolean key(GtkWidget *, GdkEventKey *event, gpointer data) {
        auto &self = *static_cast<Window *>(data);
        auto k = gdk_keyval_to_lower(event->keyval);
        if (event->state & GDK_CONTROL_MASK) {
            if (k == GDK_KEY_l) {
                gtk_widget_grab_focus(self.location);
                gtk_editable_select_region(GTK_EDITABLE(self.location), 0, -1);
                return TRUE;
            }
            if (k == GDK_KEY_h) {
                gtk_dialog_response(GTK_DIALOG(self.dialog), IFR_HIDDEN);
                return TRUE;
            }
        }
        if (k == GDK_KEY_F5) gtk_dialog_response(GTK_DIALOG(self.dialog), IFR_REFRESH);
        else if ((event->state & GDK_MOD1_MASK) && k == GDK_KEY_Up)
            gtk_dialog_response(GTK_DIALOG(self.dialog), IFR_UP);
        else if (k == GDK_KEY_Escape)
            gtk_dialog_response(GTK_DIALOG(self.dialog), GTK_RESPONSE_CANCEL);
        else return FALSE;
        return TRUE;
    }
    static GtkWidget *button(GtkWidget *bar, GtkWidget *dialog, const char *icon,
                             const char *text, int action) {
        auto *b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON);
        gtk_widget_set_tooltip_text(b, text);
        atk_object_set_name(gtk_widget_get_accessible(b), text);
        g_object_set_data(G_OBJECT(b), "ifr-action", GINT_TO_POINTER(action));
        g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton *src, gpointer dst) {
            auto response = g_object_get_data(G_OBJECT(src), "ifr-action");
            gtk_dialog_response(GTK_DIALOG(dst), GPOINTER_TO_INT(response));
        }), dialog);
        gtk_box_pack_start(GTK_BOX(bar), b, FALSE, FALSE, 0);
        return b;
    }
    void build(const IfrViewV1 &view) {
        dialog = gtk_dialog_new_with_buttons(view.title, parent, GTK_DIALOG_MODAL,
            "_Cancel", GTK_RESPONSE_CANCEL, view.accept, GTK_RESPONSE_ACCEPT, nullptr);
        gtk_window_set_default_size(GTK_WINDOW(dialog), factory ? 840 : 760, factory ? 548 : 500);
        gtk_window_set_position(GTK_WINDOW(dialog), GTK_WIN_POS_CENTER_ON_PARENT);
        auto *accept = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
        gtk_style_context_add_class(gtk_widget_get_style_context(accept), GTK_STYLE_CLASS_SUGGESTED_ACTION);
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
        g_signal_connect(dialog, "key-press-event", G_CALLBACK(key), this);
        auto *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
        gtk_container_set_border_width(GTK_CONTAINER(box), 14);
        gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), box, TRUE, TRUE, 0);
        auto *nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_box_pack_start(GTK_BOX(box), nav, FALSE, FALSE, 0);
        button(nav, dialog, "user-home-symbolic", "Home", IFR_HOME);
        up = button(nav, dialog, "go-up-symbolic", "Parent folder (Alt+Up)", IFR_UP);
        location = gtk_entry_new();
        gtk_widget_set_tooltip_text(location, "Folder (Ctrl+L)");
        atk_object_set_name(gtk_widget_get_accessible(location), "Folder");
        gtk_box_pack_start(GTK_BOX(nav), location, TRUE, TRUE, 0);
        g_signal_connect(location, "activate", G_CALLBACK(enter), dialog);
        button(nav, dialog, "view-refresh-symbolic", "Refresh (F5)", IFR_REFRESH);
        hidden = gtk_check_button_new_with_label("Hidden");
        gtk_widget_set_tooltip_text(hidden, "Show hidden items (Ctrl+H)");
        gtk_box_pack_start(GTK_BOX(nav), hidden, FALSE, FALSE, 4);
        g_signal_connect(hidden, "clicked", G_CALLBACK(+[](GtkButton *, gpointer dst) {
            gtk_dialog_response(GTK_DIALOG(dst), IFR_HIDDEN);
        }), dialog);

        store = gtk_list_store_new(7, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_UINT, G_TYPE_BOOLEAN,
                                   GDK_TYPE_PIXBUF, GDK_TYPE_PIXBUF, G_TYPE_BOOLEAN);
        tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
        g_object_unref(store);
        gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(tree), FALSE);
        gtk_tree_view_set_search_column(GTK_TREE_VIEW(tree), LABEL);
        auto *icon = gtk_cell_renderer_pixbuf_new();
        if (factory) gtk_cell_renderer_set_fixed_size(icon, 76, 56);
        gtk_tree_view_insert_column_with_data_func(GTK_TREE_VIEW(tree), -1, "Type", icon,
            +[](GtkTreeViewColumn *, GtkCellRenderer *renderer, GtkTreeModel *model, GtkTreeIter *it, gpointer) {
                GdkPixbuf *pix = nullptr;
                char *name = nullptr;
                gtk_tree_model_get(model, it, THUMB, &pix, ICON, &name, -1);
                if (pix) {
                    g_object_set(renderer, "pixbuf", pix, nullptr);
                    g_object_unref(pix);
                } else g_object_set(renderer, "icon-name", name, nullptr);
                g_free(name);
            }, nullptr, nullptr);
        auto *cell = gtk_cell_renderer_text_new();
        g_object_set(cell, "ellipsize", PANGO_ELLIPSIZE_MIDDLE, "ypad", 5, nullptr);
        gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tree), -1, "Name",
            cell, "text", LABEL, nullptr);
        g_signal_connect(tree, "row-activated", G_CALLBACK(activate), dialog);
        auto *scroll = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
        gtk_container_add(GTK_CONTAINER(scroll), tree);
        auto *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        gtk_box_pack_start(GTK_BOX(box), body, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(body), scroll, TRUE, TRUE, 0);
        if (factory) {
            auto *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
            gtk_widget_set_valign(side, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(body), side, FALSE, FALSE, 0);
            preview = gtk_image_new();
            gtk_widget_set_size_request(preview, 212, 212);
            gtk_box_pack_start(GTK_BOX(side), preview, FALSE, FALSE, 0);
            caption = gtk_label_new(nullptr);
            gtk_label_set_ellipsize(GTK_LABEL(caption), PANGO_ELLIPSIZE_MIDDLE);
            gtk_label_set_max_width_chars(GTK_LABEL(caption), 22);
            gtk_box_pack_start(GTK_BOX(side), caption, FALSE, FALSE, 0);
            auto *adj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
            g_signal_connect_swapped(adj, "value-changed", G_CALLBACK(+[](Window *w) { w->pump(); }), this);
            g_signal_connect(tree, "size-allocate", G_CALLBACK(+[](GtkWidget *, GtkAllocation *, gpointer data) {
                static_cast<Window *>(data)->pump();
            }), this);
            g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed",
                G_CALLBACK(+[](GtkTreeSelection *, gpointer data) {
                    auto &w = *static_cast<Window *>(data);
                    w.selection();
                    w.pump();
                }), this);
        }
        notice = gtk_label_new(nullptr);
        gtk_label_set_xalign(GTK_LABEL(notice), 0);
        gtk_box_pack_start(GTK_BOX(box), notice, FALSE, FALSE, 0);
        name = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(name), view.mode == IFR_FOLDER ?
            "Select this folder, or enter another folder" : "File name or path");
        atk_object_set_name(gtk_widget_get_accessible(name), "Name");
        gtk_entry_set_activates_default(GTK_ENTRY(name), TRUE);
        gtk_box_pack_start(GTK_BOX(box), name, FALSE, FALSE, 0);
        g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed",
            G_CALLBACK(+[](GtkTreeSelection *selection, gpointer data) {
                GtkTreeModel *model = nullptr;
                GtkTreeIter it;
                if (!gtk_tree_selection_get_selected(selection, &model, &it)) return;
                char *label = nullptr;
                gboolean dir = FALSE;
                gtk_tree_model_get(model, &it, LABEL, &label, DIRECTORY, &dir, -1);
                if (!dir) gtk_entry_set_text(GTK_ENTRY(data), label);
                g_free(label);
            }), name);
        gtk_widget_show_all(dialog);
        gtk_widget_grab_focus(name);
    }
    void show(const IfrViewV1 &v, IfrActionV1 &action) {
        if (!dialog) build(v);
        if (v.replace_path) {
            auto *path = g_filename_display_name(v.replace_path);
            auto *confirm = gtk_message_dialog_new(GTK_WINDOW(dialog), GTK_DIALOG_MODAL,
                GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "Replace the existing file?");
            gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(confirm), "%s", path);
            g_free(path);
            gtk_window_set_title(GTK_WINDOW(confirm), "Confirm replacement");
            gtk_dialog_add_buttons(GTK_DIALOG(confirm), "_Cancel", GTK_RESPONSE_CANCEL,
                                   "_Replace", GTK_RESPONSE_ACCEPT, nullptr);
            gtk_dialog_set_default_response(GTK_DIALOG(confirm), GTK_RESPONSE_CANCEL);
            action.action = gtk_dialog_run(GTK_DIALOG(confirm)) == GTK_RESPONSE_ACCEPT ?
                            IFR_REPLACE : IFR_BACK;
            gtk_widget_destroy(confirm);
            return;
        }
        auto *path = g_filename_display_name(v.directory);
        gtk_entry_set_text(GTK_ENTRY(location), path);
        g_free(path);
        gtk_widget_set_sensitive(up, std::string(v.directory) != "/");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(hidden), v.show_hidden);
        view = &v;
        recent.clear();
        gtk_list_store_clear(store);
        if (last_dir != v.directory && v.mode != IFR_SAVE_AS)
            gtk_entry_set_text(GTK_ENTRY(name), "");
        last_dir = v.directory;
        if (factory) {
            files = factory();
            next = included = 0;
            busy = false;
            session = std::make_shared<int>(0);
            gtk_label_set_text(GTK_LABEL(notice), *v.message ? v.message : "Checking files…");
            selection();
            pump();
        } else {
            for (size_t i = 0; i < v.count; ++i) append(i);
            const char *hint = *v.message ? v.message : v.count ?
                "Double-click a folder to enter it.   Ctrl+L for location   ·   Alt+Up for parent" :
                "No visible entries in this folder.";
            gtk_label_set_text(GTK_LABEL(notice), hint);
        }
        gtk_widget_grab_focus(name);
        int result = gtk_dialog_run(GTK_DIALOG(dialog));
        session.reset();
        files.reset();
        view = nullptr;
        if (result == GTK_RESPONSE_ACCEPT || result == IFR_ACTIVATE) {
            GtkTreeIter it;
            auto *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
            typed = gtk_entry_get_text(GTK_ENTRY(name));
            if (gtk_tree_selection_get_selected(sel, nullptr, &it)) {
                guint row = 0;
                gboolean dir = FALSE;
                char *label = nullptr;
                gtk_tree_model_get(GTK_TREE_MODEL(store), &it, ROW, &row, DIRECTORY, &dir,
                                   LABEL, &label, -1);
                bool use = result == IFR_ACTIVATE || (dir ? typed.empty() ||
                    gtk_widget_has_focus(tree) : typed == label);
                g_free(label);
                if (use) {
                    if (dir && v.mode == IFR_FOLDER && result == GTK_RESPONSE_ACCEPT) {
                        action = {IFR_SUBMIT, 0, v.entries[row].name};
                    } else action = {IFR_ACTIVATE, row, nullptr};
                    return;
                }
            }
            action = {IFR_SUBMIT, 0, typed.c_str()};
        } else if (result == IFR_ENTER) {
            typed = gtk_entry_get_text(GTK_ENTRY(location));
            action = {IFR_ENTER, 0, typed.c_str()};
        } else if (result > 0) action.action = static_cast<uint32_t>(result);
        else action.action = IFR_CANCEL;
    }
public:
    explicit Window(GtkWindow *owner, OpenFactory f = nullptr) : parent(owner), factory(f) {}
    ~Window() { session.reset(); if (dialog) gtk_widget_destroy(dialog); }
    static void present(void *self, const IfrViewV1 *view, IfrActionV1 *action) {
        static_cast<Window *>(self)->show(*view, *action);
    }
};
} // namespace requester

inline int request_path(GtkWindow *owner, uint32_t mode, const char *title,
                        const char *folder, char *out, size_t size,
                        requester::OpenFactory factory = nullptr) {
    auto close = [](void *module) { dlclose(module); };
    std::unique_ptr<void, decltype(close)> module(
        dlopen(INFILTRATR_FILE_REQUESTER_PATH, RTLD_NOW | RTLD_LOCAL), close);
    if (!module) return IFR_UNAVAILABLE;
    auto run = reinterpret_cast<IfrRequestFnV1>(dlsym(module.get(), INFILTRATR_FILE_REQUESTER_SYMBOL));
    if (!run) return IFR_UNAVAILABLE;
    requester::Window window(owner, mode == IFR_OPEN ? factory : nullptr);
    IfrRequestV1 request{sizeof(IfrRequestV1), mode, title, folder,
                         requester::Window::present, &window};
    return run(&request, out, size);
}
} // namespace infiltratr

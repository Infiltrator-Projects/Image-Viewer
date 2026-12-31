// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual shared dialog, changing installed modules with it open.
#include "pictures.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
static fs::path modules, photos;
static std::shared_ptr<infiltratr::requester::OpenFiles> scan() {
    return std::make_shared<Pictures>(modules);
}
static GtkWidget *tree;
static bool settled;
static const char *status;
static void inspect(GtkWidget *widget, gpointer) {
    if (GTK_IS_TREE_VIEW(widget)) tree = widget;
    if (GTK_IS_LABEL(widget) && std::string(gtk_label_get_text(GTK_LABEL(widget))) == status) settled = true;
    if (GTK_IS_CONTAINER(widget)) gtk_container_foreach(GTK_CONTAINER(widget), inspect, nullptr);
}
static gboolean check(gpointer) {
    static int step = 0;
    const char *messages[] = {"No image providers are installed.", "1 file", "3 files",
                              "No image providers are installed.", "1 file"};
    status = messages[step];
    settled = false;
    tree = nullptr;
    auto *windows = gtk_window_list_toplevels();
    for (auto *w = windows; w; w = w->next) inspect(GTK_WIDGET(w->data), nullptr);
    g_list_free(windows);
    if (!tree || !settled) return G_SOURCE_CONTINUE;
    auto *model = gtk_tree_view_get_model(GTK_TREE_VIEW(tree));
    const int counts[] = {1, 2, 4, 1, 2};
    int count = gtk_tree_model_iter_n_children(model, nullptr);
    assert(count == counts[step]);
    GtkTreeIter it;
    assert(gtk_tree_model_get_iter_first(model, &it));
    const char *expected[] = {"Folder", "01 photograph", "02 drawing.svg", "03 picture.png"};
    for (int i = 0; i < count; ++i) {
        if (i) assert(gtk_tree_model_iter_next(model, &it));
        char *label = nullptr;
        GdkPixbuf *pix = nullptr;
        gtk_tree_model_get(model, &it, 1, &label, 4, &pix, -1);
        assert(std::string(label) == expected[i]);
        g_free(label);
        if (i && !pix) return G_SOURCE_CONTINUE;
        if (pix) {
            assert(gdk_pixbuf_get_width(pix) == 60 && gdk_pixbuf_get_height(pix) == 34);
            g_object_unref(pix);
        }
    }
    std::cout << status << " and complete visible thumbnails verified\n" << std::flush;
    if (step == 4) {
        auto *path = gtk_tree_model_get_path(model, &it);
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(tree), path, nullptr, FALSE);
        gtk_tree_view_row_activated(GTK_TREE_VIEW(tree), path, gtk_tree_view_get_column(GTK_TREE_VIEW(tree), 1));
        gtk_tree_path_free(path);
        return G_SOURCE_REMOVE;
    }
    auto add = [](std::string id) {
        std::string name = "sample-image-" + id + ".so";
        fs::create_symlink(fs::path(provider_dir) / name, modules / name);
    };
    if (step == 0 || step == 3) add("jpeg");
    if (step == 1) { add("png"); add("svg"); }
    if (step == 2) for (auto &entry : fs::directory_iterator(modules)) fs::remove(entry.path());
    ++step;
    gtk_dialog_response(GTK_DIALOG(gtk_widget_get_toplevel(tree)), IFR_REFRESH);
    return G_SOURCE_CONTINUE;
}
int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    if (argc == 2 && std::string(argv[1]) == "--missing-requester") {
        char out[32] = "unchanged";
        int rc = infiltratr::request_path(nullptr, IFR_OPEN, "Open image", nullptr, out, sizeof out, scan);
        assert(rc == IFR_UNAVAILABLE && std::string(out) == "unchanged");
        std::cout << "Missing FileRequester leaves selection unchanged\n";
        return 0;
    }
    char pattern[] = "/tmp/viewer-dialog-XXXXXX";
    const fs::path dir = mkdtemp(pattern);
    modules = dir / "modules";
    photos = dir / "photos";
    fs::create_directories(photos / "Folder");
    fs::create_directory(modules);
    std::ofstream(photos / "00 fake.jpg") << "text";
    std::ofstream(photos / "2.avif") << "unsupported";
    fs::copy_file("build/fixtures/coast.jpg", photos / "01 photograph");
    fs::copy_file("build/fixtures/coast.svg", photos / "02 drawing.svg");
    fs::copy_file("build/fixtures/coast.png", photos / "03 picture.png");
    g_timeout_add(80, check, nullptr);
    char result[4096]{};
    int rc = infiltratr::request_path(nullptr, IFR_OPEN, "Open image", photos.c_str(), result, sizeof result, scan);
    assert(rc == IFR_OK && result == photos / "01 photograph");
    fs::remove_all(dir);
}

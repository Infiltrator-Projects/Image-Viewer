// SPDX-License-Identifier: GPL-3.0-or-later
#include "pictures.hpp"
#include <cmath>

struct Viewer {
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWidget *header = gtk_header_bar_new();
    GtkWidget *stack = gtk_stack_new();
    GtkWidget *canvas = gtk_drawing_area_new();
    GtkWidget *start = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *details = gtk_label_new(nullptr);
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *zoom = gtk_label_new(nullptr);
    GtkWidget *full = gtk_button_new_from_icon_name("view-fullscreen-symbolic", GTK_ICON_SIZE_BUTTON);
    Image image{};
    std::string folder;
    double scale = 0, dx = 0, dy = 0, last_x = 0, last_y = 0;
    bool fullscreen = false, dragging = false;

    void error(const char *title, const char *reason) {
        auto *dialog = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", reason);
        gtk_window_set_title(GTK_WINDOW(dialog), title);
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
    }
    double fit() const {
        return std::min(double(gtk_widget_get_allocated_width(canvas)) / image.cols,
                        double(gtk_widget_get_allocated_height(canvas)) / image.rows);
    }
    void adjust(double factor) {
        if (image.pixels.empty()) return;
        if (factor == 0) {
            scale = dx = dy = 0;
        } else {
            double prior = scale ? scale : fit();
            const double next = std::clamp(prior * factor, fit() / 8, fit() * 32);
            dx *= next / prior;
            dy *= next / prior;
            scale = next;
        }
        gtk_widget_queue_draw(canvas);
    }
    void toggle() {
        fullscreen = !fullscreen;
        if (fullscreen) gtk_window_fullscreen(GTK_WINDOW(window));
        else gtk_window_unfullscreen(GTK_WINDOW(window));
        gtk_button_set_image(GTK_BUTTON(full), gtk_image_new_from_icon_name(
            fullscreen ? "view-restore-symbolic" : "view-fullscreen-symbolic", GTK_ICON_SIZE_BUTTON));
    }
    void open(const char *path) {
        try {
            auto next = ImageProviders().load(path);
            // Cairo requires premultiplied ARGB. Keep provider pixels straight for thumbnails.
            for (auto &p : next.pixels) {
                const unsigned a = p >> 24;
                if (a == 255) continue;
                auto channel = [a](unsigned x) { return ((x & 255) * a + 127) / 255; };
                p = (a << 24) | (channel(p >> 16) << 16) | (channel(p >> 8) << 8) | channel(p);
            }
            image = std::move(next);
            folder = std::filesystem::absolute(path).parent_path().string();
            auto *name = g_filename_display_basename(path);
            gtk_header_bar_set_subtitle(GTK_HEADER_BAR(header), name);
            g_free(name);
            auto size = image.width ? std::to_string(image.width) + " × " + std::to_string(image.height)
                                    : std::string("Scalable");
            gtk_label_set_text(GTK_LABEL(details), (image.name + "   ·   " + size).c_str());
            gtk_widget_show(bar);
            gtk_stack_set_visible_child(GTK_STACK(stack), canvas);
            adjust(0);
            gtk_widget_queue_resize(canvas);
        } catch (const std::exception &e) {
            error("Could not open image", e.what());
        }
    }
};

static std::shared_ptr<infiltratr::requester::OpenFiles> pictures() {
    return std::make_shared<Pictures>();
}
static void choose_file(GtkButton *, Viewer *v) {
    char path[4096];
    const auto *start = v->folder.empty() ? g_get_user_special_dir(G_USER_DIRECTORY_PICTURES)
                                          : v->folder.c_str();
    int result = infiltratr::request_path(GTK_WINDOW(v->window), IFR_OPEN,
                                         "Open image", start, path, sizeof path, pictures);
    if (result == IFR_OK) v->open(path);
    else if (result != IFR_CANCELLED) {
        const char *reason = result == IFR_UNAVAILABLE
            ? "FileRequester is unavailable. You can still drop a picture into this window."
            : result == IFR_NO_SPACE ? "The selected path is too long."
                                     : "The file requester could not open this folder.";
        v->error("Open image unavailable", reason);
    }
}

static gboolean draw(GtkWidget *area, cairo_t *cr, Viewer *v) {
    auto &image = v->image;
    cairo_set_source_rgb(cr, 0.055, 0.063, 0.078);
    cairo_paint(cr);
    if (image.pixels.empty()) return TRUE;
    double w = gtk_widget_get_allocated_width(area), h = gtk_widget_get_allocated_height(area);
    double s = v->scale ? v->scale : v->fit();
    if (s <= 0) return TRUE;
    double bx = std::max(0.0, (image.cols * s - w) / 2);
    double by = std::max(0.0, (image.rows * s - h) / 2);
    v->dx = std::clamp(v->dx, -bx, bx);
    v->dy = std::clamp(v->dy, -by, by);
    auto *surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char *>(image.pixels.data()), CAIRO_FORMAT_ARGB32,
        image.cols, image.rows, image.cols * 4);
    cairo_save(cr);
    cairo_translate(cr, (w - image.cols * s) / 2 + v->dx, (h - image.rows * s) / 2 + v->dy);
    cairo_scale(cr, s, s);
    cairo_set_source_surface(cr, surface, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_pattern_set_filter(cairo_get_source(cr), s > 4 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BILINEAR);
    cairo_rectangle(cr, 0, 0, image.cols, image.rows);
    cairo_fill(cr);
    cairo_restore(cr);
    cairo_surface_destroy(surface);
    return TRUE;
}

static void update_zoom(GtkWidget *, GtkAllocation *, Viewer *v) {
    if (v->image.pixels.empty()) return;
    const auto &im = v->image;
    double ratio = im.width ? double(im.cols) / im.width : 1.0;
    double pct = 100 * (v->scale ? v->scale : v->fit()) * ratio;
    auto text = pct < 1 ? std::string("<1%") : std::to_string(std::lround(pct)) + "%";
    if (text != gtk_label_get_text(GTK_LABEL(v->zoom))) gtk_label_set_text(GTK_LABEL(v->zoom), text.c_str());
}

static void zoom_by(Viewer *v, double factor) {
    v->adjust(factor);
    update_zoom(nullptr, nullptr, v);
}

static gboolean keys(GtkWidget *, GdkEventKey *event, Viewer *v) {
    switch (event->keyval) {
        case GDK_KEY_F11: v->toggle(); break;
        case GDK_KEY_Escape: if (v->fullscreen) v->toggle(); else zoom_by(v, 0); break;
        case GDK_KEY_plus: case GDK_KEY_KP_Add: case GDK_KEY_equal: zoom_by(v, 1.25); break;
        case GDK_KEY_minus: case GDK_KEY_KP_Subtract: zoom_by(v, 0.8); break;
        case GDK_KEY_0: case GDK_KEY_KP_0: zoom_by(v, 0); break;
        default: return FALSE;
    }
    return TRUE;
}

static gboolean mouse(GtkWidget *, GdkEvent *event, Viewer *v) {
    if (event->type == GDK_SCROLL) {
        auto &e = event->scroll;
        if (e.direction == GDK_SCROLL_UP) zoom_by(v, 1.25);
        else if (e.direction == GDK_SCROLL_DOWN) zoom_by(v, 0.8);
        else if (e.direction == GDK_SCROLL_SMOOTH) zoom_by(v, std::pow(0.8, e.delta_y));
        else return FALSE;
    } else if (event->type == GDK_BUTTON_PRESS && event->button.button == 1) {
        v->dragging = true;
        v->last_x = event->button.x;
        v->last_y = event->button.y;
    } else if (event->type == GDK_BUTTON_RELEASE) {
        v->dragging = false;
    } else if (event->type == GDK_MOTION_NOTIFY && v->dragging) {
        v->dx += event->motion.x - v->last_x;
        v->dy += event->motion.y - v->last_y;
        v->last_x = event->motion.x;
        v->last_y = event->motion.y;
        gtk_widget_queue_draw(v->canvas);
    } else return FALSE;
    return TRUE;
}

static void drop(GtkWidget *, GdkDragContext *, gint, gint, GtkSelectionData *data,
                 guint, guint, Viewer *v) {
    char **uris = gtk_selection_data_get_uris(data);
    auto *path = uris && uris[0] ? g_filename_from_uri(uris[0], nullptr, nullptr) : nullptr;
    if (path) v->open(path);
    g_free(path);
    g_strfreev(uris);
}

static void style() {
    auto *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, R"css(
        window.background, dialog.background { background: #161b21; color: #e6edf4; }
        headerbar { background: #1c222a; color: #f3f7fa; border-bottom: 1px solid #323a45; }
        headerbar .subtitle { color: #b9c8d6; }
        button:not(.titlebutton) { background: #27303a; color: #e8f1f7; border: 1px solid #3b4653;
            box-shadow: none; text-shadow: none; border-radius: 6px; padding: 5px 10px; }
        button:not(.titlebutton):hover { background: #344354; }
        button.suggested-action { background: #12b9ec; color: #071923; border-color: #12b9ec; font-weight: bold; }
        button.suggested-action:hover { background: #57d6fd; }
        button:focus, entry:focus { border-color: #13b7ed; }
        #start { color: #a8b7c6; }
        #landscape { color: #21b9f0; }
        #heading { color: #eff6fa; font-size: 18pt; font-weight: bold; }
        #bar { background: #1c222a; color: #d5e1eb; border-top: 1px solid #343c48; padding: 7px 12px; }
        entry, treeview.view { color: #edf3fa; background: #10151b; }
        entry, scrolledwindow.frame { border: 1px solid #35404b; border-radius: 5px; }
        treeview.view:hover { background: #202c37; }
        treeview.view:selected, treeview.view:selected:hover { background: #134964; color: white; }
        dialog label { color: #d5e1eb; }
        dialog button.suggested-action label { color: #071923; }
    )css", -1, nullptr);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    style();
    Viewer v;
    auto *win = GTK_WINDOW(v.window);
    auto *header = GTK_HEADER_BAR(v.header);
    gtk_window_set_title(win, "Image Viewer");
    gtk_window_set_default_size(win, 864, 608);
    gtk_window_set_icon_name(win, "image-x-generic");
    gtk_header_bar_set_show_close_button(header, TRUE);
    gtk_header_bar_set_title(header, "Image Viewer");
    gtk_window_set_titlebar(win, v.header);
    auto *open = gtk_button_new_with_mnemonic("_Open");
    gtk_button_set_image(GTK_BUTTON(open), gtk_image_new_from_icon_name("document-open-symbolic", GTK_ICON_SIZE_BUTTON));
    gtk_button_set_always_show_image(GTK_BUTTON(open), TRUE);
    gtk_widget_set_tooltip_text(open, "Open image (Ctrl+O)");
    gtk_header_bar_pack_start(header, open);
    gtk_widget_set_tooltip_text(v.full, "Full screen (F11)");
    gtk_header_bar_pack_end(header, v.full);
    auto *accels = gtk_accel_group_new();
    gtk_window_add_accel_group(win, accels);
    gtk_widget_add_accelerator(open, "clicked", accels, GDK_KEY_o, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_object_unref(accels);
    g_signal_connect(open, "clicked", G_CALLBACK(choose_file), &v);
    g_signal_connect(v.full, "clicked", G_CALLBACK(+[](GtkButton *, Viewer *view) { view->toggle(); }), &v);
    g_signal_connect(v.window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
    g_signal_connect(v.window, "key-press-event", G_CALLBACK(keys), &v);

    auto *layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(v.window), layout);
    gtk_box_pack_start(GTK_BOX(layout), v.stack, TRUE, TRUE, 0);
    gtk_widget_set_name(v.start, "start");
    gtk_widget_set_valign(v.start, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(v.start, GTK_ALIGN_CENTER);
    auto *graphic = gtk_image_new_from_icon_name("image-x-generic-symbolic", GTK_ICON_SIZE_DIALOG);
    gtk_image_set_pixel_size(GTK_IMAGE(graphic), 56);
    gtk_widget_set_name(graphic, "landscape");
    gtk_box_pack_start(GTK_BOX(v.start), graphic, FALSE, FALSE, 4);
    auto *heading = gtk_label_new("Drop a picture here");
    gtk_widget_set_name(heading, "heading");
    gtk_box_pack_start(GTK_BOX(v.start), heading, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v.start), gtk_label_new("or press Ctrl+O to browse"), FALSE, FALSE, 0);
    auto *browse = gtk_button_new_with_label("Open image");
    gtk_widget_set_halign(browse, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(browse, 132, 36);
    gtk_style_context_add_class(gtk_widget_get_style_context(browse), GTK_STYLE_CLASS_SUGGESTED_ACTION);
    g_signal_connect(browse, "clicked", G_CALLBACK(choose_file), &v);
    gtk_box_pack_start(GTK_BOX(v.start), browse, FALSE, FALSE, 12);
    gtk_stack_add_named(GTK_STACK(v.stack), v.start, "welcome");
    gtk_stack_add_named(GTK_STACK(v.stack), v.canvas, "image");
    gtk_widget_add_events(v.canvas, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK |
        GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK);
    g_signal_connect(v.canvas, "draw", G_CALLBACK(draw), &v);
    g_signal_connect(v.canvas, "size-allocate", G_CALLBACK(update_zoom), &v);
    g_signal_connect(v.canvas, "event", G_CALLBACK(mouse), &v);
    gtk_drag_dest_set(v.stack, GTK_DEST_DEFAULT_ALL, nullptr, 0, GDK_ACTION_COPY);
    gtk_drag_dest_add_uri_targets(v.stack);
    g_signal_connect(v.stack, "drag-data-received", G_CALLBACK(drop), &v);

    gtk_widget_set_name(v.bar, "bar");
    gtk_box_pack_end(GTK_BOX(layout), v.bar, FALSE, FALSE, 0);
    gtk_label_set_ellipsize(GTK_LABEL(v.details), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(v.details), 0);
    gtk_box_pack_start(GTK_BOX(v.bar), v.details, TRUE, TRUE, 0);
    auto *minus = gtk_button_new_from_icon_name("zoom-out-symbolic", GTK_ICON_SIZE_BUTTON);
    auto *plus = gtk_button_new_from_icon_name("zoom-in-symbolic", GTK_ICON_SIZE_BUTTON);
    auto *fit = gtk_button_new_with_label("Fit");
    gtk_widget_set_tooltip_text(minus, "Zoom out (−)");
    gtk_widget_set_tooltip_text(plus, "Zoom in (+)");
    gtk_widget_set_tooltip_text(fit, "Fit to window (0)");
    gtk_widget_set_size_request(v.zoom, 66, -1);
    for (auto *item : {minus, v.zoom, plus, fit})
        gtk_box_pack_start(GTK_BOX(v.bar), item, FALSE, FALSE, 0);
    g_signal_connect(minus, "clicked", G_CALLBACK(+[](GtkButton *, Viewer *w) { zoom_by(w, 0.8); }), &v);
    g_signal_connect(plus, "clicked", G_CALLBACK(+[](GtkButton *, Viewer *w) { zoom_by(w, 1.25); }), &v);
    g_signal_connect(fit, "clicked", G_CALLBACK(+[](GtkButton *, Viewer *w) { zoom_by(w, 0); }), &v);
    gtk_widget_show_all(v.header);
    gtk_widget_show_all(v.window);
    gtk_widget_hide(v.bar);
    gtk_stack_set_visible_child(GTK_STACK(v.stack), v.start);
    if (argc > 1) v.open(argv[1]);
    gtk_main();
}

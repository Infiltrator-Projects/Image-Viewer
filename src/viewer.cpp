// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include "samples.hpp"
#include <gtk/gtk.h>
#include <infiltratr/file_requester_gtk3.hpp>
#include <filesystem>
#include <algorithm>
#include <exception>
#include <memory>

struct Viewer {
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWidget *header = gtk_header_bar_new();
    GtkWidget *stack = gtk_stack_new();
    GtkWidget *canvas = gtk_drawing_area_new();
    GtkWidget *message = gtk_label_new(nullptr);
    GtkWidget *details = gtk_label_new(nullptr);
    Image image{};
    std::string folder;

    void error(const char *reason)
    {
        image = {};
        gtk_header_bar_set_subtitle(GTK_HEADER_BAR(header), nullptr);
        gtk_label_set_text(GTK_LABEL(details), "");
        gtk_label_set_text(GTK_LABEL(message), reason);
        gtk_stack_set_visible_child(GTK_STACK(stack), message);
    }

    void show(std::string_view bytes, const char *filename = nullptr)
    {
        try {
            image = decode(bytes);
            // Cairo stores premultiplied colour channels in its native ARGB32 format.
            for (auto &p : image.pixels) {
                const unsigned a = p >> 24;
                if (a == 255) continue;
                auto channel = [a](unsigned x) { return ((x & 255) * a + 127) / 255; };
                p = (a << 24) | (channel(p >> 16) << 16) | (channel(p >> 8) << 8) | channel(p);
            }
            auto caption = filename ? std::string(filename) + "  ·  " + image.name : image.name;
            auto size = image.width ? std::to_string(image.width) + " × " + std::to_string(image.height)
                                    : std::string("Scalable");
            gtk_header_bar_set_subtitle(GTK_HEADER_BAR(header), caption.c_str());
            gtk_label_set_text(GTK_LABEL(details), (image.module + "  ·  " + size).c_str());
            gtk_stack_set_visible_child(GTK_STACK(stack), canvas);
            gtk_widget_queue_draw(canvas);
        } catch (const std::exception &e) {
            error(e.what());
        }
    }

    void open(const char *path)
    {
        auto dir = std::filesystem::path(path).parent_path();
        if (!dir.empty()) folder = dir.string();
        GError *problem = nullptr;
        std::unique_ptr<GMappedFile, decltype(&g_mapped_file_unref)> file(
            g_mapped_file_new(path, FALSE, &problem), g_mapped_file_unref);
        if (!file) {
            error(problem->message);
            g_error_free(problem);
            return;
        }
        auto length = g_mapped_file_get_length(file.get());
        if (!length) return error("This file is empty.");
        auto *name = g_filename_display_basename(path);
        show({g_mapped_file_get_contents(file.get()), length}, name);
        g_free(name);
    }
};

static void choose_file(GtkButton *, Viewer *viewer)
{
    char path[4096];
    const auto *start = viewer->folder.empty()
        ? g_get_user_special_dir(G_USER_DIRECTORY_PICTURES) : viewer->folder.c_str();
    int result = infiltratr::request_path(GTK_WINDOW(viewer->window), IFR_OPEN,
                                          "Open image", start, path, sizeof path);
    if (result == IFR_OK) viewer->open(path);
    else if (result != IFR_CANCELLED) {
        const char *reason = result == IFR_UNAVAILABLE
            ? "The system file requester is unavailable. Open a picture from Files instead."
            : result == IFR_NO_SPACE ? "The selected path is too long."
                                     : "The file requester could not open this folder.";
        auto *dialog = gtk_message_dialog_new(GTK_WINDOW(viewer->window), GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", reason);
        gtk_window_set_title(GTK_WINDOW(dialog), "Open image unavailable");
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
    }
}

static void sample_clicked(GtkButton *button, Viewer *viewer)
{
    auto *sample = static_cast<const Sample *>(g_object_get_data(G_OBJECT(button), "sample"));
    viewer->show(sample->data);
}

static gboolean draw(GtkWidget *area, cairo_t *cr, Viewer *viewer)
{
    auto &image = viewer->image;
    cairo_set_source_rgb(cr, 0.10, 0.11, 0.13);
    cairo_paint(cr);
    if (image.pixels.empty()) return TRUE;
    const double w = gtk_widget_get_allocated_width(area), h = gtk_widget_get_allocated_height(area);
    const double scale = std::min(w / image.cols, h / image.rows);
    if (scale <= 0) return TRUE;
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char *>(image.pixels.data()), CAIRO_FORMAT_ARGB32,
        image.cols, image.rows, image.cols * 4);
    cairo_save(cr);
    cairo_translate(cr, (w - image.cols * scale) / 2, (h - image.rows * scale) / 2);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, surface, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), scale > 1 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BILINEAR);
    cairo_rectangle(cr, 0, 0, image.cols, image.rows);
    cairo_fill(cr);
    cairo_restore(cr);
    cairo_surface_destroy(surface);
    return TRUE;
}

int main(int argc, char **argv)
{
    gtk_init(&argc, &argv);
    Viewer v;
    gtk_window_set_title(GTK_WINDOW(v.window), "Image Viewer");
    gtk_window_set_default_size(GTK_WINDOW(v.window), 720, 480);
    gtk_window_set_icon_name(GTK_WINDOW(v.window), "image-x-generic");
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(v.header), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(v.header), "Image Viewer");
    gtk_window_set_titlebar(GTK_WINDOW(v.window), v.header);
    auto *open = gtk_button_new_with_mnemonic("_Open…");
    gtk_header_bar_pack_start(GTK_HEADER_BAR(v.header), open);
    auto *keys = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(v.window), keys);
    gtk_widget_add_accelerator(open, "clicked", keys, GDK_KEY_o, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_object_unref(keys);
    g_signal_connect(open, "clicked", G_CALLBACK(choose_file), &v);
    g_signal_connect(v.window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    auto *layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(v.window), layout);
    gtk_box_pack_start(GTK_BOX(layout), v.stack, TRUE, TRUE, 0);
    gtk_label_set_line_wrap(GTK_LABEL(v.message), TRUE);
    gtk_label_set_justify(GTK_LABEL(v.message), GTK_JUSTIFY_CENTER);
    gtk_stack_add_named(GTK_STACK(v.stack), v.canvas, "image");
    gtk_stack_add_named(GTK_STACK(v.stack), v.message, "message");
    g_signal_connect(v.canvas, "draw", G_CALLBACK(draw), &v);

    auto *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 10);
    gtk_box_pack_end(GTK_BOX(layout), bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), gtk_label_new("Samples"), FALSE, FALSE, 0);
    auto *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(buttons), "linked");
    gtk_box_pack_start(GTK_BOX(bar), buttons, FALSE, FALSE, 0);
    for (const auto &sample : samples) {
        auto *button = gtk_button_new_with_mnemonic((std::string("_") + sample.label).c_str());
        g_object_set_data(G_OBJECT(button), "sample", const_cast<Sample *>(&sample));
        g_signal_connect(button, "clicked", G_CALLBACK(sample_clicked), &v);
        gtk_box_pack_start(GTK_BOX(buttons), button, FALSE, FALSE, 0);
    }
    gtk_label_set_ellipsize(GTK_LABEL(v.details), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_selectable(GTK_LABEL(v.details), TRUE);
    gtk_box_pack_end(GTK_BOX(bar), v.details, FALSE, FALSE, 0);

    gtk_widget_show_all(v.header);
    gtk_widget_show_all(v.window);
    if (argc > 1) v.open(argv[1]);
    else v.show(samples[0].data);
    gtk_main();
}

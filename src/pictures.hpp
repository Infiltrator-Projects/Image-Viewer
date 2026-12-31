// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image.hpp"
#include <infiltratr/file_requester_gtk3.hpp>

// The shared requester only needs a visibility decision and rendered pixels.
// No desktop thumbnail service, filename patterns or built-in image readers.
class Pictures final : public infiltratr::requester::OpenFiles {
    ImageProviders providers;
public:
    explicit Pictures(const std::filesystem::path &dir = provider_dir) : providers(dir) {}
    bool accepts(const std::string &path) override { return providers.accepts(path); }
    const char *empty_message() const override {
        return providers.empty() ? "No image providers are installed." :
                                   "No supported pictures in this folder.";
    }
    GdkPixbuf *thumbnail(const std::string &path, int edge) override {
        Image im;
        try { im = providers.load(path, edge); }
        catch (const std::exception &) { return nullptr; }
        auto *pix = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, im.cols, im.rows);
        if (!pix) return nullptr;
        auto *base = gdk_pixbuf_get_pixels(pix);
        for (int y = 0; y < im.rows; ++y) {
            auto *p = base + y * gdk_pixbuf_get_rowstride(pix);
            for (int x = 0; x < im.cols; ++x) {
                auto argb = im.pixels[size_t(y) * im.cols + x];
                *p++ = argb >> 16;
                *p++ = argb >> 8;
                *p++ = argb;
                *p++ = argb >> 24;
            }
        }
        return pix;
    }
};

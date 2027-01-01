// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image.hpp"
#include <sys/stat.h>
#include <atomic>

struct Identity {
    struct stat st{};
    bool present=false;
    Identity()=default;
    explicit Identity(const Path &path);
    bool matches(const Path &path) const;
};

enum class Edit { clockwise, counterclockwise, horizontal, vertical };
struct Document {
    Image image;
    Path path;
    Identity original;
    std::vector<Edit> history;
    size_t cursor=0;
    bool dirty() const { return cursor!=0; }
    bool empty() const { return image.pixels.empty(); }
    void open(const ImageProviders &providers,const Path &file);
    void edit(Edit action);
    void undo();
    void redo();
    // Copies untouched originals bit for bit. Conversion uses the destination provider.
    void save(const ImageProviders &providers,const Path &destination,const Identity &before,
              bool copyOriginal=false) const;
};

std::vector<Path> folder_entries(const Path &folder,bool hidden,const std::atomic_bool *cancel=nullptr);
std::vector<Path> pictures_in(const ImageProviders &providers,const Path &folder,bool hidden);

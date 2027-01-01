// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <infiltratr/file_providers_v1.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using Path = std::filesystem::path;
using Fields = std::vector<std::pair<std::string, std::string>>;
struct Image {
    std::string name, module;
    uint32_t width=0, height=0;
    int cols=0, rows=0;
    std::vector<uint32_t> pixels;
    unsigned depth=0, frames=1;
    bool alpha=false;
    Fields tags;
    uint64_t duration=0;
    std::function<bool(Image &,unsigned)> frame;
};

inline constexpr char provider_dir[] = "/System/Resources/DataTypes/Images";

// An extension is a hint for encoding and desktop registration only.
// Recognition, including for extensionless pictures, always goes through probe.
class ImageProviders {
    struct Module {
        std::shared_ptr<void> library;
        const InfiltratrImageProviderV1 *api;
        std::string filename;
    };
    std::vector<Module> modules;
public:
    explicit ImageProviders(const Path &directory = provider_dir);
    bool empty() const { return modules.empty(); }
    bool accepts(const Path &path) const;
    Image load(const Path &path, unsigned thumbnail_edge = 0) const;
    std::vector<std::string> extensions(bool writable=false) const;
    std::string format(const std::string &extension) const;
    bool writes(const std::string &module) const;
    void encode(const std::string &module, const Image &im, const InfiltratrFileSinkV1 &out) const;
};

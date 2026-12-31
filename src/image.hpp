// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <infiltratr/file_providers_v1.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct Image {
    std::string name, module;
    uint32_t width, height;
    int cols, rows;
    std::vector<uint32_t> pixels;
};

inline constexpr char provider_dir[] = "/System/Resources/DataTypes/Images";

// One snapshot per folder or refresh. Never infer support from an extension.
class ImageProviders {
    struct Module {
        std::shared_ptr<void> library;
        const InfiltratrImageProviderV1 *api;
        std::string filename;
    };
    std::vector<Module> modules;
public:
    explicit ImageProviders(const std::filesystem::path &directory = provider_dir);
    bool empty() const { return modules.empty(); }
    bool accepts(const std::filesystem::path &path) const;
    Image load(const std::filesystem::path &path, unsigned thumbnail_edge = 0) const;
};

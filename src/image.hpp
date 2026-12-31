// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

struct Image {
    std::string name, module;
    uint32_t width, height;       // Natural dimensions, or 0 x 0 for scalable images
    int cols, rows;              // Rendered surface
    std::vector<uint32_t> pixels;
};

inline constexpr char provider_dir[] = "/System/Resources/DataTypes/Images";

Image decode(std::string_view bytes, const std::filesystem::path &directory = provider_dir);

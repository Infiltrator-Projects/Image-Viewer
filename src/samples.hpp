// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string_view>

// Two-pixel test records for the three image modules. Use the normal probe path.
struct Sample {
    const char *label;
    std::string_view data;
};
inline constexpr Sample samples[] = {
    {"JPEG", "sample-image-jpeg\n\x20\xe0"},
    {"PNG",  "sample-image-png\n\xf0\x40"},
    {"SVG",  "sample-image-svg\n\x60\xb0"}
};

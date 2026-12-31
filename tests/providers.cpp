// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include "samples.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::array<std::string, 3> modules{
        "sample-image-jpeg.so", "sample-image-png.so", "sample-image-svg.so"
    };
    for (size_t i = 0; i < modules.size(); ++i) {
        const auto &sample = samples[i];
        const auto image = decode(sample.data, argv[1]);
        assert(image.name == std::string(sample.label) + " sample");
        assert(image.module == modules[i]);
        assert(image.width == 2 && image.height == 1 && image.cols == 2 && image.rows == 1);
        assert(image.pixels.size() == 2);
        for (size_t j = 0; j < 2; ++j) {
            auto grey = static_cast<uint8_t>(sample.data[sample.data.size() - 2 + j]);
            assert(image.pixels[j] == (0xff000000u | (grey * 0x010101u)));
        }
        std::cout << image.module << " returned the expected pixels\n";
    }
    for (auto bytes : {std::string_view{}, samples[0].data.substr(0, 18), std::string_view("unrecognised")}) {
        try { decode(bytes, argv[1]); return 1; }
        catch (const std::runtime_error &e) { assert(std::string(e.what()).find("recognised") != std::string::npos); }
    }
    try { decode(samples[0].data, "/dev/null"); return 1; }
    catch (const std::runtime_error &e) { assert(std::string(e.what()).find("No image providers") == 0); }
    std::cout << "Missing providers, empty, truncated and unknown inputs rejected\n";
}

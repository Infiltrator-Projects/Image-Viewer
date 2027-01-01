// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include <array>
#include <cassert>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
    assert(argc == 2);
    char pattern[] = "/tmp/viewer-check-XXXXXX";
    const fs::path temp = mkdtemp(pattern);
    const auto dir = temp / "modules";
    fs::create_directory(dir);
    std::ofstream(dir / "broken.so") << "invalid";
    const std::array<std::string, 5> ids{"jpeg","png","svg","bmp","avif"};
    const std::array<std::string, 5> files{"coast.jpg","coast.png","coast.svg","coast.bmp","coast.avif"};
    std::ofstream(temp / "fake.jpg") << "plain text";
    std::ofstream(temp / "2.avif") << "unsupported";
    std::ofstream(temp / "empty.png");
    for (int i = 0; i < 5; ++i) {
        fs::copy_file(fs::path("build/fixtures") / files[i], temp / ids[i]);
    }
    for (unsigned mask = 0; mask < 32; ++mask) {
        for (int i = 0; i < 5; ++i) {
            const auto file = "sample-image-" + ids[i] + ".so";
            fs::remove(dir / file);
            if (mask & (1u << i)) fs::create_symlink(fs::canonical(fs::path(argv[1]) / file), dir / file);
        }
        ImageProviders providers(dir);
        assert(providers.empty() == (mask == 0));
        for (int i = 0; i < 5; ++i) {
            const auto path = temp / ids[i];
            bool allowed = mask & (1u << i);
            assert(providers.accepts(path) == allowed);
            if (!allowed) continue;
            auto thumb = providers.load(path, 208);
            assert(thumb.cols == 208 && thumb.rows == 117);
            assert(thumb.pixels.front() != thumb.pixels.back());
            auto image = providers.load(path);
            assert(image.cols == (i >= 3 ? 320 : 640) && image.rows == (i >= 3 ? 180 : 360));
            assert(image.module == "sample-image-" + ids[i] + ".so");
        }
        for (const auto *name : {"fake.jpg", "empty.png", "2.avif", "absent", "modules"})
            assert(!providers.accepts(temp / name));
        std::cout << "Provider set " << mask << " passed\n";
    }
    fs::remove_all(temp);
}

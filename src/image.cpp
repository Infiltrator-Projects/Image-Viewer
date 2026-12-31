// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include <infiltratr/file_providers_v1.h>
#include <infiltratr/graphics.h>
#include <algorithm>
#include <cstring>
#include <dlfcn.h>
#include <memory>
#include <stdexcept>

namespace fs = std::filesystem;

static int32_t read_at(void *context, uint64_t offset, void *out, size_t count)
{
    const auto &data = *static_cast<std::string_view *>(context);
    if (offset > data.size() || count > data.size() - offset) return INFILTRATR_FILE_LIMIT;
    if (count && !out) return INFILTRATR_FILE_INVALID;
    if (count) std::memcpy(out, data.data() + offset, count);
    return INFILTRATR_FILE_OK;
}

Image decode(std::string_view bytes, const fs::path &directory)
{
    std::error_code error;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        std::error_code ignored;
        if (it->path().extension() == ".so" && it->is_regular_file(ignored))
            files.push_back(it->path());
    }
    if (error || files.empty())
        throw std::runtime_error("No image providers found in " + directory.string());

    std::sort(files.begin(), files.end());
    InfiltratrFileSourceV1 input{&bytes, bytes.size(), read_at, nullptr};
    bool usable = false;
    std::string failure;
    for (const auto &file : files) {
        auto unload = [](void *lib) { dlclose(lib); };
        std::unique_ptr<void, decltype(unload)> lib(dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL), unload);
        if (!lib) continue;
        auto entry = reinterpret_cast<InfiltratrImageProviderEntryV1>(
            dlsym(lib.get(), INFILTRATR_IMAGE_PROVIDER_SYMBOL));
        const auto *api = entry ? entry() : nullptr;
        if (!infiltratr_image_provider_v1_valid(api)) continue;
        usable = true;
        const auto probe = api->probe(&input);
        if (probe == INFILTRATR_FILE_NO_MATCH) continue;
        if (probe != INFILTRATR_FILE_OK) {
            failure = std::string(api->name) + " could not inspect the file.";
            continue;
        }
        void *handle = nullptr;
        InfiltratrImageInfoV1 info{};
        if (api->open(&input, &handle, &info) != INFILTRATR_FILE_OK || !handle) {
            failure = std::string(api->name) + " could not open the file.";
            continue;
        }
        // Close before the module unloads. Keep only copied strings and host-owned pixels.
        std::unique_ptr<void, InfiltratrFileCloseV1> reader(handle, api->close);
        const auto [w, h] = info.size;
        if ((w == 0) != (h == 0)) {
            failure = std::string(api->name) + " returned invalid dimensions.";
            continue;
        }
        // Ask the provider for a bounded preview, even for very large inputs.
        const uint64_t edge = std::max<uint64_t>({2048, w, h});
        const int cols = w ? std::max(1, int(uint64_t(w) * 2048 / edge)) : 1024;
        const int rows = h ? std::max(1, int(uint64_t(h) * 2048 / edge)) : 1024;
        Image image{api->name, file.filename().string(), w, h, cols, rows, {}};
        image.pixels.resize(size_t(cols) * rows);
        InfiltratrSurface dest{size_t(cols), size_t(rows), image.pixels.size(), image.pixels.data()};
        if (api->render(reader.get(), &dest) == INFILTRATR_FILE_OK) return image;
        failure = image.name + " could not render the image.";
    }
    if (!usable) throw std::runtime_error("No usable Image v1 provider in " + directory.string());
    throw std::runtime_error(failure.empty() ? "No installed image provider recognised this file." : failure);
}

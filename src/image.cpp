// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include <infiltratr/graphics.h>
#include <algorithm>
#include <cerrno>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;
namespace {
// Supply only the ranges a provider actually requests, even for a very large
// file. A short read after a file is changed or removed is an ordinary error.
struct Source {
    int fd;
    InfiltratrFileSourceV1 input{this, 0, read_at, nullptr};
    explicit Source(const fs::path &path) : fd(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK)) {
        struct stat info{};
        if (fd >= 0 && !fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_size > 0)
            input.size_bytes = info.st_size;
    }
    Source(const Source &) = delete;
    ~Source() { if (fd >= 0) close(fd); }
    static int32_t read_at(void *ctx, uint64_t offset, void *out, size_t count) {
        const auto &s = *static_cast<Source *>(ctx);
        if (offset > s.input.size_bytes || count > s.input.size_bytes - offset) return INFILTRATR_FILE_LIMIT;
        if (count && !out) return INFILTRATR_FILE_INVALID;
        auto *dst = static_cast<char *>(out);
        while (count) {
            ssize_t n = pread(s.fd, dst, count, offset);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return INFILTRATR_FILE_IO_ERROR;
            count -= n;
            dst += n;
            offset += n;
        }
        return INFILTRATR_FILE_OK;
    }
};
}

ImageProviders::ImageProviders(const fs::path &directory)
{
    std::error_code error;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        std::error_code ignored;
        if (it->path().extension() == ".so" && it->is_regular_file(ignored)) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    for (const auto &file : files) {
        auto *handle = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle) continue;
        std::shared_ptr<void> lib(handle, dlclose);
        auto entry = reinterpret_cast<InfiltratrImageProviderEntryV1>(
            dlsym(handle, INFILTRATR_IMAGE_PROVIDER_SYMBOL));
        const auto *api = entry ? entry() : nullptr;
        if (infiltratr_image_provider_v1_valid(api))
            modules.push_back({lib, api, file.filename().string()});
    }
}

bool ImageProviders::accepts(const fs::path &path) const
{
    if (empty()) return false;
    Source f(path);
    if (!f.input.size_bytes) return false;
    for (auto &m : modules)
        if (m.api->probe(&f.input) == INFILTRATR_FILE_OK) return true;
    return false;
}

Image ImageProviders::load(const fs::path &path, unsigned thumbnail_edge) const
{
    if (empty()) throw std::runtime_error("No image providers are installed.");
    Source f(path);
    if (!f.input.size_bytes) throw std::runtime_error("The file is empty or cannot be read.");
    const unsigned limit = thumbnail_edge ? std::min(2048u, thumbnail_edge) : 2048u;
    std::string failure;
    for (const auto &m : modules) {
        const auto *api = m.api;
        if (api->probe(&f.input) != INFILTRATR_FILE_OK) continue;
        void *handle = nullptr;
        InfiltratrImageInfoV1 info{};
        if (api->open(&f.input, &handle, &info) != INFILTRATR_FILE_OK || !handle) {
            failure = std::string(api->name) + " could not open the file.";
            continue;
        }
        std::unique_ptr<void, InfiltratrFileCloseV1> reader(handle, api->close);
        const auto [w, h] = info.size;
        if ((w == 0) != (h == 0)) {
            failure = std::string(api->name) + " returned invalid dimensions.";
            continue;
        }
        const auto edge = std::max({limit, w, h});
        const auto fit = [=](uint64_t n) {
            return n ? std::max(1, int(n * limit / edge)) : int(std::min(limit, 1024u));
        };
        Image image{api->name, m.filename, w, h, fit(w), fit(h), {}};
        image.pixels.resize(size_t(image.cols) * image.rows);
        InfiltratrSurface dest{size_t(image.cols), size_t(image.rows), image.pixels.size(), image.pixels.data()};
        if (thumbnail_edge && api->thumbnail && api->thumbnail(reader.get(), &dest) == INFILTRATR_FILE_OK)
            return image;
        if (api->render(reader.get(), &dest) == INFILTRATR_FILE_OK) return image;
        failure = image.name + " could not render the image.";
    }
    throw std::runtime_error(failure.empty() ? "No installed image provider recognised this file." : failure);
}

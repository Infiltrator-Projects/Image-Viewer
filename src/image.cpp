// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.hpp"
#include <infiltratr/graphics.h>
#include <algorithm>
#include <cerrno>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdexcept>
#include <sstream>
#include <cctype>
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

namespace {
std::vector<std::string> suffixes(std::string names) {
    for (auto &c : names) {
        if (c==',' || c==';' || c=='|') c=' ';
        else c=char(std::tolower(static_cast<unsigned char>(c)));
    }
    std::istringstream words(names);
    std::vector<std::string> list;
    for (std::string key; words >> key;) {
        auto first=key.find_first_not_of("*.");
        if (first==std::string::npos) continue;
        key.erase(0,first);
        if (key.size()<=32 && key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789+-_")==std::string::npos)
            list.push_back(key);
    }
    return list;
}

struct Reader {
    std::shared_ptr<void> library;
    const InfiltratrImageProviderV1 *api;
    std::shared_ptr<Source> source;
    void *handle=nullptr;
    Reader(std::shared_ptr<void> lib,const InfiltratrImageProviderV1 *a,std::shared_ptr<Source> input)
        : library(std::move(lib)), api(a), source(std::move(input)) {}
    ~Reader() { if (handle) api->close(handle); }
};
InfiltratrSurface surface(Image &im) {
    return {size_t(im.cols),size_t(im.rows),im.pixels.size(),im.pixels.data()};
}
}

Image ImageProviders::load(const Path &path, unsigned thumbnail_edge) const {
    if (empty()) throw std::runtime_error("No image providers are installed.");
    auto source=std::make_shared<Source>(path);
    if (!source->input.size_bytes) throw std::runtime_error("The file is empty or cannot be read.");
    std::string failure;
    for (const auto &m : modules) {
        const auto *api=m.api;
        if (api->probe(&source->input)!=INFILTRATR_FILE_OK) continue;
        auto reader=std::make_shared<Reader>(m.library,api,source);
        InfiltratrImageInfoV1 info{};
        failure=std::string(api->name)+" could not open this picture.";
        if (api->open(&source->input,&reader->handle,&info)!=INFILTRATR_FILE_OK || !reader->handle) continue;
        auto [w,h]=info.size;
        if ((w==0)!=(h==0)) continue;
        Image im;
        im.name=api->name;
        im.module=m.filename;
        im.width=w; im.height=h;
        im.depth=info.bits_per_channel;
        im.alpha=info.has_alpha;
        im.frames=std::max(1u,info.frame_count);
        if (!w) w=h=1024;
        // A real 1:1 view and a save must use source pixels, never a thumbnail.
        const unsigned edge=std::max(w,h);
        const unsigned target=thumbnail_edge ? std::min({thumbnail_edge,2048u,edge}) : edge;
        auto fit=[=](uint32_t n) { return std::max<uint64_t>(1,uint64_t(n)*target/edge); };
        if (target>65535 || fit(w)*fit(h)>64u*1024*1024)
            throw std::runtime_error("This picture exceeds the full-resolution viewing limit.");
        im.cols=int(fit(w)); im.rows=int(fit(h));
        im.pixels.resize(size_t(im.cols)*im.rows);
        auto dest=surface(im);
        if (thumbnail_edge && api->thumbnail && !api->thumbnail(reader->handle,&dest)) return im;
        if (api->render(reader->handle,&dest)!=INFILTRATR_FILE_OK) {
            failure=im.name+" could not render this picture.";
            continue;
        }
        if (!thumbnail_edge && api->tag) {
            for (unsigned i=0;i<256;++i) {
                InfiltratrFileTagV1 t{};
                if (api->tag(reader->handle,i,&t)!=INFILTRATR_FILE_OK || !t.key || !t.value) break;
                im.tags.emplace_back(t.key,t.value);
            }
        }
        if (!thumbnail_edge && im.frames>1 && api->render_frame) {
            im.frame=[reader](Image &pic,unsigned n) {
                auto targetSurface=surface(pic);
                return n<pic.frames && !reader->api->render_frame(reader->handle,n,&targetSurface,&pic.duration);
            };
            if (!im.frame(im,0)) im.frame=nullptr;
        }
        return im;
    }
    throw std::runtime_error(failure.empty() ? "No installed image provider recognised this file." : failure);
}

std::vector<std::string> ImageProviders::extensions(bool writable) const {
    std::vector<std::string> result;
    for (auto &m : modules) if (!writable || m.api->write) {
        for (auto &x : suffixes(m.api->extensions))
            if (std::find(result.begin(),result.end(),x)==result.end()) result.push_back(x);
    }
    return result;
}
std::string ImageProviders::format(const std::string &extension) const {
    auto wanted=suffixes(extension);
    if (wanted.size()==1) for (auto &m : modules) {
        auto supported=suffixes(m.api->extensions);
        if (std::find(supported.begin(),supported.end(),wanted[0])!=supported.end()) return m.filename;
    }
    return {};
}
bool ImageProviders::writes(const std::string &module) const {
    for (auto &m : modules) if (m.filename==module && m.api->write) return true;
    return false;
}
void ImageProviders::encode(const std::string &module,const Image &im,const InfiltratrFileSinkV1 &out) const {
    for (auto &m : modules) if (m.filename==module && m.api->write) {
        const InfiltratrSurface s{size_t(im.cols),size_t(im.rows),im.pixels.size(),
                                 const_cast<uint32_t *>(im.pixels.data())};
        if (!m.api->write(&s,&out)) return;
        throw std::runtime_error(std::string(m.api->name)+" could not finish writing the picture.");
    }
    throw std::runtime_error("No installed provider can write that format. Choose a supported extension.");
}

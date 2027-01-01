// SPDX-License-Identifier: GPL-3.0-or-later
#include "document.hpp"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <cctype>
#include <stdexcept>
#include <system_error>
#include <unistd.h>

namespace fs=std::filesystem;
namespace {
[[noreturn]] void io(const char *what) { throw std::system_error(errno,std::generic_category(),what); }

struct Temporary {
    std::string name;
    int fd=-1;
    explicit Temporary(const Path &destination)
        :name((destination.parent_path()/".image-viewer-XXXXXX").string()) {
        fd=mkostemp(name.data(),O_CLOEXEC);
        if (fd<0) io("Cannot create the output file");
    }
    Temporary(const Temporary &)=delete;
    ~Temporary() {
        if (fd>=0) close(fd);
        if (!name.empty()) unlink(name.c_str());
    }
    static int32_t write_at(void *ctx,uint64_t where,const void *data,size_t count) {
        auto &self=*static_cast<Temporary *>(ctx);
        constexpr uint64_t max=uint64_t{1}<<32;
        if (where>max || count>max-where) return INFILTRATR_FILE_LIMIT;
        auto p=static_cast<const char *>(data);
        while (count) {
            ssize_t n=pwrite(self.fd,p,count,off_t(where));
            if (n<0 && errno==EINTR) continue;
            if (n<=0) return INFILTRATR_FILE_IO_ERROR;
            where+=n; p+=n; count-=n;
        }
        return 0;
    }
    void commit(const Path &target,const Identity &expected) {
        if (lseek(fd,0,SEEK_END)<=0) throw std::runtime_error("The provider returned an empty file.");
        if (expected.present && fchmod(fd,expected.st.st_mode&0777)) io("Cannot preserve file permissions");
        if (fsync(fd)) io("Cannot finish saving");
        int result=close(fd);
        fd=-1;
        if (result) io("Cannot finish saving");
        if (expected.present) {
            if (!expected.matches(target))
                throw std::runtime_error("The destination changed. Save a copy under a different name.");
            if (rename(name.c_str(),target.c_str())) io("Cannot replace destination");
            name.clear();
        } else {
            // An unrelated file created after the dialog must never be replaced.
            if (renameat2(AT_FDCWD,name.c_str(),AT_FDCWD,target.c_str(),RENAME_NOREPLACE)) io("Cannot create destination");
            name.clear();
        }
    }
};
void apply(Image &im,Edit action) {
    const size_t w=im.cols, h=im.rows;
    if (action==Edit::horizontal) {
        for (size_t y=0;y<h;++y)
            std::reverse(im.pixels.begin()+y*w,im.pixels.begin()+(y+1)*w);
    } else if (action==Edit::vertical) {
        for (size_t y=0;y<h/2;++y)
            std::swap_ranges(im.pixels.begin()+y*w,im.pixels.begin()+(y+1)*w,im.pixels.begin()+(h-1-y)*w);
    } else {
        std::vector<uint32_t> next(im.pixels.size());
        for (size_t y=0;y<h;++y) for (size_t x=0;x<w;++x) {
            size_t index=action==Edit::clockwise ? x*h+h-1-y : (w-1-x)*h+y;
            next[index]=im.pixels[y*w+x];
        }
        im.pixels.swap(next);
        std::swap(im.cols,im.rows);
        std::swap(im.width,im.height);
    }
}
}

Identity::Identity(const Path &file) {
    if (!lstat(file.c_str(),&st)) present=true;
    else if (errno!=ENOENT) io("Cannot inspect file");
}
bool Identity::matches(const Path &file) const {
    Identity now(file);
    const auto &b=now.st;
    return present==now.present && st.st_dev==b.st_dev && st.st_ino==b.st_ino &&
           st.st_size==b.st_size && st.st_mtim.tv_sec==b.st_mtim.tv_sec &&
           st.st_mtim.tv_nsec==b.st_mtim.tv_nsec && st.st_ctim.tv_sec==b.st_ctim.tv_sec &&
           st.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
}
void Document::open(const ImageProviders &providers,const Path &file) {
    Document next;
    next.path=fs::absolute(file);
    next.original=Identity(next.path);
    next.image=providers.load(next.path);
    if (!next.original.matches(next.path)) throw std::runtime_error("The picture changed while opening.");
    *this=std::move(next);
}
void Document::edit(Edit action) {
    if (empty() || image.frame) return;
    history.reserve(cursor+1);
    apply(image,action);
    history.resize(cursor);
    history.push_back(action);
    ++cursor;
}
void Document::undo() {
    if (!cursor) return;
    auto action=history[cursor-1];
    if (action==Edit::clockwise) action=Edit::counterclockwise;
    else if (action==Edit::counterclockwise) action=Edit::clockwise;
    apply(image,action);
    --cursor;
}
void Document::redo() {
    if (cursor<history.size()) { apply(image,history[cursor]); ++cursor; }
}

void Document::save(const ImageProviders &providers,const Path &dest,const Identity &before,
                    bool copyOriginal) const {
    if (copyOriginal && dirty()) throw std::runtime_error("Save or undo the edit before copying the original.");
    if (empty()) throw std::runtime_error("No open picture.");
    bool same=path==dest;
    if (before.present) {
        if (!S_ISREG(before.st.st_mode) || before.st.st_nlink!=1 || before.st.st_uid!=geteuid() ||
            access(dest.c_str(),W_OK))
            throw std::runtime_error("Choose a new file. This destination is linked, protected or read-only.");
        if (!same && before.st.st_ino==original.st.st_ino && before.st.st_dev==original.st.st_dev)
            throw std::runtime_error("Choose a different destination.");
    }
    if (same && !original.matches(path))
        throw std::runtime_error("The original changed on disk. Save your edits as a new file.");
    std::string module=(copyOriginal || same || !dest.has_extension()) ? image.module : providers.format(dest.extension());
    if (module.empty() && dest.extension()==path.extension()) module=image.module;
    if (module.empty()) throw std::runtime_error("Choose an extension listed in the Save As dialog.");
    Temporary file(dest);
    if (!dirty() && module==image.module) {
        if (!original.matches(path)) throw std::runtime_error("Reload before copying the changed file.");
        std::ifstream source(path,std::ios::binary);
        char bytes[65536];
        uint64_t size=0;
        while (source) {
            source.read(bytes,sizeof bytes);
            size_t n=size_t(source.gcount());
            if (n && Temporary::write_at(&file,size,bytes,n))
                throw std::runtime_error("Cannot finish the file copy.");
            size+=n;
        }
        if (!source.eof()) throw std::runtime_error("Cannot read the original.");
        if (!original.matches(path)) throw std::runtime_error("The original changed during the copy.");
    } else {
        const InfiltratrFileSinkV1 sink{&file,Temporary::write_at,nullptr};
        providers.encode(module,image,sink);
        // Reopen the completed output before allowing it to replace anything.
        Image check=providers.load(file.name,16);
        if (check.module!=module || check.width!=unsigned(image.cols) || check.height!=unsigned(image.rows))
            throw std::runtime_error("Saved picture failed the format or dimension check.");
    }
    file.commit(dest,before);
}

std::vector<Path> folder_entries(const Path &folder,bool hidden,const std::atomic_bool *cancel) {
    std::vector<std::pair<std::string,Path>> paths;
    std::error_code ec;
    for (fs::directory_iterator it(folder,ec), end; !ec && it!=end; it.increment(ec)) {
        if(cancel && cancel->load(std::memory_order_relaxed)) return {};
        Path p=it->path();
        if (!hidden && p.filename().string().front()=='.') continue;
        std::error_code error;
        if (!it->is_regular_file(error)) continue;
        // Group decimal runs by significant length, then by their digits.
        // No integer conversion, so arbitrarily long file numbers sort naturally.
        const auto name=p.filename().string();
        std::string key;
        for (size_t i=0;i<name.size();) {
            if (name[i]<'0' || name[i]>'9') {
                key.push_back(char(std::tolower(static_cast<unsigned char>(name[i++]))));
                continue;
            }
            size_t begin=i;
            while (i<name.size() && name[i]>='0' && name[i]<='9') ++i;
            while (begin+1<i && name[begin]=='0') ++begin;
            key+='0';
            for (int shift=24;shift>=0;shift-=8) key+=char((i-begin)>>shift);
            key.append(name,begin,i-begin);
        }
        paths.emplace_back(std::move(key),p);
    }
    if (ec) throw std::system_error(ec,"Cannot list the picture folder");
    std::sort(paths.begin(),paths.end());
    std::vector<Path> files;
    files.reserve(paths.size());
    for (auto &p : paths) files.push_back(std::move(p.second));
    return files;
}

std::vector<Path> pictures_in(const ImageProviders &providers,const Path &folder,bool hidden) {
    auto files=folder_entries(folder,hidden);
    files.erase(std::remove_if(files.begin(),files.end(),[&](const Path &p){return !providers.accepts(p);}),files.end());
    return files;
}

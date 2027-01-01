// SPDX-License-Identifier: GPL-3.0-or-later
#include "document.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
template<typename F> void rejects(F fn) {
    try { fn(); } catch (const std::exception &) { return; }
    assert(false);
}
std::string bytes(const Path &file) {
    std::ifstream in(file,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char **argv) {
    assert(argc==2);
    ImageProviders providers(argv[1]);
    char dir[]="/tmp/image-document-XXXXXX";
    Path folder=mkdtemp(dir);
    auto photo=folder/"10.png", another=folder/"2", edited=folder/"edited.PNG";
    fs::copy_file("build/fixtures/coast.png",photo);
    fs::copy_file("build/fixtures/coast.jpg",another);
    fs::copy_file(photo,folder/".hidden");
    std::ofstream(folder/"bad.png")<<"text";
    auto files=pictures_in(providers,folder,false);
    assert((files==std::vector<Path>{another,photo}));
    assert(pictures_in(providers,folder,true).size()==3);
    assert(pictures_in(ImageProviders(folder/"missing"),folder,true).empty());
    Document doc;
    doc.open(providers,photo);
    auto original=doc.image.pixels;
    for (auto action : {Edit::horizontal,Edit::vertical,Edit::counterclockwise,Edit::clockwise}) {
        doc.edit(action);
        assert(doc.dirty() && original!=doc.image.pixels);
        doc.undo(); assert(!doc.dirty() && doc.image.pixels==original);
        doc.redo(); assert(doc.dirty());
        doc.undo();
    }
    doc.edit(Edit::clockwise);
    assert(doc.image.cols==360 && doc.image.rows==640 && doc.image.pixels[359]==original[0]);
    doc.save(providers,edited,Identity(edited));
    assert(providers.load(edited).pixels==doc.image.pixels);
    doc.save(providers,photo,doc.original);
    assert(providers.load(photo).pixels==doc.image.pixels);
    const auto preserved=bytes(photo);
    rejects([&]{ doc.save(providers,photo,doc.original); });
    rejects([&]{ doc.save(providers,photo,Identity()); });
    rejects([&]{ doc.save(providers,folder/"a.unknown",Identity()); });
    assert(bytes(photo)==preserved);
    doc.open(providers,another);
    doc.save(providers,folder/"copy.jpg",Identity());
    assert(bytes(another)==bytes(folder/"copy.jpg"));
    doc.edit(Edit::vertical);
    for (const auto &ext:{"bmp","jpeg","png","gif","tif","tiff","svg","avif"}) {
        auto out=folder/(std::string("Save As.")+ext);
        doc.save(providers,out,Identity());
        assert(providers.load(out).module==providers.format(ext));
    }
    fs::copy_file(another,folder/"misnamed.png");
    doc.open(providers,folder/"misnamed.png");
    doc.save(providers,folder/"original.png",Identity(),true);
    assert(bytes(another)==bytes(folder/"original.png"));
    doc.open(providers,"build/fixtures/coast.avif");
    doc.edit(Edit::horizontal);
    for (const auto &name:{"other.avif","other.svg","other.tiff"}) {
        doc.save(providers,folder/name,Identity());
        assert(providers.load(folder/name).pixels==doc.image.pixels);
    }
    doc.save(providers,folder/"converted.png",Identity());
    assert(providers.load(folder/"converted.png").pixels==doc.image.pixels);
    doc.image.cols=doc.image.width=3007; doc.image.rows=doc.image.height=3;
    doc.image.pixels.resize(3007*3);
    doc.save(providers,folder/"wide.png",Identity());
    assert(providers.load(folder/"wide.png").cols==3007);
    for (auto &it:fs::directory_iterator(folder))
        assert(it.path().filename().string().find(".image-viewer-")==std::string::npos);
    fs::remove_all(folder);
    std::cout<<"Navigation, full-size transforms, undo, redo, export and safe replacement passed\n";
}

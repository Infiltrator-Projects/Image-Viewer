// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
int main(int argc,char **argv) {
    try {
        Paths paths;bool folder=false,start=false,full=false,options=true;
        for(int i=1;i<argc;i++) {
            Text s=argv[i];
            if(options && s=="--") options=false;
            else if(options && s=="--open-folder") folder=true;
            else if(options && (s=="--slide-show" || s=="-s" || s=="--slideshow")) start=true;
            else if(options && (s=="--fullscreen" || s=="-f")) full=true;
            else if(!options || s.empty() || s.front()!='-') paths.push_back(s.rfind("file:",0)==0?fromUri(s):Path(s));
        }
        Viewer viewer;
        try {
            if(!paths.empty()) viewer.open(std::move(paths));
            else if(folder) viewer.request(true);
            if(start && !viewer.doc.empty()) viewer.slideshow(true);
            else if(full) viewer.full(true);
        } catch(const std::exception &error) {viewer.message("Image Viewer",error.what());}
        viewer.run();
    } catch(const std::exception &) {return 1;}
    return 0;
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "document.hpp"
#include <iostream>

int main(int argc,char **argv) {
    if (argc<2 || std::string(argv[1])=="--help" || std::string(argv[1])=="--version") {
        std::cout<<"Image Viewer "<<VIEWER_VERSION<<" (command line)\n";
        if (argc<2 || std::string(argv[1])=="--help")
            std::cout<<"Usage: image-viewer FILE ...\nThis build has no graphical window.\n";
        return 0;
    }
    ImageProviders providers;
    int result=0;
    for(int i=1;i<argc;++i) {
        try {
            Document doc;
            doc.open(providers,argv[i]);
            std::cout<<doc.path<<"  "<<doc.image.name<<"  "<<doc.image.cols<<" x "
                     <<doc.image.rows<<"  "<<doc.image.frames<<" frame(s)\n";
        } catch(const std::exception &e) {
            std::cerr<<argv[i]<<": "<<e.what()<<'\n';
            result=1;
        }
    }
    return result;
}

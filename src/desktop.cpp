// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <iomanip>

namespace {
// Send desktop requests to the user's running desktop over its local session bus.
// No shell, command launcher or toolkit is involved.
struct Data {
    Bytes bytes;
    void align(size_t boundary) {while(bytes.size()%boundary) bytes.push_back(0);}
    void put(size_t p,uint32_t n) {for(int i=0;i<4;++i) bytes.at(p+i)=uint8_t(n>>(8*i));}
    size_t integer(uint32_t n) {align(4);auto p=bytes.size();bytes.resize(p+4);put(p,n);return p;}
    uint32_t get(size_t p) const {
        uint32_t n=0;for(int i=0;i<4;++i)n|=uint32_t(bytes.at(p+i))<<(8*i);
        return n;
    }
    void chars(const Text &s) {bytes.insert(bytes.end(),s.begin(),s.end());bytes.push_back(0);}
    void string(const Text &s) {integer(s.size());chars(s);}
    void signature(const Text &s) {bytes.push_back(uint8_t(s.size()));chars(s);}
    void tag(unsigned index,const Text &type) {align(8);bytes.push_back(uint8_t(index));signature(type);}
    void field(unsigned index,const Text &s) {tag(index,"s");string(s);}
    void options(bool wallpaper) {
        size_t length=integer(0);align(8);size_t first=bytes.size();
        string(wallpaper?"show-preview":"ask");signature("b");integer(1);
        if(wallpaper) {align(8);string("set-on");signature("s");string("background");}
        put(length,bytes.size()-first);
    }
};
struct Descriptor {
    int fd;
    ~Descriptor() {if(fd>=0) close(fd);}
};
class Session {
    Descriptor socketFd{-1};
    uint32_t serial=0;
    bool handoff=false;
    [[noreturn]] static void failure() {throw std::runtime_error("This desktop service is unavailable.");}
    void readAll(void *memory,size_t length) {
        auto p=static_cast<uint8_t*>(memory);
        while(length) {
            auto n=recv(socketFd.fd,p,length,0);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) failure();
            p+=n;length-=n;
        }
    }
    void transmit(const void *memory,size_t length,int file=-1) {
        auto p=static_cast<const uint8_t*>(memory);
        while(length) {
            iovec vec{const_cast<uint8_t*>(p),length};
            msghdr msg{};msg.msg_iov=&vec;msg.msg_iovlen=1;
            alignas(cmsghdr) unsigned char ancillary[CMSG_SPACE(sizeof(int))]{};
            if(file>=0) {
                if(!handoff) failure();
                msg.msg_control=ancillary;msg.msg_controllen=sizeof(ancillary);
                auto h=CMSG_FIRSTHDR(&msg);
                h->cmsg_level=SOL_SOCKET;h->cmsg_type=SCM_RIGHTS;h->cmsg_len=CMSG_LEN(sizeof(int));
                std::memcpy(CMSG_DATA(h),&file,sizeof(file));
            }
            auto n=sendmsg(socketFd.fd,&msg,MSG_NOSIGNAL);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) failure();
            file=-1;p+=n;length-=n;
        }
    }
    void sendLine(Text line) {line+="\r\n";transmit(line.data(),line.size());}
    Text readLine() {
        Text s;
        while(s.size()<1024) {
            char c;readAll(&c,1);if(c=='\n') return s;if(c!='\r') s+=c;
        }
        failure();
    }
public:
    Session() {
        auto address=env("DBUS_SESSION_BUS_ADDRESS","unix:path=/run/user/"+std::to_string(getuid())+"/bus");
        if(address.rfind("unix:path=",0)!=0) failure();
        auto path=address.substr(10,address.find_first_of(",;")-10);
        sockaddr_un endpoint{};endpoint.sun_family=AF_UNIX;
        if(path.empty() || path.size()>=sizeof(endpoint.sun_path)) failure();
        std::memcpy(endpoint.sun_path,path.c_str(),path.size()+1);
        socketFd.fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);
        if(socketFd.fd<0 || connect(socketFd.fd,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint))) failure();
        timeval timeout{6,0};
        setsockopt(socketFd.fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        setsockopt(socketFd.fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        std::ostringstream uid;uid<<std::hex;
        for(auto ch:std::to_string(geteuid())) uid<<unsigned(ch);
        sendLine(Text(1,0)+"AUTH EXTERNAL "+uid.str());
        if(readLine().rfind("OK ",0)!=0) failure();
        sendLine("NEGOTIATE_UNIX_FD");handoff=readLine()=="AGREE_UNIX_FD";sendLine("BEGIN");
        call("org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","Hello","",Data{});
    }
    void call(const Text &bus,const Text &path,const Text &interface,const Text &method,
              const Text &signature,const Data &body,int file=-1) {
        Data h;
        h.bytes={'l',1,0,1};h.integer(body.bytes.size());h.integer(++serial);h.integer(0);
        h.tag(1,"o");h.string(path);h.field(2,interface);h.field(3,method);h.field(6,bus);
        if(!signature.empty()) {h.tag(8,"g");h.signature(signature);}
        if(file>=0) {h.tag(9,"u");h.integer(1);}
        h.put(12,h.bytes.size()-16);h.align(8);
        h.bytes.insert(h.bytes.end(),body.bytes.begin(),body.bytes.end());
        transmit(h.bytes.data(),h.bytes.size(),file);
        for(int i=0;i<32;++i) {
            Data reply;reply.bytes.resize(16);
            readAll(reply.bytes.data(),16);
            if(reply.bytes[0]!='l' || reply.get(4)>1048576 || reply.get(12)>65536) failure();
            size_t size=reply.get(4)+((reply.get(12)+7)&~7u);
            Bytes content(size);if(size) readAll(content.data(),size);
            if(reply.bytes[1]==2) return;
            if(reply.bytes[1]==3) {
                size_t start=size-reply.get(4);
                if(reply.get(4)>=5) {
                    auto msg=Text(reinterpret_cast<const char*>(content.data()+start+4),reply.get(4)-5);
                    throw std::runtime_error("Desktop request failed. "+msg.substr(0,240));
                }
                failure();
            }
        }
        failure();
    }
};
Text parentName(const Window &window) {
    std::ostringstream id;id<<"x11:"<<std::hex<<window.id;return id.str();
}
constexpr auto portal="org.freedesktop.portal.Desktop";
constexpr auto desktopPath="/org/freedesktop/portal/desktop";
}
void Viewer::openWith() {
    Descriptor file{::open(doc.path.c_str(),O_RDONLY|O_CLOEXEC)};
    if(file.fd<0) throw std::runtime_error("The picture is no longer available.");
    Data b;b.string(parentName(window));b.integer(0);b.options(false);
    Session().call(portal,desktopPath,"org.freedesktop.portal.OpenURI","OpenFile","sha{sv}",b,file.fd);
}
void Viewer::showFolder() {
    Data b;auto n=b.integer(0);b.string(fileUri(doc.path));b.put(n,b.bytes.size()-4);b.string("");
    Session().call("org.freedesktop.FileManager1","/org/freedesktop/FileManager1",
                   "org.freedesktop.FileManager1","ShowItems","ass",b);
}
void Viewer::background() {
    if(doc.dirty() && !save(false)) return;
    Data b;b.string(parentName(window));b.string(fileUri(doc.path));b.options(true);
    Session().call(portal,desktopPath,"org.freedesktop.portal.Wallpaper","SetWallpaperURI","ssa{sv}",b);
}

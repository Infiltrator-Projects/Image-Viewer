// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.hpp"
#include <sys/socket.h>
#include <sys/un.h>
#include <iomanip>
#include <cstring>

namespace {
Text page(const Image &im,int paper,int orientation,int margin) {
    const int sizes[][2]={{595,842},{612,792},{420,595},{842,1191}};
    int w=sizes[paper][0],h=sizes[paper][1];
    if(orientation==2 || (!orientation && im.cols>im.rows)) std::swap(w,h);
    double s=std::min(double(w-2*margin)/im.cols,double(h-2*margin)/im.rows);
    double x=im.cols*s,y=im.rows*s;
    std::ostringstream draw;
    draw<<std::fixed<<std::setprecision(4)<<"q\n"<<x<<" 0 0 "<<y<<" "<<(w-x)*.5<<" "<<(h-y)*.5<<" cm\n/Picture Do\nQ\n";
    Text body=draw.str();
    Text pdf="%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
    pdf.reserve(im.pixels.size()*3+1600);
    std::vector<size_t> offsets;
    auto object=[&](const Text &data) {
        offsets.push_back(pdf.size());pdf+=std::to_string(offsets.size())+" 0 obj\n"+data;
    };
    object("<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    object("<< /Type /Pages /Count 1 /Kids [3 0 R] >>\nendobj\n");
    object("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 "+std::to_string(w)+" "+std::to_string(h)+
           "] /Resources << /XObject << /Picture 4 0 R >> >> /Contents 5 0 R >>\nendobj\n");
    object("<< /Type /XObject /Subtype /Image /Width "+std::to_string(im.cols)+" /Height "+std::to_string(im.rows)+
           " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length "+std::to_string(im.pixels.size()*3)+" >>\nstream\n");
    for(auto p:im.pixels) {
        if(im.alpha) p=blend(0xffffff,p,p>>24);
        pdf+=char(p>>16);pdf+=char(p>>8);pdf+=char(p);
    }
    pdf+="\nendstream\nendobj\n";
    object("<< /Length "+std::to_string(body.size())+" >>\nstream\n"+body+"endstream\nendobj\n");
    std::ostringstream end;
    end<<"xref\n0 6\n0000000000 65535 f \n";
    for(auto offset:offsets) end<<std::setw(10)<<std::setfill('0')<<offset<<" 00000 n \n";
    end<<"trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n"<<pdf.size()<<"\n%%EOF\n";
    pdf+=end.str();return pdf;
}
struct Spool {
    int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);
    ~Spool() {if(fd>=0) close(fd);}
    void sendAll(const Text &s) {
        for(size_t i=0;i<s.size();) {
            auto n=send(fd,s.data()+i,s.size()-i,MSG_NOSIGNAL);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) throw std::runtime_error("The print service closed the connection.");
            i+=size_t(n);
        }
    }
    Text submit(const Text &path,const Text &request,const Text &data) {
        sockaddr_un address{};address.sun_family=AF_UNIX;
        std::strcpy(address.sun_path,"/run/cups/cups.sock");
        if(fd<0 || connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address)))
            throw std::runtime_error("The local print service is unavailable.");
        timeval timeout{data.empty()?2:30,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        sendAll("POST "+path+" HTTP/1.1\r\nHost: localhost:631\r\nContent-Type: application/ipp\r\nConnection: close\r\nContent-Length: "+
                std::to_string(request.size()+data.size())+"\r\n\r\n"+request);
        sendAll(data);
        Text response;
        char buffer[16384];
        while(response.size()<16*1024*1024) {
            auto n=recv(fd,buffer,sizeof(buffer),0);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) break;
            response.append(buffer,size_t(n));
        }
        auto p=response.find("\r\n\r\n");
        if(p==Text::npos || response.substr(9,3)!="200") throw std::runtime_error("The local print service did not accept the request.");
        Text result=response.substr(p+4);
        if(lower(response.substr(0,p)).find("transfer-encoding: chunked")!=Text::npos) {
            Text raw;
            for(size_t i=0;i<result.size();) {
                size_t newline=result.find("\r\n",i);
                if(newline==Text::npos) throw std::runtime_error("Incomplete print response.");
                size_t count=std::stoul(result.substr(i,newline-i),nullptr,16);
                if(!count) break;
                i=newline+2;
                if(count>result.size()-i) throw std::runtime_error("Incomplete print response.");
                raw.append(result,i,count);i+=count+2;
            }
            result.swap(raw);
        }
        if(result.size()<9 || result[2]!=0) throw std::runtime_error("The printer declined this request.");
        return result;
    }
};
Text word(unsigned n) {return Text{char(n>>8),char(n)};}
void attribute(Text &s,unsigned tag,const Text &key,const Text &value) {
    s+=char(tag);s+=word(key.size());s+=key;s+=word(value.size());s+=value;
}
Text printRequest(unsigned operation) {
    Text q=word(0x0101)+word(operation)+word(0)+word(1)+char(1);
    attribute(q,0x47,"attributes-charset","utf-8");attribute(q,0x48,"attributes-natural-language","en");
    return q;
}
Strings printers() {
    auto q=printRequest(0x4002);
    attribute(q,0x44,"requested-attributes","printer-name");
    Text result=Spool().submit("/",q+char(3),"");
    Strings names;
    size_t p=8;
    auto field=[&](){
        size_t length=uint8_t(result.at(p))*256+uint8_t(result.at(p+1));p+=2;
        Text s=result.substr(p,length);p+=length;return s;
    };
    while(p<result.size()) {
        auto tag=uint8_t(result[p++]);if(tag==3) break;
        if(tag<16) continue;
        auto key=field();auto value=field();
        if(key=="printer-name" && !value.empty()) names.push_back(value);
    }
    return names;
}
}
void Viewer::print() {
    Dialog d(window,"Print",502,370,{"_Cancel","_Print"});
    Strings destinations;
    try {destinations=printers();} catch(const std::exception &error) {d.status=error.what();}
    if(destinations.empty() && d.status.empty()) d.status="No printers are configured.";
    destinations.push_back("Print to PDF");
    int printer=CreateGadgetA(d,{Field::select,"Printer","",false,0,destinations});
    int paper=CreateGadgetA(d,{Field::select,"Paper size","",false,0,{"A4","Letter","A5","A3"}});
    int orientation=CreateGadgetA(d,{Field::select,"Orientation","",false,0,{"Automatic","Portrait","Landscape"}});
    int margin=CreateGadgetA(d,{Field::select,"Margins","",false,0,{"12.7 mm","6.35 mm","None"}});
    int copies=CreateGadgetA(d,{Field::input,"Copies","1"});
    CreateGadgetA(d,{Field::note,"","Fit the current picture to one page."});
    d.def=1;
    if(d.run()!=1) return;
    int count=number(d.fields[copies].value,0);
    if(count<1 || count>99) throw std::runtime_error("Choose a copy count between 1 and 99.");
    int destination=d.fields[printer].choice,size=d.fields[paper].choice;
    int margins[]={36,18,0};
    auto pdf=page(doc.image,size,d.fields[orientation].choice,margins[d.fields[margin].choice]);
    if(destination==int(destinations.size())-1) {
        auto target=requestFile(d.win,ASL_SAVE_AS,"Print to PDF",folder,false,doc.path.stem().string()+".pdf");
        if(target.empty()) return;
        if(lower(target.extension().string())!=".pdf") throw std::runtime_error("Choose a PDF filename.");
        Identity before(target);
        if(before.present && (!S_ISREG(before.st.st_mode) || before.st.st_uid!=geteuid() ||
           (before.st.st_dev==doc.original.st.st_dev && before.st.st_ino==doc.original.st.st_ino)))
            throw std::runtime_error("Choose a new PDF file.");
        atomicText(target,pdf);return;
    }
    auto path="/printers/"+encodePath(destinations.at(destination));
    auto q=printRequest(2);
    attribute(q,0x45,"printer-uri","ipp://localhost:631"+path);
    attribute(q,0x42,"requesting-user-name",env("USER","user"));
    attribute(q,0x42,"job-name",doc.path.filename().string());
    attribute(q,0x49,"document-format","application/pdf");
    q+=char(2);attribute(q,0x21,"copies",word(0)+word(count));
    const char *media[]={"iso_a4_210x297mm","na_letter_8.5x11in","iso_a5_148x210mm","iso_a3_297x420mm"};
    attribute(q,0x44,"media",media[size]);
    Spool().submit(path,q+char(3),pdf);
}

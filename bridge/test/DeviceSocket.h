#pragma once
#include "../StationWire.h"
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <unistd.h>
#include <csignal>
#include <iostream>
#include <cerrno>

namespace lab {
using namespace std;
struct LinkError : runtime_error { using runtime_error::runtime_error; };
inline void require(bool ok, const char* reason) {
    if (!ok) throw runtime_error(reason);
}
struct Socket {
    int fd;
    explicit Socket(int f):fd(f) {
        if (fd<0) throw LinkError("socket unavailable");
        int one=1;
        setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
        timeval tv{2,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);
    }
    Socket(const Socket&)=delete;
    ~Socket(){close(fd);}
    void writeAll(const void* data,size_t n) const {
        auto p=static_cast<const char*>(data);
        while(n) {
            auto k=send(fd,p,n,0);
            if(k<=0) throw LinkError("TCP write failed");
            p+=k; n-=k;
        }
    }
    void readAll(void* data,size_t n) const {
        auto p=static_cast<char*>(data);
        while(n) {
            auto k=recv(fd,p,n,0);
            if(k<=0) throw LinkError("incomplete device frame");
            p+=k; n-=k;
        }
    }
    void put(const wire::Frame& f) const {
        auto bytes=wire::encode(f);
        uint32_t len=htonl(bytes.size());
        writeAll(&len,4);
        writeAll(bytes.data(),bytes.size());
    }
    wire::Frame get() const {
        uint32_t len;
        readAll(&len,4);
        len=ntohl(len);
        if (!len || len>1024*1024) throw LinkError("invalid device frame length");
        vector<uint8_t> bytes(len);
        readAll(bytes.data(),len);
        return wire::decode(bytes);
    }
    void line(const string& s) const {
        auto text=s+"\n";
        writeAll(text.data(),text.size());
    }
};

}

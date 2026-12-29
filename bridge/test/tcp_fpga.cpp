// Isolated TCP FPGA pair. No Java protocol and no generated business frames.
#include "DeviceSocket.h"
#include <memory>
#include <optional>
using namespace lab;
struct Port {
    unique_ptr<Socket> listener,link;
    optional<wire::UserSetConfig> cfg;
    string call;
    uint32_t seq=0;
    void reset() { link.reset(); cfg.reset(); call.clear(); }
};
int main() {
    signal(SIGPIPE,SIG_IGN);
    Port ports[4];
    for(int i=0;i<4;++i) {
        auto& s=ports[i].listener;
        s=make_unique<Socket>(socket(AF_INET,SOCK_STREAM,0));
        sockaddr_in a{};
        a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        a.sin_port=htons(19810+10*(i/2)+i%2);
        int one=1;
        setsockopt(s->fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
        if(::bind(s->fd,(sockaddr*)&a,sizeof a)||listen(s->fd,2)) return 3;
    }
    for(;;) {
        pollfd events[8]{};
        for(int i=0;i<4;++i) {
            events[i]={ports[i].listener->fd,POLLIN,0};
            events[i+4]={ports[i].link?ports[i].link->fd:-1,POLLIN,0};
        }
        if(poll(events,8,-1)<0) return 4;
        for(int i=0;i<4;++i) {
            auto& p=ports[i];
            try {
                if(events[i].revents) {
                    p.reset();
                    p.link=make_unique<Socket>(accept(p.listener->fd,nullptr,nullptr));
                    continue;
                }
                if(!events[i+4].revents || !p.link) continue;
                auto f=p.link->get();
                if(f.type=="configure") {
                    auto next=wire::unpack(f.payload);
                    require(next.networkId==f.source && !f.callId.empty() && !f.seq,"invalid configuration");
                    p.call.clear();
                    p.cfg=next;
                    auto current=wire::active(*p.cfg);
                    p.link->put({"configured",current.networkId,f.callId,0,wire::pack(current)});
                    cerr<<i<<" configured "<<current.networkId<<" "<<current.mode<<endl;
                    continue;
                }
                require(i%2==0 && p.cfg && f.source==p.cfg->networkId,"invalid source");
                if(f.type=="data") require(p.cfg->mode=="data" && !f.payload.empty(),"invalid data");
                else {
                    require(p.cfg->mode=="voice" && !f.callId.empty(),"invalid mode");
                    if(f.type=="start") {p.call=f.callId;p.seq=0;}
                    require(p.call==f.callId && f.seq==p.seq,"invalid call");
                    if(f.type=="audio") {require(f.payload.size()==160,"invalid audio"); ++p.seq;}
                    else if(f.type=="end") p.call.clear();
                    else require(f.type=="start","invalid frame");
                }
                auto& peer=ports[3-i];
                if(!peer.link || !peer.cfg || peer.cfg->mode!=p.cfg->mode ||
                   peer.cfg->channel!=p.cfg->channel || peer.cfg->networkId==f.source) {
                    cerr<<i<<" drop "<<f.type<<endl; continue;
                }
                try {
                    peer.link->put(f);
                    if(f.type!="audio") cerr<<i<<"->"<<3-i<<" "<<f.type<<" "<<f.seq<<" "<<f.payload.size()<<endl;
                } catch(const LinkError&) {peer.reset();}
            } catch(const exception& e) {cerr<<i<<" "<<e.what()<<endl;p.reset();}
        }
    }
}

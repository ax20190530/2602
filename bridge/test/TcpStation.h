#pragma once
// POSIX loopback-only transport for the custom FPGA test device.
// No SDK symbols, direct peer connections, or local receive callbacks on TX.
#include "DeviceSocket.h"
#include "../StationBase64.h"

namespace lab {
struct Station {
    const Socket& java;
    const Socket& fpga;
    const bool tx;
    StationConfig active{};
    string call,source;
    uint32_t count=0;

    void configure(const string& line,long long id) {
        active={};
        require(id>0 && (!tx || call.empty()),"invalid id or busy");
        call.clear();
        source.clear();
        auto cfg=StationConfig::parse(line);
        auto token=to_string(cfg.revision);
        fpga.put({"configure",cfg.networkId,token,0,wire::pack(cfg)});
        auto reply=fpga.get();
        require(reply.type=="configured" && reply.callId==token && reply.source==cfg.networkId
                && reply.seq==0,"device configuration acknowledgement mismatch");
        auto actual=wire::active(wire::unpack(reply.payload));
        cfg.verify(actual);
        actual.revision=cfg.revision;
        active=actual;
        java.line(active.ack(id,tx?"send":"recv"));
        cerr<<"confirmed "<<active.revision<<" "<<active.networkId<<" "<<active.mode<<endl;
    }
    void command(const string& line) {
        auto type=JsonGetString(line,"type");
        auto id=JsonGetInt(line,"id",0);
        string suffix=",\"id\":"+to_string(id);
        try {
            if(type=="configure") return configure(line,id);
            if(type=="status") {
                java.line("{\"type\":\"status\""+suffix+",\"payload\":{\"fpgaConnected\":true,\"networkId\":\""+
                    active.networkId+"\",\"mode\":\""+active.mode+"\",\"transport\":\"tcp-lab\"}}");
                return;
            }
            require(tx && active.revision>0,"station unconfirmed or RX only");
            if(type=="txData") {
                require(active.mode=="data","not data mode");
                auto bytes=Base64Decode(JsonGetString(line,"payload"));
                require(!bytes.empty(),"empty data");
                fpga.put({"data",active.networkId,"",0,bytes});
                java.line("{\"type\":\"txDataResult\""+suffix+",\"ok\":true,\"frames\":1,\"bytes\":"+to_string(bytes.size())+"}");
                return;
            }
            string cid=JsonGetString(line,"callId");
            require(active.mode=="voice" && !cid.empty(),"invalid voice call");
            suffix+=",\"callId\":\""+JsonEscape(cid)+"\"";
            if(type=="voiceStart") {
                require(call.empty() && JsonGetInt(line,"sampleRate")==8000,"busy or unsupported sample rate");
                fpga.put({"start",active.networkId,cid,0,{}});
                call=cid; count=0;
                java.line("{\"type\":\"voiceStarted\""+suffix+"}");
            } else if(type=="voiceFrame") {
                auto bytes=Base64Decode(JsonGetString(line,"frame"));
                require(cid==call && bytes.size()==160 && JsonGetInt(line,"seq",-1)==count,"invalid audio");
                fpga.put({"audio",active.networkId,call,count,bytes});
                ++count;
            } else if(type=="voiceEnd") {
                require(cid==call,"wrong call");
                fpga.put({"end",active.networkId,call,count,{}});
                call.clear();
                java.line("{\"type\":\"voiceResult\""+suffix+",\"ok\":true,\"frames\":"+to_string(count)+
                          ",\"alawBytes\":"+to_string(160*count)+"}");
            } else throw runtime_error("unsupported command");
        } catch(const LinkError&) { throw; }
        catch(const exception& e) {
            java.line("{\"type\":\"error\""+suffix+",\"message\":\""+JsonEscape(e.what())+"\"}");
        }
    }
    void receive(const wire::Frame& f) {
        if(tx || !active.revision || f.source==active.networkId) return;
        if(f.type=="data" && active.mode=="data") {
            java.line("{\"type\":\"rxPacket\",\"payload\":\""+Base64Encode(f.payload.data(),f.payload.size())+"\"}");
            return;
        }
        if(active.mode!="voice" || f.callId.empty()) return;
        string cid=",\"callId\":\""+JsonEscape(f.callId)+"\"";
        if(f.type=="start" && call.empty()) {
            call=f.callId; source=f.source; count=0;
            java.line("{\"type\":\"rxVoiceStart\""+cid+",\"radioCode\":\""+JsonEscape(source)+"\",\"sampleRate\":8000}");
        } else if(call==f.callId && source==f.source) {
            require(f.seq==count,"voice frame discontinuity");
            if(f.type=="audio" && f.payload.size()==160) {
                java.line("{\"type\":\"rxVoiceFrame\""+cid+",\"seq\":"+to_string(count)+
                          ",\"frame\":\""+Base64Encode(f.payload.data(),160)+"\"}");
                ++count;
            } else if(f.type=="end") {
                java.line("{\"type\":\"rxVoiceEnd\""+cid+",\"frames\":"+to_string(count)+"}");
                call.clear();
            } else throw LinkError("invalid voice frame");
        }
    }
    void serve() {
        string buffer;
        for(;;) {
            pollfd events[]={{java.fd,POLLIN,0},{fpga.fd,POLLIN,0}};
            int rc=poll(events,2,!tx && !call.empty()?5000:-1);
            if(rc<0) throw LinkError("poll failed");
            // A missing end frame must not block the next call. Java separately
            // marks the recording interrupted. Never synthesize an end frame.
            if(!rc) { call.clear(); source.clear(); count=0; continue; }
            if(events[1].revents) receive(fpga.get());
            if(!events[0].revents) continue;
            char chunk[8192];
            auto n=recv(java.fd,chunk,sizeof chunk,0);
            if(n<=0) return;
            buffer.append(chunk,n);
            if(buffer.size()>1024*1024) throw LinkError("oversize Java message");
            size_t end;
            while((end=buffer.find('\n'))!=string::npos) {
                command(buffer.substr(0,end));
                buffer.erase(0,end+1);
            }
        }
    }
};
inline int run(int argc,char** argv,bool tx) {
    signal(SIGPIPE,SIG_IGN);
    if(argc!=2 || (string(argv[1])!="1" && string(argv[1])!="2")) return 2;
    int offset=10*atoi(argv[1])+(!tx);
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    addr.sin_port=htons(19700+offset);
    Socket listener(socket(AF_INET,SOCK_STREAM,0));
    int one=1;
    setsockopt(listener.fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    if(::bind(listener.fd,(sockaddr*)&addr,sizeof addr) || listen(listener.fd,2)) return 3;
    addr.sin_port=htons(19800+offset);
    for(;;) {
        try {
            Socket java(accept(listener.fd,nullptr,nullptr));
            Socket fpga(socket(AF_INET,SOCK_STREAM,0));
            if(connect(fpga.fd,(sockaddr*)&addr,sizeof addr)) throw LinkError("FPGA unavailable");
            Station station{java,fpga,tx,{}, {}, {},0};
            station.serve();
        } catch(const exception& e) { cerr<<e.what()<<endl; }
    }
}
}

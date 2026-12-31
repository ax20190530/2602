#ifndef SINCGARS_STATION_WIRE_H
#define SINCGARS_STATION_WIRE_H
#include "config.h"
#include "DataTran.h"
#include "StationProtocol.h"
#include <zlib.h>

namespace wire {
using Bytes = std::vector<uint8_t>;
struct Frame {
    std::string type, source, callId;
    uint32_t seq;
    Bytes payload;
};
struct UserSetConfig {
    std::string networkId,mode,waveform,radioVersion,joinMode;
    uint32_t rateBps,fskDeviationKhz,channel;
};

inline void number(Bytes& b,uint32_t n) {
    for(int i=24;i>=0;i-=8) b.push_back(uint8_t(n>>i));
}
inline void field(Bytes& b,const std::string& v) {
    if(v.size()>255) throw std::runtime_error("oversize wire field");
    b.push_back(uint8_t(v.size()));
    b.insert(b.end(),v.begin(),v.end());
}
struct Reader {
    const Bytes& b;
    size_t i=0;
    void need(size_t n) const {
        if(n>b.size()-i) throw std::runtime_error("short wire frame");
    }
    uint32_t integer() {
        need(4);
        uint32_t v=0;
        for(int j=0;j<4;j++) v=(v<<8)|b[i++];
        return v;
    }
    std::string text() {
        need(1);
        size_t n=b[i++];
        need(n);
        i+=n;
        return std::string(b.begin()+i-n,b.begin()+i);
    }
};
inline Bytes pack(const StationConfig& c) {
    Bytes b;
    field(b,c.networkId); field(b,c.mode); field(b,c.waveform);
    field(b,c.radioVersion); field(b,c.joinMode);
    number(b,c.rateBps); number(b,c.fskDeviationKhz); number(b,c.channel);
    return b;
}
inline UserSetConfig unpack(const Bytes& b) {
    Reader r{b};
    UserSetConfig c{r.text(),r.text(),r.text(),r.text(),r.text(),r.integer(),r.integer(),r.integer()};
    if(r.i!=b.size() || (c.mode!="data" && c.mode!="voice") || c.networkId.empty() ||
       c.networkId.size()>3 || c.networkId.find_first_not_of("0123456789")!=std::string::npos ||
       c.channel<0 || c.channel>7 || c.rateBps>100000000 || c.fskDeviationKhz>100 ||
       c.waveform.empty() || c.radioVersion.empty() || c.joinMode.empty())
        throw std::runtime_error("invalid device parameters");
    return c;
}
inline StationConfig active(const UserSetConfig& c) {
    return {c.networkId,c.mode,c.waveform,c.radioVersion,c.joinMode,0,c.rateBps,c.fskDeviationKhz,c.channel};
}
inline Bytes encode(const Frame& f) {
    Bytes b{'S','C','L',1};
    field(b,f.type); field(b,f.source); field(b,f.callId);
    number(b,f.seq);
    b.insert(b.end(),f.payload.begin(),f.payload.end());
    if(b.size()>1024*1024-4) throw std::runtime_error("oversize device frame");
    number(b,crc32(0,b.data(),b.size()));
    return b;
}
inline Frame decode(const Bytes& b) {
    Reader r{b};
    if(b.size()<15 || b.size()>1024*1024 || r.integer()!=0x53434c01 ||
       Reader{b,b.size()-4}.integer()!=crc32(0,b.data(),b.size()-4))
        throw std::runtime_error("invalid device frame");
    Frame f{r.text(),r.text(),r.text(),r.integer(),{}};
    r.need(4);
    f.payload.assign(b.begin()+r.i,b.end()-4);
    return f;
}
}
#endif

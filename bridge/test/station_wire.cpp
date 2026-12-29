#include "../StationWire.h"
#include <cassert>
#include <iostream>

int main() {
    StationConfig cfg{"01","voice","SINCGARS","domestic","late",7,16000,5,1};
    wire::Frame f{"configure","01","7",0,wire::pack(cfg)};
    auto bytes=wire::encode(f);
    auto result=wire::decode(bytes);
    assert(result.source=="01" && result.callId=="7" && result.type=="configure");
    cfg.verify(wire::active(wire::unpack(result.payload)));
    for(size_t n=0;n<bytes.size();++n) {
        try { wire::decode({bytes.begin(),bytes.begin()+n}); assert(false); }
        catch(const std::runtime_error&) {}
        auto damaged=bytes;
        damaged[n]^=1;
        try { wire::decode(damaged); assert(false); }
        catch(const std::runtime_error&) {}
    }
    std::cout<<"PASS config roundtrip, truncation and corruption"<<std::endl;
}

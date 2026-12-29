#include "../StationProtocol.h"
#include <cassert>
#include <iostream>

template<class Fn>
void rejects(Fn fn) {
    try { fn(); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("unexpected configuration success");
}

int main() {
    const std::string line = R"({"networkId":"01","mode":"voice","waveform":"SINCGARS","radioVersion":"domestic","joinMode":"late","revision":9,"rateBps":16000,"fskDeviationKhz":5,"channel":1})";
    const auto cfg = StationConfig::parse(line);
    for (auto invalid : {"0","7","1.5","null"}) {
        rejects([&]{ StationConfig::parse(line.substr(0,line.size()-2)+invalid+"}"); });
    }
    int calls = 0;
    auto init = [&]{ ++calls; return 0; };
    rejects([&]{ ApplyStationSettings(cfg,true,init,true); });
    assert(calls == 0);
    rejects([&]{ InitializeVerified(cfg,[]{return -1;},[&]{ ++calls; return cfg; }); });
    assert(calls == 0);
    StationConfig readback{"01","voice","SINCGARS","domestic","late",0,16000,5,1};
    const auto result = InitializeVerified(cfg,init,[&]{ assert(calls==1); return readback; });
    const auto reply = result.ack(42,"recv");
    assert(JsonGetString(reply,"networkId")=="01" && JsonGetInt(reply,"revision")==9);
    for (auto key : {&StationConfig::mode,&StationConfig::networkId,&StationConfig::waveform,
                     &StationConfig::joinMode,&StationConfig::radioVersion}) {
        auto bad = readback;
        bad.*key = "x";
        rejects([&]{ InitializeVerified(cfg,init,[&]{return bad;}); });
    }
    for (auto key : {&StationConfig::rateBps,&StationConfig::channel,&StationConfig::fskDeviationKhz}) {
        auto bad = readback;
        ++(bad.*key);
        rejects([&]{ InitializeVerified(cfg,init,[&]{return bad;}); });
    }
    std::cout << reply << std::endl;
}

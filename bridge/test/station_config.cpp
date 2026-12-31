#include "../StationProtocol.h"
#include <cassert>
#include <iostream>

// Test-only site implementation. Never linked into the two Windows programs.
static int writes = 0;
static int resultCode = 0;
static StationRadioConfig written{};
int ASIP::SaveConfig(StationRadioConfig *config, bool flag) {
    assert(config && flag);
    ++writes;
    written = *config;
    config->ChannelIndex = 7;
    return resultCode;
}

typedef void (*RejectFn)(void* context);
static void rejects(RejectFn fn, void* context) {
    try { fn(context); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("unexpected configuration success");
}

struct ParseRejectCtx {
    std::string line;
};
static void ParseConfigOnly(void* context) {
    StationConfig::parse(static_cast<ParseRejectCtx*>(context)->line);
}

struct ParseRadioRejectCtx {
    std::string line;
    StationConfig cfg;
};
static void ParseRadioConfigOnly(void* context) {
    ParseRadioRejectCtx* ctx = static_cast<ParseRadioRejectCtx*>(context);
    ParseRadioConfig(ctx->line, ctx->cfg);
}

struct VerifyRejectCtx {
    StationConfig expected;
    StationConfig actual;
};
static void VerifyOnly(void* context) {
    VerifyRejectCtx* ctx = static_cast<VerifyRejectCtx*>(context);
    ctx->expected.verify(ctx->actual);
}

int main() {
    const std::string line = R"({"networkId":"01","mode":"voice","waveform":"SINCGARS","radioVersion":"domestic","joinMode":"late","revision":9,"rateBps":16000,"fskDeviationKhz":5,"ChannelIndex":1,"Waveform":2,"Dataformat":1,"Rate":32,"Version":2,"FskWidth":1,"NetMode":1,"Netid":1,"channel":1})";
    const StationConfig cfg = StationConfig::parse(line);
    const char* invalids[] = {"-1", "8", "1.5", "null"};
    for (size_t i = 0; i < sizeof(invalids) / sizeof(invalids[0]); ++i) {
        ParseRejectCtx ctx{line.substr(0, line.size() - 2) + invalids[i] + "}"};
        rejects(ParseConfigOnly, &ctx);
    }
    const StationRadioConfig c = ParseRadioConfig(line, cfg);
    assert(ASIP_SAVE_CONFIG_OK == 1 && ASIP_INIT_OK == 0);
    assert(c.ChannelIndex == 1 && c.Netid == 1 && c.Dataformat == 1 && c.Rate == 32);
    const int codes[] = {1, 0, -1};
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); ++i) {
        resultCode = codes[i];
        StationRadioConfig local = c;
        int rc;
        {
            STATION_CONFIG_LOCK();
            rc = ASIP::SaveConfig(&local, 1);
        }
        assert(rc == resultCode);
        assert(written.ChannelIndex == 1 && written.Waveform == 2 && written.Dataformat == 1);
        assert(written.Rate == 32 && written.Version == 2 && written.FskWidth == 1);
        assert(written.NetMode == 1 && written.Netid == 1 && c.ChannelIndex == 1);
    }
    assert(writes == 3);
    const char* fields[] = {"Netid", "ChannelIndex", "Dataformat", "Rate", "Waveform", "Version", "NetMode", "FskWidth"};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        std::string bad = line;
        std::string key = std::string("\"") + fields[i] + "\":";
        size_t pos = bad.find(key) + key.size();
        bad.replace(pos, bad.find(',', pos) - pos, "1000");
        ParseRadioRejectCtx ctx{bad, cfg};
        rejects(ParseRadioConfigOnly, &ctx);
    }
    const std::string reply = cfg.ack(42, "recv");
    assert(JsonGetString(reply, "networkId") == "01" && JsonGetInt(reply, "revision") == 9);
    std::string StationConfig::* strKeys[] = {
        &StationConfig::mode, &StationConfig::networkId, &StationConfig::waveform,
        &StationConfig::joinMode, &StationConfig::radioVersion
    };
    for (size_t i = 0; i < sizeof(strKeys) / sizeof(strKeys[0]); ++i) {
        StationConfig bad = cfg;
        bad.*strKeys[i] = "x";
        VerifyRejectCtx ctx{cfg, bad};
        rejects(VerifyOnly, &ctx);
    }
    std::cout << reply << std::endl;
}

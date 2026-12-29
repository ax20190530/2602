#pragma once
#include <string>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <cstdint>
#include "StationJson.h"

struct StationConfig {
    std::string networkId, mode, waveform, radioVersion, joinMode;
    long long revision = 0, rateBps = -1, fskDeviationKhz = -1, channel = -1;

    static StationConfig parse(const std::string& line) {
        StationConfig cfg{
            JsonGetString(line,"networkId"), JsonGetString(line,"mode"),
            JsonGetString(line,"waveform"), JsonGetString(line,"radioVersion"),
            JsonGetString(line,"joinMode"), JsonGetInt(line,"revision",-1),
            JsonGetInt(line,"rateBps",-1), JsonGetInt(line,"fskDeviationKhz",-1),
            JsonGetInt(line,"channel",-1)
        };
        if (cfg.networkId.empty() || cfg.networkId.size()>16 ||
            cfg.networkId.find_first_not_of("0123456789") != std::string::npos ||
            (cfg.mode!="data" && cfg.mode!="voice") || cfg.revision<1 ||
            cfg.channel<1 || cfg.channel>6 || cfg.waveform.empty() ||
            cfg.radioVersion.empty() || cfg.joinMode.empty() ||
            cfg.rateBps<0 || cfg.rateBps>100000000 ||
            cfg.fskDeviationKhz<0 || cfg.fskDeviationKhz>100)
            throw std::runtime_error("invalid station settings");
        return cfg;
    }

    void verify(const StationConfig& actual) const {
        if (actual.networkId != networkId) throw std::runtime_error("ASIP networkId mismatch");
        if (actual.mode != mode) throw std::runtime_error("ASIP mode mismatch");
        if (actual.waveform != waveform) throw std::runtime_error("ASIP waveform mismatch");
        if (actual.rateBps != rateBps) throw std::runtime_error("ASIP rateBps mismatch");
        if (actual.radioVersion != radioVersion) throw std::runtime_error("ASIP radioVersion mismatch");
        if (actual.fskDeviationKhz != fskDeviationKhz) throw std::runtime_error("ASIP fskDeviationKhz mismatch");
        if (actual.joinMode != joinMode) throw std::runtime_error("ASIP joinMode mismatch");
        if (actual.channel != channel) throw std::runtime_error("ASIP channel mismatch");
    }

    std::string ack(long long id, const char* role) const {
        std::ostringstream out;
        out << "{\"type\":\"configured\",\"ok\":true,\"id\":" << id
            << ",\"role\":\"" << role << "\",\"revision\":" << revision
            << ",\"networkId\":\"" << networkId << "\",\"mode\":\"" << mode
            << "\",\"waveform\":\"" << JsonEscape(waveform)
            << "\",\"radioVersion\":\"" << JsonEscape(radioVersion)
            << "\",\"joinMode\":\"" << JsonEscape(joinMode)
            << "\",\"rateBps\":" << rateBps << ",\"fskDeviationKhz\":" << fskDeviationKhz
            << ",\"channel\":" << channel << "}";
        return out.str();
    }
};

#include "StationHardware.h"

#ifdef _WIN32
#include <windows.h>
// Serialize config.dat access by both bridge processes on the same desktop.
class StationConfigLock {
    HANDLE handle;
public:
    StationConfigLock() : handle(CreateMutexW(nullptr, FALSE, L"Local\\SINCGARS_ASIP_config_dat")) {
        if (!handle) throw std::runtime_error("ASIP config mutex unavailable");
        DWORD result = WaitForSingleObject(handle, 2000);
        if (result != WAIT_OBJECT_0) {
            if (result == WAIT_ABANDONED) ReleaseMutex(handle);
            CloseHandle(handle);
            throw std::runtime_error("ASIP config lock timeout or abandoned");
        }
    }
    StationConfigLock(const StationConfigLock&) = delete;
    ~StationConfigLock() { ReleaseMutex(handle); CloseHandle(handle); }
};
#endif

template<class Init, class Read>
StationConfig InitializeVerified(const StationConfig& expected, Init init, Read read) {
    int result = init();
    if (result != 0) throw std::runtime_error("ASIP init failed: " + std::to_string(result));
    StationConfig actual = read();
    expected.verify(actual);
    actual.revision = expected.revision; // request metadata, never an SDK parameter
    return actual;
}

template<class Init>
StationConfig ApplyStationSettings(const StationConfig& cfg, bool tx, Init init, bool write) {
#ifdef _WIN32
    StationConfigLock lock;
#endif
    if (write) WriteStationSettings(cfg, tx);
    return InitializeVerified(cfg, init, [tx] { return ReadStationSettings(tx); });
}


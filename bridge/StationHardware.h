#ifndef SINCGARS_STATION_HARDWARE_H
#define SINCGARS_STATION_HARDWARE_H
#include "config.h"
#include "DataTran.h"
#include "StationConfigWrite.h"

/* Site contract: SaveConfig returns 1 on success; InitTx/InitRx return 0 on success, -1 on failure. */
enum { ASIP_SAVE_CONFIG_OK = 1, ASIP_INIT_OK = 0 };

inline int ConfigField(const std::string& line, const char* field, int low, int high) {
    const long long n = JsonGetInt(line, field, -1);
    if (n < low || n > high) throw std::runtime_error(std::string("invalid ") + field);
    return static_cast<int>(n);
}

// Validate before narrowing. Never pass JSON or struct bytes to ParseMessage.
inline StationRadioConfig ParseRadioConfig(const std::string& line, const StationConfig& requested) {
    StationRadioConfig cfg{};
    cfg.ChannelIndex = static_cast<uint8_t>(ConfigField(line, "ChannelIndex", 0, 7));
    cfg.Waveform = static_cast<uint8_t>(ConfigField(line, "Waveform", 1, 8));
    cfg.Dataformat = static_cast<uint8_t>(ConfigField(line, "Dataformat", 1, 0x10));
    cfg.Rate = static_cast<uint8_t>(ConfigField(line, "Rate", 1, 0x20));
    cfg.Version = static_cast<uint8_t>(ConfigField(line, "Version", 1, 2));
    cfg.FskWidth = static_cast<uint8_t>(ConfigField(line, "FskWidth", 1, 2));
    cfg.NetMode = static_cast<uint8_t>(ConfigField(line, "NetMode", 1, 2));
    cfg.Netid = static_cast<uint16_t>(ConfigField(line, "Netid", 0, 999));
    if (cfg.Rate & (cfg.Rate - 1)) throw std::runtime_error("invalid Rate");
    if (cfg.Netid != std::stoi(requested.networkId) || cfg.ChannelIndex != requested.channel ||
        cfg.Dataformat != (requested.mode == "voice" ? 0x01 : 0x10))
        throw std::runtime_error("inconsistent Netid, ChannelIndex or Dataformat");
    return cfg;
}

#endif

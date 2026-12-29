#pragma once

// Project-side contract v1. The site codec must supply the vendor frame
// layout, SDK success predicates and an independent active-state decoder.
// Never pass project JSON or the memory layout of StationConfig to ParseMessage.
#ifdef SINCGARS_ASIP_SITE_CODEC
#include "AsipSiteCodec.h"
inline void WriteStationSettings(const StationConfig& cfg, bool tx) {
    auto frames = AsipSiteCodec::encode(cfg, tx);
    if (frames.empty()) throw std::runtime_error("ASIP empty configuration");
    for (const auto& frame : frames)
        if (frame.empty() || !AsipSiteCodec::valid(frame))
            throw std::runtime_error("ASIP invalid configuration frame");
    for (auto& frame : frames) {
        const int rc = ASIP::ParseMessage(frame.data());
        if (!AsipSiteCodec::writeSucceeded(rc))
            throw std::runtime_error("ASIP ParseMessage failed: " + std::to_string(rc));
    }
}
inline StationConfig ReadStationSettings(bool tx) {
    using namespace ASIP;
    UserSetConfig current{};
    const int rc = ASIP::ConfCurrParam(current);
    if (!AsipSiteCodec::readSucceeded(rc))
        throw std::runtime_error("ASIP ConfCurrParam failed: " + std::to_string(rc));
    return AsipSiteCodec::decodeActive(current, tx);
}
#else
inline void WriteStationSettings(const StationConfig&, bool) {
    throw std::runtime_error("ASIP configuration codec unavailable");
}
inline StationConfig ReadStationSettings(bool) {
    throw std::runtime_error("ASIP readback codec unavailable");
}
#endif

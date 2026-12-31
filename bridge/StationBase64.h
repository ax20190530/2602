#ifndef SINCGARS_STATION_BASE64_H
#define SINCGARS_STATION_BASE64_H
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include "config.h"
#include "DataTran.h"
static const std::string& Base64Chars()
{
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return chars;
}

static std::string Base64Encode(const uint8_t* data, size_t length)
{
    std::string out;
    out.reserve(((length + 2) / 3) * 4);
    const std::string& chars = Base64Chars();
    size_t i = 0;
    while (i + 2 < length)
    {
        const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8) |
                           static_cast<uint32_t>(data[i + 2]);
        out.push_back(chars[(v >> 18) & 0x3F]);
        out.push_back(chars[(v >> 12) & 0x3F]);
        out.push_back(chars[(v >> 6) & 0x3F]);
        out.push_back(chars[v & 0x3F]);
        i += 3;
    }
    if (i < length)
    {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < length) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(chars[(v >> 18) & 0x3F]);
        out.push_back(chars[(v >> 12) & 0x3F]);
        out.push_back(i + 1 < length ? chars[(v >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

static std::vector<uint8_t> Base64Decode(const std::string& text)
{
    static int table[256];
    static bool initialized = false;
    if (!initialized)
    {
        std::fill(table, table + 256, -1);
        const std::string& chars = Base64Chars();
        for (size_t i = 0; i < chars.size(); ++i)
        {
            table[static_cast<unsigned char>(chars[i])] = static_cast<int>(i);
        }
        initialized = true;
    }
    std::vector<uint8_t> out;
    out.reserve((text.size() / 4) * 3);
    uint32_t value = 0;
    int bits = 0;
    for (unsigned char c : text)
    {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ') continue;
        const int decoded = table[c];
        if (decoded < 0) throw std::runtime_error("invalid base64 character");
        value = (value << 6) | decoded;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((value >> bits) & 0xFF));
        }
    }
    return out;
}

#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <exception>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include<array>
#include <fstream>
#include <sstream>
#include <optional>
#include <cctype>
#include "DataTran.h"
#include "Config.h"
#include <cctype>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#pragma comment(lib, "Ws2_32.lib")

#include <cmath>
#include <filesystem>
#include <sstream>

using namespace ASIP;
#include "RadioLog.h"
#include <iostream>
#include <algorithm>

#define printf RadioLog::Printf
#define fprintf RadioLog::Fprintf

// ============================================================
// 桥接能力：常量与通用工具（嵌入自 radio_bridge.cpp）
// ============================================================

static constexpr size_t BRIDGE_VOICE_SEGMENT_BYTES = 1600;   // 100ms @ 8k/16bit
static constexpr size_t BRIDGE_VOICE_PACKET_HEADER_BYTES = 6;
static constexpr int BRIDGE_ALAW_FRAME_BYTES = 160;          // 20ms @ 8k/8bit

static constexpr uint8_t BRIDGE_END_DATA[20] =
{
    0x55, 0xAA, 0x55, 0xAA, 0xAA,
    0x55, 0xAA, 0x55, 0x55, 0xAA,
    0x55, 0xAA, 0xAA, 0x55, 0xAA,
    0x55, 0x55, 0xAA, 0x55, 0xAA
};

template <typename T>
static T MinValue(T a, T b)
{
    return a < b ? a : b;
}

template <typename T>
static T MaxValue(T a, T b)
{
    return a > b ? a : b;
}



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

static uint8_t AlawEncodeSample(int16_t pcm)
{
    const int value = static_cast<int>(pcm);
    const int sign = value < 0 ? 0x80 : 0;
    const int mag = MinValue(32767, std::abs(value));
    int exponent;
    int mantissa;
    if (mag < 0x100)
    {
        exponent = 0;
        mantissa = MinValue(15, MaxValue(0, (mag - 8 + 8) / 16));
    }
    else
    {
        exponent = 1;
        while (exponent < 7 && mag >= (0x108 << exponent))
        {
            exponent += 1;
        }
        const int scaled = exponent == 1
            ? mag
            : (mag + (1 << (exponent - 2))) >> (exponent - 1);
        mantissa = MinValue(15, MaxValue(0, (scaled - 264 + 8) / 16));
    }
    return static_cast<uint8_t>(((sign | (exponent << 4) | mantissa) ^ 0x55) & 0xFF);
}

static int16_t AlawDecodeSample(uint8_t alaw)
{
    const int value = (alaw ^ 0x55) & 0xFF;
    const int sign = value & 0x80;
    const int exponent = (value >> 4) & 0x07;
    int sample = ((value & 0x0F) << 4) + 8;
    if (exponent != 0) sample = (sample + 0x100) << (exponent - 1);
    return static_cast<int16_t>(sign != 0 ? -sample : sample);
}

static int16_t MulawDecodeSample(uint8_t mulaw)
{
    const int value = (~mulaw) & 0xFF;
    const int sign = value & 0x80;
    const int exponent = (value >> 4) & 0x07;
    int sample = ((value & 0x0F) << 3) + 0x84;
    sample <<= exponent;
    sample -= 0x84;
    return static_cast<int16_t>(sign != 0 ? -sample : sample);
}

static std::string ToAsciiPreview(const uint8_t* data, size_t length)
{
    std::string out;
    out.reserve(length);
    for (size_t i = 0; i < length; ++i)
    {
        out.push_back((data[i] >= 0x20 && data[i] <= 0x7E)
                          ? static_cast<char>(data[i]) : '.');
    }
    return out;
}

static std::string SanitizeFileName(const std::string& raw)
{
    std::string name = raw;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    std::string clean;
    for (char c : name)
    {
        const unsigned char value = static_cast<unsigned char>(c);
        if (value < 0x20 || c == '<' || c == '>' || c == ':' || c == '"' ||
            c == '/' || c == '\\' || c == '|' || c == '?' || c == '*')
        {
            clean.push_back('_');
        }
        else
        {
            clean.push_back(c);
        }
    }
    if (clean.empty() || clean == "." || clean == "..") clean = "voice_download.wav";
    return clean;
}

static std::string Trim(const std::string& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' ||
                           text[begin] == '\r' || text[begin] == '\n'))
    {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                           text[end - 1] == '\r' || text[end - 1] == '\n'))
    {
        --end;
    }
    return text.substr(begin, end - begin);
}

static uint16_t ReadU16LE(const uint8_t* data)
{
    return static_cast<uint16_t>(data[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8);
}

static uint32_t ReadU32LE(const uint8_t* data)
{
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

static void AppendU16LE(std::string& out, uint16_t value)
{
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
}

static void AppendU32LE(std::string& out, uint32_t value)
{
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
    out.push_back(static_cast<char>((value >> 16) & 0xFF));
    out.push_back(static_cast<char>((value >> 24) & 0xFF));
}

struct ConvertedWav
{
    std::string bytes;
    int sampleRate = 0;
    int channels = 0;
    int durationMs = 0;
    int sourceFormat = 0;
    int sourceBits = 0;
};

static bool ConvertWavToPcm16(const std::string& raw, ConvertedWav& result,
                              std::string& error)
{
    if (raw.size() < 12 || raw.compare(0, 4, "RIFF") != 0 ||
        raw.compare(8, 4, "WAVE") != 0)
    {
        error = "不是有效的 RIFF/WAVE 文件";
        return false;
    }

    bool haveFormat = false;
    bool haveData = false;
    uint16_t audioFormat = 0;
    uint16_t channels = 0;
    uint16_t blockAlign = 0;
    uint16_t bitsPerSample = 0;
    uint32_t sampleRate = 0;
    size_t dataOffset = 0;
    size_t dataSize = 0;

    size_t offset = 12;
    while (offset + 8 <= raw.size())
    {
        const uint32_t chunkSize = ReadU32LE(
            reinterpret_cast<const uint8_t*>(raw.data() + offset + 4));
        const size_t payloadOffset = offset + 8;
        const size_t available = raw.size() - payloadOffset;
        const size_t effectiveSize = MinValue<size_t>(chunkSize, available);

        if (raw.compare(offset, 4, "fmt ") == 0)
        {
            if (effectiveSize < 16)
            {
                error = "fmt 块长度不足";
                return false;
            }
            const uint8_t* fmt = reinterpret_cast<const uint8_t*>(raw.data() + payloadOffset);
            audioFormat = ReadU16LE(fmt);
            channels = ReadU16LE(fmt + 2);
            sampleRate = ReadU32LE(fmt + 4);
            blockAlign = ReadU16LE(fmt + 12);
            bitsPerSample = ReadU16LE(fmt + 14);
            if (audioFormat == 0xFFFE && effectiveSize >= 40)
            {
                audioFormat = ReadU16LE(fmt + 24);
            }
            haveFormat = true;
        }
        else if (raw.compare(offset, 4, "data") == 0)
        {
            dataOffset = payloadOffset;
            dataSize = effectiveSize;
            haveData = true;
        }

        const size_t chunkTotal = 8 + static_cast<size_t>(chunkSize) + (chunkSize & 1u);
        if (chunkTotal > raw.size() - offset) break;
        offset += chunkTotal;
    }

    if (!haveFormat || !haveData)
    {
        error = "WAV 缺少 fmt 或 data 块";
        return false;
    }
    if (channels == 0 || channels > 8 || sampleRate == 0)
    {
        error = "WAV 声道数或采样率非法";
        return false;
    }
    (void)blockAlign;

    const uint8_t* data = reinterpret_cast<const uint8_t*>(raw.data() + dataOffset);
    std::string pcm16;
    auto appendSample = [&pcm16](int16_t sample) {
        AppendU16LE(pcm16, static_cast<uint16_t>(sample));
    };

    if (audioFormat == 1 && bitsPerSample == 16)
    {
        const size_t frameBytes = static_cast<size_t>(channels) * 2;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.assign(reinterpret_cast<const char*>(data), usable);
    }
    else if (audioFormat == 1 && bitsPerSample == 8)
    {
        const size_t usable = dataSize - (dataSize % channels);
        pcm16.reserve(usable * 2);
        for (size_t i = 0; i < usable; ++i)
        {
            appendSample(static_cast<int16_t>((static_cast<int>(data[i]) - 128) * 256));
        }
    }
    else if (audioFormat == 1 && bitsPerSample == 24)
    {
        const size_t frameBytes = static_cast<size_t>(channels) * 3;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 3) * 2);
        for (size_t i = 0; i + 2 < usable; i += 3)
        {
            int32_t value = static_cast<int32_t>(data[i]) |
                            (static_cast<int32_t>(data[i + 1]) << 8) |
                            (static_cast<int32_t>(data[i + 2]) << 16);
            if ((value & 0x800000) != 0) value |= ~0xFFFFFF;
            appendSample(static_cast<int16_t>(value >> 8));
        }
    }
    else if (audioFormat == 1 && bitsPerSample == 32)
    {
        const size_t frameBytes = static_cast<size_t>(channels) * 4;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 4) * 2);
        for (size_t i = 0; i + 3 < usable; i += 4)
        {
            const int32_t value = static_cast<int32_t>(ReadU32LE(data + i));
            appendSample(static_cast<int16_t>(value >> 16));
        }
    }
    else if (audioFormat == 3 && bitsPerSample == 32)
    {
        const size_t frameBytes = static_cast<size_t>(channels) * 4;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 4) * 2);
        for (size_t i = 0; i + 3 < usable; i += 4)
        {
            float sample = 0.0f;
            std::memcpy(&sample, data + i, 4);
            if (!std::isfinite(sample)) sample = 0.0f;
            sample = MaxValue(-1.0f, MinValue(1.0f, sample));
            appendSample(static_cast<int16_t>(sample * 32767.0f));
        }
    }
    else if (audioFormat == 6 || audioFormat == 7)
    {
        const size_t usable = dataSize - (dataSize % channels);
        pcm16.reserve(usable * 2);
        for (size_t i = 0; i < usable; ++i)
        {
            appendSample(audioFormat == 6 ? AlawDecodeSample(data[i])
                                          : MulawDecodeSample(data[i]));
        }
    }
    else
    {
        error = "暂不支持的 WAV 编码：format=" + std::to_string(audioFormat) +
                " bits=" + std::to_string(bitsPerSample);
        return false;
    }

    if (pcm16.empty())
    {
        error = "WAV 没有可转换的音频数据";
        return false;
    }
    if (pcm16.size() > 0xFFFFFFFFu - 36)
    {
        error = "音频数据过大，无法包装为 WAV";
        return false;
    }

    const size_t sampleFrames = pcm16.size() / (static_cast<size_t>(channels) * 2);
    result.bytes.clear();
    result.bytes.reserve(44 + pcm16.size());
    result.bytes.append("RIFF", 4);
    AppendU32LE(result.bytes, static_cast<uint32_t>(36 + pcm16.size()));
    result.bytes.append("WAVE", 4);
    result.bytes.append("fmt ", 4);
    AppendU32LE(result.bytes, 16);
    AppendU16LE(result.bytes, 1);
    AppendU16LE(result.bytes, channels);
    AppendU32LE(result.bytes, sampleRate);
    AppendU32LE(result.bytes, sampleRate * static_cast<uint32_t>(channels) * 2u);
    AppendU16LE(result.bytes, static_cast<uint16_t>(channels * 2));
    AppendU16LE(result.bytes, 16);
    result.bytes.append("data", 4);
    AppendU32LE(result.bytes, static_cast<uint32_t>(pcm16.size()));
    result.bytes.append(pcm16);

    result.sampleRate = static_cast<int>(sampleRate);
    result.channels = static_cast<int>(channels);
    result.durationMs = static_cast<int>((sampleFrames * 1000ULL) / sampleRate);
    result.sourceFormat = audioFormat;
    result.sourceBits = bitsPerSample;
    return true;
}

static std::string JsonGetString(const std::string& line, const std::string& key)
{
    const std::string pattern = "\"" + key + "\"";
    size_t pos = line.find(pattern);
    if (pos == std::string::npos) return "";
    pos = line.find(':', pos + pattern.size());
    if (pos == std::string::npos) return "";
    ++pos;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size() || line[pos] != '"') return "";
    ++pos;
    std::string result;
    while (pos < line.size())
    {
        char c = line[pos++];
        if (c == '\\' && pos < line.size())
        {
            char next = line[pos++];
            switch (next)
            {
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                case '"': result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                default: result.push_back(next); break;
            }
            continue;
        }
        if (c == '"') break;
        result.push_back(c);
    }
    return result;
}

static long long JsonGetInt(const std::string& line, const std::string& key, long long fallback = 0)
{
    const std::string pattern = "\"" + key + "\"";
    size_t pos = line.find(pattern);
    if (pos == std::string::npos) return fallback;
    pos = line.find(':', pos + pattern.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size()) return fallback;
    try
    {
        return std::stoll(line.substr(pos));
    }
    catch (...)
    {
        return fallback;
    }
}

static std::string JsonEscape(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text)
    {
        switch (c)
        {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

void SecNsecToTodStr(uint32_t nTimeSec, uint32_t nTimeNSec, char *buf)
{
    //buf指向大小为16的char数组
    //功能：把输入的秒、纳秒数据转换成TOD时间字符串输出
    unsigned short Day, Hour, Minute, Second;
    unsigned long Microsecond;
    unsigned long ReaminSec = nTimeSec;

    Day = ReaminSec / 86400;
    ReaminSec -= Day * 86400;

    Hour = ReaminSec / 3600;
    ReaminSec -= Hour * 3600;

    Minute = ReaminSec / 60;
    ReaminSec -= Minute * 60;

    Second = ReaminSec;

    if (nTimeNSec <= 999999999) Microsecond = nTimeNSec / 1000000;
    else printf("纳秒值输出错误，超出阈值");

    snprintf(buf, 16, "%02u:%2u:%02u.%03lu", Hour, Minute, Second, Microsecond);
}


// ============================================================
// 配置
// ============================================================

static constexpr const char* DEFAULT_FPGA_IP = "127.0.0.1";
static constexpr uint16_t DEFAULT_FPGA_PORT = 5002;

static constexpr int TX_FRAME_SIZE = 40;
static constexpr int TX_DATA_SIZE = 18;
static constexpr int TX_UPDATE_DATA_SIZE = 40;
static constexpr int TX_UPDATE_INTERVAL_MS = 5;
static constexpr int TX_UPDATE_COUNT = 40;
static constexpr int TX_END_INTERVAL_MS = 9;
static constexpr size_t TX_INITIAL_BURST_FRAMES = 32;
static constexpr int TX_FRAME_INTERVAL_MS = 6;

// 音频文件结束标识（放入 FH 帧的 18 字节数据区）。
static constexpr uint8_t VOICE_END_MARKER[18] =
{
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55,
    0x55, 0xAA, 0xAA, 0x55, 0x55, 0xAA,
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55
};
// 发送方向帧头：计算机 -> 发送 FPGA
static constexpr uint8_t FPGA_TX_HEADER[4] =
{
    0x7F, 0x7F, 0x7E, 0x7E
};

// 发送方向帧类型
static constexpr uint16_t TX_TIME_SET = 0x0005;
static constexpr uint16_t TX_DATA = 0x0002;
static constexpr uint16_t TX_END = 0x0003;

// 当前 Python 程序中使用的频率参考值。
// 频率字 = 频率 Hz / 200000000 * 2^32
static constexpr uint64_t FREQUENCY_REFERENCE_HZ = 200000000ULL;

// ============================================================
// 工具函数
// ============================================================

static void WriteU16BE(uint8_t* data, uint16_t value)
{
    data[0] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[1] = static_cast<uint8_t>(value & 0xFF);
}

static void WriteU32BE(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>((value >> 24) & 0xFF);
    data[1] = static_cast<uint8_t>((value >> 16) & 0xFF);
    data[2] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[3] = static_cast<uint8_t>(value & 0xFF);
}

static std::string HexDump(
    const uint8_t* data,
    size_t length)
{
    static constexpr char HEX[] = "0123456789ABCDEF";

    std::string result;
    result.reserve(length * 3);

    for (size_t i = 0; i < length; ++i)
    {
        if (i != 0)
        {
            result.push_back(' ');
        }

        result.push_back(HEX[(data[i] >> 4) & 0x0F]);
        result.push_back(HEX[data[i] & 0x0F]);
    }

    return result;
}

// ============================================================
// 时间处理
// ============================================================

using TimePoint = std::chrono::system_clock::time_point;

static TimePoint CurrentUtc()
{
    return std::chrono::system_clock::now();
}

static std::tm ToUtcTm(TimePoint value)
{
    const std::time_t seconds =
        std::chrono::system_clock::to_time_t(value);

    std::tm result{};
    gmtime_s(&result, &seconds);
    return result;
}

static void EncodeTime(
    uint8_t* output,
    TimePoint value)
{
    // 协议时间字段的微秒精度为：
    // bit 19:10 = 毫秒
    // bit 9:0  = 秒内微秒的低三位
    const auto duration =
        std::chrono::duration_cast<
        std::chrono::microseconds
        >(value.time_since_epoch());

    const auto remainder =
        duration % std::chrono::seconds(1);

    const int totalMicroseconds =
        static_cast<int>(remainder.count());

    const int millisecond =
        totalMicroseconds / 1000;

    const int microsecond =
        totalMicroseconds % 1000;

    const std::tm utc = ToUtcTm(value);

    const int yearFrom2000 =
        utc.tm_year + 1900 - 2000;

    if (
        yearFrom2000 < 0 ||
        yearFrom2000 > 63 ||
        utc.tm_mon + 1 < 1 ||
        utc.tm_mon + 1 > 12 ||
        utc.tm_mday < 1 ||
        utc.tm_mday > 31
        )
    {
        throw std::runtime_error(
            "UTC time is outside FPGA protocol range");
    }

    const uint32_t calendar =
        (static_cast<uint32_t>(yearFrom2000) << 26) |
        (static_cast<uint32_t>(utc.tm_mon + 1) << 22) |
        (static_cast<uint32_t>(utc.tm_mday) << 17) |
        (static_cast<uint32_t>(utc.tm_hour) << 12) |
        (static_cast<uint32_t>(utc.tm_min) << 6) |
        static_cast<uint32_t>(utc.tm_sec);

    const uint32_t subsecond =
        (static_cast<uint32_t>(millisecond) << 10) |
        static_cast<uint32_t>(microsecond);

    WriteU32BE(output, calendar);
    WriteU32BE(output + 4, subsecond);
}

static std::string FormatTime(TimePoint value)
{
    const auto duration =
        std::chrono::duration_cast<std::chrono::microseconds>(
            value.time_since_epoch());

    const auto seconds =
        std::chrono::duration_cast<std::chrono::seconds>(
            duration);

    const int64_t microseconds =
        (duration - seconds).count();

    const std::time_t timeValue =
        static_cast<std::time_t>(seconds.count());

    std::tm utc{};
    gmtime_s(&utc, &timeValue);

    char buffer[64]{};

    sprintf_s(
        buffer,
        sizeof(buffer),
        "%04d-%02d-%02d %02d:%02d:%02d.%06lld",
        utc.tm_year + 1900,
        utc.tm_mon + 1,
        utc.tm_mday,
        utc.tm_hour,
        utc.tm_min,
        utc.tm_sec,
        static_cast<long long>(microseconds));

    return std::string(buffer);
}
static TimePoint CurrentMonthStartUtc()
{
    const std::tm utc = ToUtcTm(CurrentUtc());

    std::tm monthStart{};
    monthStart.tm_year = utc.tm_year;
    monthStart.tm_mon = utc.tm_mon;
    monthStart.tm_mday = 1;
    monthStart.tm_hour = 0;
    monthStart.tm_min = 0;
    monthStart.tm_sec = 0;
    monthStart.tm_isdst = 0;

    const __time64_t seconds = _mkgmtime64(&monthStart);

    if (seconds == -1)
    {
        throw std::runtime_error(
            "failed to construct month start UTC time");
    }

    return std::chrono::system_clock::from_time_t(
        static_cast<std::time_t>(seconds));
}

static TimePoint FhTimeToDateTime(const FHData& fh)
{
    const TimePoint monthStart =
        CurrentMonthStartUtc();

    // FHData 的 nTimeSec/nTimeNSec 是从当月起点开始的
    // 秒和纳秒偏移。
    // 使用 duration_cast 显式转换，避免不同 duration
    // 类型之间的 time_point 隐式转换错误。
    const auto seconds =
        std::chrono::seconds(
            static_cast<int64_t>(fh.nTimeSec));

    const auto nanoseconds =
        std::chrono::nanoseconds(
            static_cast<int64_t>(fh.nTimeNSec));

    const auto offset =
        std::chrono::duration_cast<
        std::chrono::system_clock::duration
        >(seconds + nanoseconds);

    return monthStart-std::chrono::hours(24) + offset;
}
// ============================================================
// TCP 客户端
// ============================================================

class TcpClient
{
public:
    TcpClient(
        std::string ip,
        uint16_t port)
        : m_ip(std::move(ip)),
        m_port(port),
        m_socket(INVALID_SOCKET)
    {
    }

    ~TcpClient()
    {
        Close();
    }

    void Connect()
    {
        if (m_socket != INVALID_SOCKET)
        {
            return;
        }

        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        addrinfo* addresses = nullptr;
        const std::string port = std::to_string(m_port);

        const int result =
            getaddrinfo(
                m_ip.c_str(),
                port.c_str(),
                &hints,
                &addresses);

        if (result != 0)
        {
            throw std::runtime_error(
                "getaddrinfo failed: " +
                std::to_string(result));
        }

        SOCKET connectedSocket = INVALID_SOCKET;

        for (
            addrinfo* address = addresses;
            address != nullptr;
            address = address->ai_next
            )
        {
            connectedSocket =
                socket(
                    address->ai_family,
                    address->ai_socktype,
                    address->ai_protocol);

            if (connectedSocket == INVALID_SOCKET)
            {
                continue;
            }

            const int connectResult =
                connect(
                    connectedSocket,
                    address->ai_addr,
                    static_cast<int>(address->ai_addrlen));

            if (connectResult == 0)
            {
                break;
            }

            closesocket(connectedSocket);
            connectedSocket = INVALID_SOCKET;
        }

        freeaddrinfo(addresses);

        if (connectedSocket == INVALID_SOCKET)
        {
            throw std::runtime_error(
                "failed to connect FPGA at " +
                m_ip + ":" +
                std::to_string(m_port));
        }

        m_socket = connectedSocket;

        printf(
            "TCP connected to FPGA %s:%u\n",
            m_ip.c_str(),
            static_cast<unsigned int>(m_port));
    }

    bool IsConnected() const
    {
        return m_socket != INVALID_SOCKET;
    }

    void SendAll(
        const uint8_t* data,
        size_t length)
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_socket == INVALID_SOCKET)
        {
            throw std::runtime_error(
                "TCP socket is not connected");
        }

        size_t sent = 0;

        while (sent < length)
        {
            const int ret =
                send(
                    m_socket,
                    reinterpret_cast<const char*>(data + sent),
                    static_cast<int>(length - sent),
                    0);

            if (ret == SOCKET_ERROR)
            {
                throw std::runtime_error(
                    "TCP send failed, error=" +
                    std::to_string(WSAGetLastError()));
            }

            if (ret == 0)
            {
                throw std::runtime_error(
                    "TCP send returned zero");
            }

            sent += static_cast<size_t>(ret);
        }
    }

    void Close()
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_socket == INVALID_SOCKET)
        {
            return;
        }

        shutdown(m_socket, SD_BOTH);
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
    }

private:
    std::string m_ip;
    uint16_t m_port;
    SOCKET m_socket;
    std::mutex m_mutex;
};

//=============================================================


// ============================================================
// FPGA 发送协议
// ============================================================

class FpgaProtocol
{
public:
    static uint32_t FrequencyKHzToWord(
        uint32_t frequencyKHz)
    {
        const uint64_t frequencyHz = static_cast<uint64_t>(frequencyKHz) * 1000ULL;

        const uint64_t word = frequencyHz * (1ULL << 32) / FREQUENCY_REFERENCE_HZ;

        return static_cast<uint32_t>(word & 0xFFFFFFFFULL);
    }

    static std::array<uint8_t, TX_FRAME_SIZE>
        BuildTimeSetFrame(
            uint16_t sequence,
            TimePoint time,
            uint32_t setMode = 1)
    {
        std::array<uint8_t, TX_FRAME_SIZE> frame{};

        std::memcpy(
            frame.data(),
            FPGA_TX_HEADER,
            sizeof(FPGA_TX_HEADER));

        WriteU16BE(
            frame.data() + 4,
            TX_TIME_SET);

        WriteU16BE(
            frame.data() + 6,
            sequence);

        EncodeTime(
            frame.data() + 8,
            time);

        // 1：人工设置，优先级最高。
        // 2：系统设置，优先级低于 GPS。
        WriteU32BE(
            frame.data() + 16,
            setMode);

        return frame;
    }

    static std::array<uint8_t, TX_FRAME_SIZE>
        BuildDataFrame(
            const FHData& fh,
            uint32_t frequencyKHz)
    {
        std::array<uint8_t, TX_FRAME_SIZE> frame{};

        std::memcpy(
            frame.data(),
            FPGA_TX_HEADER,
            sizeof(FPGA_TX_HEADER));

        WriteU16BE(
            frame.data() + 4,
            TX_DATA);

        WriteU16BE(
            frame.data() + 6,
            static_cast<uint16_t>(
                fh.iFrameNo & 0xFFFFU));

        const TimePoint frameTime =
            FhTimeToDateTime(fh);

        EncodeTime(
            frame.data() + 8,
            frameTime);

        const uint32_t frequencyWord =
            FrequencyKHzToWord(frequencyKHz);

        WriteU32BE(
            frame.data() + 16,
            frequencyWord);

        std::memcpy(
            frame.data() + 20,
            fh.nSData,
            TX_DATA_SIZE);

        return frame;
    }

    static std::array<uint8_t, TX_FRAME_SIZE>
        BuildEndFrame(
            uint16_t sequence,
            TimePoint endTime,
            uint32_t frequencyWord)
    {
        static constexpr uint8_t END_DATA[20] =
        {
            0x55, 0xAA, 0x55, 0xAA, 0xAA,
            0x55, 0xAA, 0x55, 0x55, 0xAA,
            0x55, 0xAA, 0xAA, 0x55, 0xAA,
            0x55, 0x55, 0xAA, 0x55, 0xAA
        };

        std::array<uint8_t, TX_FRAME_SIZE> frame{};

        std::memcpy(
            frame.data(),
            FPGA_TX_HEADER,
            sizeof(FPGA_TX_HEADER));

        WriteU16BE(
            frame.data() + 4,
            TX_END);

        WriteU16BE(
            frame.data() + 6,
            sequence);

        EncodeTime(
            frame.data() + 8,
            endTime);

        /*
         * 结束帧频率字必须与最后一帧业务帧完全一致。
         */
        WriteU32BE(
            frame.data() + 16,
            frequencyWord);

        std::memcpy(
            frame.data() + 20,
            END_DATA,
            sizeof(END_DATA));

        return frame;
    }
};



// ============================================================
// 测试数据
// ============================================================

static std::vector<uint8_t> MakeTestData(
    size_t length,
    unsigned int seed = 0)
{
    // 这里使用 C/C++ rand()，与 Radio.cpp 中：
    //
    //     srand(0);
    //     sData[i] = rand() & 0xFF;
    //
    // 的调用方式一致。
    std::vector<uint8_t> result(length);

    std::srand(seed);

    for (size_t i = 0; i < length; ++i)
    {
        result[i] = static_cast<uint8_t>(
            std::rand() & 0xFF);
    }

    return result;
}


struct HopFrequency
{
    size_t ordinal;
    size_t absoluteSlot;
    uint32_t frequencyKHz;
};

class HopSet
{
public:
    HopSet()
        : m_indexBase(0)
    {
    }

    void LoadFromConfig(const std::string& configPath)
    {
        const std::vector<uint8_t> bitmap =
            LoadBitmapFromConfig(configPath);

        BuildFrequencyTable(bitmap);
    }

    uint32_t ResolveFrequencyKHz(
        uint32_t frequencyIndex) const
    {
        if (m_points.empty())
        {
            throw std::runtime_error(
                "hopset has not been initialized");
        }

        const int64_t ordinal =
            static_cast<int64_t>(frequencyIndex) -
            static_cast<int64_t>(m_indexBase);

        if (
            ordinal < 0 ||
            static_cast<size_t>(ordinal) >= m_points.size()
            )
        {
            throw std::runtime_error(
                "cannot map frequency index 0x" +
                ToHex(frequencyIndex) +
                "; enabled hop count=" +
                std::to_string(m_points.size()));
        }

        return m_points[
            static_cast<size_t>(ordinal)
        ].frequencyKHz;
    }

private:
    static constexpr size_t BITMAP_SIZE = 290;
    static constexpr size_t POINT_COUNT = 2320;
    static constexpr uint32_t START_KHZ = 30000;
    static constexpr uint32_t END_KHZ = 87975;
    static constexpr uint32_t STEP_KHZ = 25;

    static std::string ToHex(uint32_t value)
    {
        char buffer[16]{};

        sprintf_s(
            buffer,
            sizeof(buffer),
            "%04X",
            static_cast<unsigned int>(value));

        return std::string(buffer);
    }

    static int HexDigitValue(char value)
    {
        if (value >= '0' && value <= '9')
        {
            return value - '0';
        }

        if (value >= 'A' && value <= 'F')
        {
            return value - 'A' + 10;
        }

        if (value >= 'a' && value <= 'f')
        {
            return value - 'a' + 10;
        }

        return -1;
    }

    static std::string CleanHexText(
        const std::string& text)
    {
        std::string result;
        result.reserve(text.size());

        for (char value : text)
        {
            if (
                (value >= '0' && value <= '9') ||
                (value >= 'A' && value <= 'F') ||
                (value >= 'a' && value <= 'f')
                )
            {
                result.push_back(
                    static_cast<char>(
                        std::toupper(
                            static_cast<unsigned char>(value))));
            }
        }

        return result;
    }

    static uint32_t ParseHexNumber(
        const std::string& text,
        size_t offset,
        size_t length)
    {
        if (offset + length > text.size())
        {
            throw std::runtime_error(
                "hex field exceeds input length");
        }

        uint32_t result = 0;

        for (size_t i = 0; i < length; ++i)
        {
            const int digit =
                HexDigitValue(text[offset + i]);

            if (digit < 0)
            {
                throw std::runtime_error(
                    "invalid hexadecimal character");
            }

            result =
                (result << 4) |
                static_cast<uint32_t>(digit);
        }

        return result;
    }

    static std::vector<uint8_t> HexToBytes(
        const std::string& text)
    {
        if ((text.size() % 2) != 0)
        {
            throw std::runtime_error(
                "hexadecimal text has an odd length");
        }

        std::vector<uint8_t> result(
            text.size() / 2);

        for (size_t i = 0; i < result.size(); ++i)
        {
            const int high =
                HexDigitValue(text[i * 2]);

            const int low =
                HexDigitValue(text[i * 2 + 1]);

            if (high < 0 || low < 0)
            {
                throw std::runtime_error(
                    "invalid hexadecimal data");
            }

            result[i] =
                static_cast<uint8_t>(
                    (high << 4) | low);
        }

        return result;
    }

    static std::vector<uint8_t> LoadBitmapFromConfig(
        const std::string& configPath)
    {
        std::ifstream input(configPath);

        if (!input)
        {
            throw std::runtime_error(
                "cannot open configuration file: " +
                configPath);
        }

        std::string line;

        while (std::getline(input, line))
        {
            const std::string hexLine =
                CleanHexText(line);

            if (
                hexLine.size() < 12 ||
                hexLine.compare(0, 4, "AA55") != 0
                )
            {
                continue;
            }

            const uint32_t recordTag =
                ParseHexNumber(hexLine, 4, 4);

            const size_t payloadLength =
                static_cast<size_t>(
                    ParseHexNumber(hexLine, 8, 4));

            if (recordTag != 0xF004)
            {
                continue;
            }

            const size_t payloadHexLength =
                payloadLength * 2;

            if (hexLine.size() < 12 + payloadHexLength)
            {
                throw std::runtime_error(
                    "AA55F004 record is shorter than "
                    "its declared length");
            }

            const std::vector<uint8_t> payload =
                HexToBytes(
                    hexLine.substr(
                        12,
                        payloadHexLength));

            // 安全参数结构：
            //   byte 0    : 组号
            //   byte 1..3 : 网络 ID
            //   byte 4    : A2 跳频集标记
            //   byte 5..294: 290 字节跳频位图
            const size_t hopsetMarkerOffset = 4;
            const size_t bitmapOffset = 5;

            if (payload.size() < bitmapOffset + BITMAP_SIZE)
            {
                throw std::runtime_error(
                    "AA55F004 security payload is too short");
            }

            if (payload[hopsetMarkerOffset] != 0xA2)
            {
                throw std::runtime_error(
                    "A2 hopset marker was not found "
                    "at security payload offset 4");
            }

            return std::vector<uint8_t>(
                payload.begin() + bitmapOffset,
                payload.begin() + bitmapOffset + BITMAP_SIZE);
        }

        throw std::runtime_error(
            "no AA55F004 security parameter record "
            "was found in " + configPath);
    }

    void BuildFrequencyTable(
        const std::vector<uint8_t>& bitmap)
    {
        if (bitmap.size() != BITMAP_SIZE)
        {
            throw std::runtime_error(
                "hopset bitmap must contain 290 bytes");
        }

        m_points.clear();
        m_indexBase = 0;

        // 与 Python 当前实际回退策略一致：
        //   bit_order = "msb"
        //   index_base = 0
        //
        // 即每字节高位对应较小的 absoluteSlot，
        // nIndexFreq=0 对应第一个启用的频点。
        for (
            size_t absoluteSlot = 0;
            absoluteSlot < POINT_COUNT;
            ++absoluteSlot
            )
        {
            const size_t byteIndex =
                absoluteSlot / 8;

            const size_t bitIndex =
                absoluteSlot % 8;

            const uint8_t mask =
                static_cast<uint8_t>(
                    1U << (7U - bitIndex));

            if ((bitmap[byteIndex] & mask) == 0)
            {
                continue;
            }

            const uint32_t frequencyKHz =
                START_KHZ +
                static_cast<uint32_t>(
                    absoluteSlot) * STEP_KHZ;

            if (
                frequencyKHz < START_KHZ ||
                frequencyKHz > END_KHZ
                )
            {
                throw std::runtime_error(
                    "calculated hop frequency is "
                    "outside configured range");
            }

            HopFrequency point{};
            point.ordinal = m_points.size();
            point.absoluteSlot = absoluteSlot;
            point.frequencyKHz = frequencyKHz;

            m_points.push_back(point);
        }

        if (m_points.empty())
        {
            throw std::runtime_error(
                "hopset bitmap contains no enabled frequency");
        }

        printf(
            "hopset loaded: enabledCount=%u "
            "bitOrder=MSB indexBase=%d\n",
            static_cast<unsigned int>(m_points.size()),
            m_indexBase);
    }

private:
    std::vector<HopFrequency> m_points;
    int m_indexBase;
};

// ============================================================
// 发送端
// ============================================================

class Sender
{
public:
    Sender(
        std::string ip,
        uint16_t port,
        const std::string& configPath)
        : m_fpga(
            std::move(ip),
            port),
        m_sequence(0)
    {
        m_hopSet.LoadFromConfig(configPath);
    }
    void Connect()
    {
        m_fpga.Connect();
    }

    bool IsFpgaConnected() const
    {
        return m_fpga.IsConnected();
    }

    bool IsVoiceActive() const
    {
        return m_bridgeVoiceActive;
    }

    struct DataResult
    {
        size_t bytes = 0;
        size_t frames = 0;
    };

    struct VoiceResult
    {
        size_t alawBytes = 0;
        size_t pcmBytes = 0;
        size_t segments = 0;
        size_t frames = 0;
        int durationMs = 0;
    };

    void SendTestBurst()
    {
        SendTimeSet();
        SendOneBurst();
    }

    DataResult SendData(const std::vector<uint8_t>& payload)
    {
        if (payload.empty())
        {
            throw std::runtime_error("data payload is empty");
        }

        std::unique_lock<std::mutex> opLock(m_operationMutex, std::try_to_lock);
        if (!opLock.owns_lock())
        {
            throw std::runtime_error("TX busy: another transmission is in progress");
        }
        if (m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session is active");
        }

        EnsureConnected();
        SendTimeSet();

        int initRet = 0;
        {
            std::lock_guard<std::mutex> algLock(m_algorithmMutex);
            initRet = ASIP::InitTx();
        }
        if (initRet != 0)
        {
            throw std::runtime_error("InitTx failed: " + std::to_string(initRet));
        }

        const size_t startFrames = m_totalFramesSent;
        bool sentAnyFrame = false;
        uint32_t lastFrameNo = 0;
        TimePoint lastBusinessFrameTime{};
        uint32_t lastBusinessFrequencyWord = 0;

        size_t offset = 0;
        while (offset < payload.size())
        {
            const size_t remaining = payload.size() - offset;
            const size_t chunk = (static_cast<size_t>(TX_UPDATE_DATA_SIZE) < remaining)
                ? static_cast<size_t>(TX_UPDATE_DATA_SIZE)
                : remaining;

            int updateRet = 0;
            {
                std::lock_guard<std::mutex> algLock(m_algorithmMutex);
                updateRet = ASIP::ProcessTxUpdate(
                    payload.data() + offset,
                    static_cast<int>(chunk));
            }
            if (updateRet != 0)
            {
                throw std::runtime_error("ProcessTxUpdate failed: " + std::to_string(updateRet));
            }
            offset += chunk;
            DrainAndSendTxFrames(sentAnyFrame, lastFrameNo, lastBusinessFrameTime, lastBusinessFrequencyWord);
        }

        int finalRet = 0;
        {
            std::lock_guard<std::mutex> algLock(m_algorithmMutex);
            finalRet = ASIP::ProcessTxFinal(BRIDGE_END_DATA, static_cast<int>(sizeof(BRIDGE_END_DATA)));
        }
        if (finalRet != 0)
        {
            throw std::runtime_error("ProcessTxFinal failed: " + std::to_string(finalRet));
        }
        DrainAndSendTxFrames(sentAnyFrame, lastFrameNo, lastBusinessFrameTime, lastBusinessFrequencyWord);

        if (!sentAnyFrame)
        {
            throw std::runtime_error("algorithm generated no FHData");
        }

        const uint16_t endSequence = static_cast<uint16_t>((lastFrameNo + 1U) & 0xFFFFU);
        const TimePoint endTime = lastBusinessFrameTime + std::chrono::milliseconds(TX_END_INTERVAL_MS);
        SendEnd(endSequence, endTime, lastBusinessFrequencyWord);

        DataResult result;
        result.bytes = payload.size();
        result.frames = m_totalFramesSent - startFrames;
        return result;
    }

    void BeginVoice(const std::string& callId)
    {
        std::unique_lock<std::mutex> opLock(m_operationMutex, std::try_to_lock);
        if (!opLock.owns_lock())
        {
            throw std::runtime_error("TX busy: another transmission is in progress");
        }
        if (m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session already active");
        }

        EnsureConnected();
        SendTimeSet();

        int initRet = 0;
        {
            std::lock_guard<std::mutex> algLock(m_algorithmMutex);
            initRet = ASIP::InitTx();
        }
        if (initRet != 0)
        {
            throw std::runtime_error("InitTx failed: " + std::to_string(initRet));
        }

        m_bridgeVoiceCallId = callId;
        m_bridgeVoiceActive = true;
        m_bridgeVoicePcm.clear();
        m_bridgeVoice = VoiceResult{};
        m_bridgeFramesStart = m_totalFramesSent;
        m_bridgeSentAnyFrame = false;
        m_bridgeLastFrameNo = 0;
        m_bridgeLastBusinessTime = TimePoint{};
        m_bridgeLastBusinessWord = 0;
        printf("[bridge] voice start callId=%s\n", callId.c_str());
    }

    void PushAlawFrame(const std::vector<uint8_t>& alaw)
    {
        std::lock_guard<std::mutex> opLock(m_operationMutex);
        if (!m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session is not active");
        }
        if (alaw.empty())
        {
            throw std::runtime_error("empty alaw frame");
        }

        m_bridgeVoice.alawBytes += alaw.size();
        for (uint8_t sample : alaw)
        {
            const int16_t pcm = AlawDecodeSample(sample);
            m_bridgeVoicePcm.push_back(static_cast<uint8_t>(pcm & 0xFF));
            m_bridgeVoicePcm.push_back(static_cast<uint8_t>((pcm >> 8) & 0xFF));
        }
        m_bridgeVoice.pcmBytes += alaw.size() * 2;

        while (m_bridgeVoicePcm.size() >= BRIDGE_VOICE_SEGMENT_BYTES)
        {
            std::vector<uint8_t> segment(
                m_bridgeVoicePcm.begin(),
                m_bridgeVoicePcm.begin() + BRIDGE_VOICE_SEGMENT_BYTES);
            m_bridgeVoicePcm.erase(
                m_bridgeVoicePcm.begin(),
                m_bridgeVoicePcm.begin() + BRIDGE_VOICE_SEGMENT_BYTES);
            SendBridgeVoiceSegment(segment);
        }
    }

    VoiceResult EndVoice()
    {
        std::lock_guard<std::mutex> opLock(m_operationMutex);
        if (!m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session is not active");
        }

        if (!m_bridgeVoicePcm.empty())
        {
            if ((m_bridgeVoicePcm.size() % 2) != 0)
            {
                m_bridgeVoicePcm.push_back(0);
            }
            SendBridgeVoiceSegment(m_bridgeVoicePcm);
            m_bridgeVoicePcm.clear();
        }

        int finalRet = 0;
        {
            std::lock_guard<std::mutex> algLock(m_algorithmMutex);
            finalRet = ASIP::ProcessTxFinal(BRIDGE_END_DATA, static_cast<int>(sizeof(BRIDGE_END_DATA)));
        }
        if (finalRet != 0)
        {
            m_bridgeVoiceActive = false;
            throw std::runtime_error("ProcessTxFinal failed: " + std::to_string(finalRet));
        }
        DrainAndSendTxFrames(m_bridgeSentAnyFrame, m_bridgeLastFrameNo, m_bridgeLastBusinessTime, m_bridgeLastBusinessWord);

        if (!m_bridgeSentAnyFrame)
        {
            m_bridgeVoiceActive = false;
            throw std::runtime_error("voice session generated no FHData");
        }

        const FHData lastBusinessFrame = m_lastVoiceFrame;
        const uint16_t endSequence =
            static_cast<uint16_t>((lastBusinessFrame.iFrameNo + 1U) & 0xFFFFU);
        const TimePoint endTime =
            FhTimeToDateTime(lastBusinessFrame) +
            std::chrono::milliseconds(TX_END_INTERVAL_MS);
        const uint32_t freqWord =
            FpgaProtocol::FrequencyKHzToWord(ResolveFrequencyKHz(lastBusinessFrame));

        FHData marker = lastBusinessFrame;
        marker.iFrameNo += 1U;
        marker.nTimeNSec += 9U * 1000U * 1000U;
        while (marker.nTimeNSec >= 1000000000U)
        {
            marker.nTimeNSec -= 1000000000U;
            marker.nTimeSec += 1U;
        }
        std::memcpy(marker.nSData, VOICE_END_MARKER, sizeof(VOICE_END_MARKER));
        std::vector<FHData> markerFrames{ marker };
        SendDataFrames(markerFrames, markerFrames.size());

        SendEnd(endSequence, endTime, freqWord);

        VoiceResult result = m_bridgeVoice;
        const size_t framesSinceStart = m_totalFramesSent - m_bridgeFramesStart;
        result.frames = framesSinceStart > 0 ? (framesSinceStart - 1) : 0;
        result.durationMs = static_cast<int>(
            1000.0 * (static_cast<double>(result.pcmBytes) / 2.0 / 8000.0));

        m_bridgeVoiceActive = false;
        m_bridgeVoicePcm.clear();

        printf("[bridge] voice end callId=%s pcmBytes=%u segments=%u frames=%u durationMs=%d\n",
               m_bridgeVoiceCallId.c_str(),
               static_cast<unsigned int>(result.pcmBytes),
               static_cast<unsigned int>(result.segments),
               static_cast<unsigned int>(result.frames),
               result.durationMs);
        return result;
    }

    void AbortVoice()
    {
        std::lock_guard<std::mutex> lock(m_operationMutex);
        m_bridgeVoiceActive = false;
        m_bridgeVoicePcm.clear();
    }

    void RunVoice(const std::string& pcmPath)
    {
        m_fpga.Connect();
        SendVoiceOnce(pcmPath);
    }

    void SendVoiceOnce(const std::string& pcmPath)
    {
        std::unique_lock<std::mutex> opLock(m_operationMutex, std::try_to_lock);
        if (!opLock.owns_lock())
        {
            throw std::runtime_error("TX busy: another transmission is in progress");
        }
        if (m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session is active");
        }
        SendVoiceFile(pcmPath);
    }

    void SendOneBurst()
    {
        std::unique_lock<std::mutex> opLock(m_operationMutex, std::try_to_lock);
        if (!opLock.owns_lock())
        {
            throw std::runtime_error("TX busy: another transmission is in progress");
        }
        if (m_bridgeVoiceActive)
        {
            throw std::runtime_error("voice session is active");
        }
        m_paceTxFrames = false;
        m_txFramesSent = 0;

        const int initRet = ASIP::InitTx();

        if (initRet != 0)
        {
            throw std::runtime_error(
                "InitTx failed: " +
                std::to_string(initRet));
        }

        const std::vector<uint8_t> data = MakeTestData(TX_UPDATE_DATA_SIZE, 0);

        printf(
            "TX burst started: blocks=%d bytesPerBlock=%d\n",
            TX_UPDATE_COUNT,
            TX_UPDATE_DATA_SIZE);

        bool sentAnyFrame = false;
        uint32_t lastFrameNo = 0;

        TimePoint lastBusinessFrameTime{};
        uint32_t lastBusinessFrequencyWord = 0;

        const auto startTime =
            std::chrono::steady_clock::now();

        for (int block = 0; block < TX_UPDATE_COUNT; ++block)
        {
            const auto dueTime =
                startTime +
                std::chrono::milliseconds(
                    block * TX_UPDATE_INTERVAL_MS);

            std::this_thread::sleep_until(dueTime);

            const int updateRet =
                ASIP::ProcessTxUpdate(
                    data.data(),
                    static_cast<int>(data.size()));

            if (updateRet != 0)
            {
                throw std::runtime_error(
                    "ProcessTxUpdate failed at block " +
                    std::to_string(block + 1) +
                    ": " +
                    std::to_string(updateRet));
            }

            DrainAndSendTxFrames(
                sentAnyFrame,
                lastFrameNo,
                lastBusinessFrameTime,
                lastBusinessFrequencyWord);

            const auto actualTime =
                std::chrono::steady_clock::now();

            const auto lateUs =
                std::chrono::duration_cast<
                std::chrono::microseconds>(
                    actualTime - dueTime)
                .count();

            printf("ProcessTxUpdate: block=%d/%d bytes=%u late=%lld us\n",
                    block + 1,
                    TX_UPDATE_COUNT,
                    static_cast<unsigned int>(data.size()),
                    static_cast<long long>(lateUs));
        }

        /*
         * ProcessTxFinal 只提交结束状态，不重复提交业务数据。
         */
        static constexpr uint8_t END_DATA[20] =
        {
            0x55, 0xAA, 0x55, 0xAA, 0xAA,
            0x55, 0xAA, 0x55, 0x55, 0xAA,
            0x55, 0xAA, 0xAA, 0x55, 0xAA,
            0x55, 0x55, 0xAA, 0x55, 0xAA
        };

        const int finalRet =
            ASIP::ProcessTxFinal(
                END_DATA,
                20);

        if (finalRet != 0)
        {
            throw std::runtime_error(
                "ProcessTxFinal failed: " +
                std::to_string(finalRet));
        }

        DrainAndSendTxFrames(
            sentAnyFrame,
            lastFrameNo,
            lastBusinessFrameTime,
            lastBusinessFrequencyWord);

        if (!sentAnyFrame)
        {
            throw std::runtime_error(
                "algorithm generated no FHData");
        }

        const uint16_t endSequence =
            static_cast<uint16_t>(
                (lastFrameNo + 1U) & 0xFFFFU);

        const TimePoint endTime =
            lastBusinessFrameTime +
            std::chrono::milliseconds(
                TX_END_INTERVAL_MS);

        SendEnd(
            endSequence,
            endTime,
            lastBusinessFrequencyWord);

        printf(
            "TX burst completed: "
            "lastFHFrame=%u "
            "lastBusinessTime=%s "
            "endTime=%s "
            "frequencyWord=0x%08X\n",
            static_cast<unsigned int>(lastFrameNo),
            FormatTime(lastBusinessFrameTime).c_str(),
            FormatTime(endTime).c_str(),
            static_cast<unsigned int>(
                lastBusinessFrequencyWord));
    }
    static uint16_t ReadLe16(const uint8_t* data)
    {
        return static_cast<uint16_t>(
            data[0] |
            (static_cast<uint16_t>(data[1]) << 8));
    }

    static uint32_t ReadLe32(const uint8_t* data)
    {
        return
            static_cast<uint32_t>(data[0]) |
            (static_cast<uint32_t>(data[1]) << 8) |
            (static_cast<uint32_t>(data[2]) << 16) |
            (static_cast<uint32_t>(data[3]) << 24);
    }

    static std::vector<uint8_t> ReadPcmFile(
        const std::string& path)
    {
        std::ifstream input(path, std::ios::binary);

        if (!input)
        {
            throw std::runtime_error(
                "cannot open voice file: " + path);
        }

        std::vector<uint8_t> bytes(
            (std::istreambuf_iterator<char>(input)),
            std::istreambuf_iterator<char>());

        if (bytes.empty())
        {
            throw std::runtime_error(
                "voice file is empty: " + path);
        }

        // 支持 8k/16bit/mono WAV，也支持直接给出的 raw PCM。
        if (
            bytes.size() >= 12 &&
            std::memcmp(bytes.data(), "RIFF", 4) == 0 &&
            std::memcmp(bytes.data() + 8, "WAVE", 4) == 0)
        {
            bool formatOk = false;
            std::vector<uint8_t> pcm;

            size_t position = 12;

            while (position + 8 <= bytes.size())
            {
                const uint8_t* chunk =
                    bytes.data() + position;

                uint32_t chunkSize =
                    ReadLe32(chunk + 4);

                const size_t dataOffset =
                    position + 8;

                if (dataOffset > bytes.size())
                {
                    break;
                }

                if (chunkSize >
                    bytes.size() - dataOffset)
                {
                    chunkSize = static_cast<uint32_t>(
                        bytes.size() - dataOffset);
                }

                if (std::memcmp(chunk, "fmt ", 4) == 0 &&
                    chunkSize >= 16)
                {
                    const uint16_t audioFormat =
                        ReadLe16(bytes.data() + dataOffset);

                    const uint16_t channels =
                        ReadLe16(bytes.data() + dataOffset + 2);

                    const uint32_t sampleRate =
                        ReadLe32(bytes.data() + dataOffset + 4);

                    const uint16_t bitsPerSample =
                        ReadLe16(bytes.data() + dataOffset + 14);

                    if (
                        audioFormat != 1 ||
                        channels != 1 ||
                        sampleRate != 8000 ||
                        bitsPerSample != 16)
                    {
                        throw std::runtime_error(
                            "voice WAV must be PCM, mono, "
                            "8000 Hz, 16-bit");
                    }

                    formatOk = true;
                }
                else if (
                    std::memcmp(chunk, "data", 4) == 0)
                {
                    pcm.assign(
                        bytes.begin() + dataOffset,
                        bytes.begin() +
                        dataOffset + chunkSize);
                }

                position =
                    dataOffset + chunkSize +
                    (chunkSize & 1U);
            }

            if (!formatOk || pcm.empty())
            {
                throw std::runtime_error(
                    "voice WAV has no fmt/data chunk");
            }

            if ((pcm.size() % 2) != 0)
            {
                throw std::runtime_error(
                    "voice PCM must contain complete 16-bit samples");
            }

            return pcm;
        }

        if ((bytes.size() % 2) != 0)
        {
            throw std::runtime_error(
                "raw voice PCM must contain complete 16-bit samples");
        }

        return bytes;
    }

    static std::vector<uint8_t> BuildVoiceDownlinkPacket(
        const uint8_t* pcm,
        size_t length)
    {
        // 3.1 话音数据下发：AA55 2001 LEN(2字节,大端) PCM
        if (length == 0 || length > 0x12C0)
        {
            throw std::runtime_error(
                "voice packet length must be 1..4800 bytes");
        }

        std::vector<uint8_t> packet(6 + length);

        packet[0] = 0xAA;
        packet[1] = 0x55;
        packet[2] = 0x20;
        packet[3] = 0x01;
        packet[4] = static_cast<uint8_t>(
            (length >> 8) & 0xFF);
        packet[5] = static_cast<uint8_t>(
            length & 0xFF);

        std::memcpy(
            packet.data() + 6,
            pcm,
            length);

        return packet;
    }

    bool DrainVoiceFramesOnce(bool& sentAnyFrame, uint32_t& lastFrameNo, TimePoint& lastBusinessFrameTime, uint32_t& lastBusinessFrequencyWord)
    {
        FHData buffer[33]{};
        int count = 33;
        int ret = 0;

        {
            std::lock_guard<std::mutex> lock(
                m_algorithmMutex);

            ret = ASIP::GetOutTxData(buffer, count);
        }

        const auto retrievedAt =
            std::chrono::steady_clock::now();

        if (ret < 0 || count < 0 || count > 33)
        {
            throw std::runtime_error("invalid GetOutTxData result in voice drain");
        }

        if (count == 0)
        {
            return false;
        }

        if (m_lastVoiceDataRetrievedAt.has_value())
        {
            const auto intervalUs =
                std::chrono::duration_cast<
                std::chrono::microseconds>(
                    retrievedAt -
                    *m_lastVoiceDataRetrievedAt)
                .count();

            printf("GetOutTxData data interval: %lld us, count=%d\n", static_cast<long long>(intervalUs), count);
        }
        else
        {
            printf("GetOutTxData first data retrieval: count=%d\n", count);
        }

        m_lastVoiceDataRetrievedAt = retrievedAt;

        std::vector<FHData> frames(buffer, buffer + count);

        SendDataFrames(frames, frames.size());

        sentAnyFrame = true;

        const FHData& lastFrame = frames.back();

        m_lastVoiceFrame = lastFrame;
        lastFrameNo = lastFrame.iFrameNo;
        lastBusinessFrameTime = FhTimeToDateTime(lastFrame);
        lastBusinessFrequencyWord =
            FpgaProtocol::FrequencyKHzToWord(
                ResolveFrequencyKHz(lastFrame));

        printf(
            "voice drain: count=%u frameNo=%u\n",
            static_cast<unsigned int>(count),
            static_cast<unsigned int>(lastFrameNo));

        return true;
    }

    struct VoiceSegmentResult
    {
        bool sentAnyFrame = false;
        uint32_t lastFrameNo = 0;
        TimePoint lastBusinessFrameTime{};
        uint32_t lastBusinessFrequencyWord = 0;
    };

    void SendVoiceSegment(const uint8_t* pcm, size_t length, VoiceSegmentResult& result)
    {
        if (length == 0 || length > 4800)
        {
            throw std::runtime_error(
                "voice segment must be 1..1600 bytes");
        }

        const int initRet = ASIP::InitTx();

        if (initRet != 0)
        {
            throw std::runtime_error("InitTx failed: " + std::to_string(initRet));
        }

        m_paceTxFrames = true;
        m_txFramesSent = 0;
        m_lastVoiceFrame = FHData{};
        m_lastVoiceDataRetrievedAt.reset();

        bool sentAnyFrame = false;
        uint32_t lastFrameNo = 0;
        TimePoint lastBusinessFrameTime{};
        uint32_t lastBusinessFrequencyWord = 0;

        std::atomic<bool> feedDone{ false };
        std::atomic<bool> stopRequested{ false };
        std::exception_ptr drainError;
        std::mutex drainErrorMutex;

        std::thread drainThread(
            [&]()
            {
                try
                {
                    while (!stopRequested.load())
                    {
                        const bool got = DrainVoiceFramesOnce( sentAnyFrame, lastFrameNo, lastBusinessFrameTime, lastBusinessFrequencyWord);

                        if (got)
                        {
                            continue;
                        }

                        if (feedDone.load())
                        {
                            const bool finalFrames = 
                                DrainVoiceFramesOnce(sentAnyFrame, lastFrameNo, lastBusinessFrameTime, lastBusinessFrequencyWord);

                            if (!finalFrames)
                            {
                                break;
                            }

                            continue;
                        }

                        std::this_thread::sleep_for(
                            std::chrono::milliseconds(1));
                    }
                }
                catch (...)
                {
                    std::lock_guard<std::mutex> lock(
                        drainErrorMutex);

                    drainError = std::current_exception();
                    stopRequested.store(true);
                }
            });

        try
        {
            const std::vector<uint8_t> packet =
                BuildVoiceDownlinkPacket(pcm, length);

            if (
                packet.size() != 6 + length ||
                packet[0] != 0xAA ||
                packet[1] != 0x55 ||
                packet[2] != 0x20 ||
                packet[3] != 0x01 ||
                ((static_cast<uint16_t>(packet[4]) << 8) |
                    packet[5]) != length)
            {
                throw std::runtime_error(
                    "voice downlink packet header invalid");
            }

            constexpr size_t UPDATE_CHUNK_BYTES = 40;
            size_t payloadOffset = 0;

            while (payloadOffset < length)
            {
                const size_t remainingPayload =
                    length - payloadOffset;

                const size_t chunkLength =
                    (UPDATE_CHUNK_BYTES < remainingPayload)
                    ? UPDATE_CHUNK_BYTES
                    : remainingPayload;

                if (stopRequested.load())
                {
                    throw std::runtime_error(
                        "voice TX drain thread stopped");
                }

                int updateRet = 0;

                {
                    std::lock_guard<std::mutex> lock(
                        m_algorithmMutex);

                    updateRet =
                        ASIP::ProcessTxUpdate(
                            packet.data() + 6 + payloadOffset,
                            static_cast<int>(chunkLength));
                }

                if (updateRet != 0)
                {
                    throw std::runtime_error(
                        "ProcessTxUpdate(voice) failed: " +
                        std::to_string(updateRet));
                }

                payloadOffset += chunkLength;

                if (payloadOffset < length)
                {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(4));
                }
            }

            static constexpr uint8_t END_DATA[20] =
            {
                0x55, 0xAA, 0x55, 0xAA, 0xAA,
                0x55, 0xAA, 0x55, 0x55, 0xAA,
                0x55, 0xAA, 0xAA, 0x55, 0xAA,
                0x55, 0x55, 0xAA, 0x55, 0xAA
            };

            int finalRet = 0;

            {
                std::lock_guard<std::mutex> lock(
                    m_algorithmMutex);

                finalRet =
                    ASIP::ProcessTxFinal(
                        END_DATA,
                        20);
            }

            if (finalRet != 0)
            {
                throw std::runtime_error(
                    "ProcessTxFinal(voice) failed: " +
                    std::to_string(finalRet));
            }

            feedDone.store(true);

            if (drainThread.joinable())
            {
                drainThread.join();
            }

            if (drainError)
            {
                std::rethrow_exception(drainError);
            }
        }
        catch (...)
        {
            stopRequested.store(true);
            feedDone.store(true);

            if (drainThread.joinable())
            {
                drainThread.join();
            }

            m_paceTxFrames = false;
            throw;
        }

        if (!sentAnyFrame)
        {
            m_paceTxFrames = false;
            throw std::runtime_error(
                "voice segment generated no FHData");
        }

        m_paceTxFrames = false;

        result.sentAnyFrame = true;
        result.lastFrameNo = lastFrameNo;
        result.lastBusinessFrameTime = lastBusinessFrameTime;
        result.lastBusinessFrequencyWord =
            lastBusinessFrequencyWord;
    }

    void SendVoiceEndMarker()
    {
        FHData marker = m_lastVoiceFrame;
        marker.iFrameNo += 1;
        marker.nTimeNSec += 9U * 1000U * 1000U;

        while (marker.nTimeNSec >= 1000000000U)
        {
            marker.nTimeNSec -= 1000000000U;
            marker.nTimeSec += 1;
        }

        std::memcpy(
            marker.nSData,
            VOICE_END_MARKER,
            sizeof(VOICE_END_MARKER));

        m_paceTxFrames = false;

        std::vector<FHData> frames{ marker };
        SendDataFrames(frames, frames.size());

        printf("voice end marker sent\n");
    }

    void SendVoiceFile(const std::string& pcmPath)
    {
        const std::vector<uint8_t> pcm = ReadPcmFile(pcmPath);

        printf( "voice file loaded: %s bytes=%u durationMs=%.1f (8000 Hz, 16-bit, mono)\n",
            pcmPath.c_str(),
            static_cast<unsigned int>(pcm.size()),
            (pcm.size() * 1000.0) / 16000.0);  //分母需要根据VOICE_SEGMENT_BYTES做调整，乘10即可；

        constexpr size_t VOICE_SEGMENT_BYTES = 1600;  
        //话音模式下设置为4800，数据模式下最多1800
        //每次从PCM中读出字节数，后续送给s程序；
        constexpr auto RX_SEARCH_GUARD_TIME = std::chrono::milliseconds(3000);  //每次读取间隔的时间

        size_t offset = 0;
        int segmentIndex = 0;
        VoiceSegmentResult lastResult{};

        while (offset < pcm.size())
        {
            const size_t remaining =
                pcm.size() - offset;

            const size_t length =
                (VOICE_SEGMENT_BYTES < remaining)
                ? VOICE_SEGMENT_BYTES
                : remaining;

            VoiceSegmentResult result;
            SendVoiceSegment(
                pcm.data() + offset,
                length,
                result);

            lastResult = result;
            ++segmentIndex;

            printf(
                "voice segment %d sent: offset=%u len=%u "
                "lastFHFrame=%u\n",
                segmentIndex,
                static_cast<unsigned int>(offset),
                static_cast<unsigned int>(length),
                static_cast<unsigned int>(result.lastFrameNo));

            offset += length;

            const bool lastSegment =
                (offset >= pcm.size());

            if (lastSegment)
            {
                SendVoiceEndMarker();
            }

            SendEnd(
                static_cast<uint16_t>(
                    (result.lastFrameNo + 1U) & 0xFFFFU),
                result.lastBusinessFrameTime +
                std::chrono::milliseconds(
                    TX_END_INTERVAL_MS),
                result.lastBusinessFrequencyWord);

            if (!lastSegment)
            {
                printf(
                    "voice segment %d ended; waiting 3000 ms "
                    "for receiver search before next segment\n",
                    segmentIndex);

                std::this_thread::sleep_for(
                    RX_SEARCH_GUARD_TIME);
            }
        }

        if (!lastResult.sentAnyFrame)
        {
            throw std::runtime_error(
                "voice algorithm generated no FHData");
        }

        const uint16_t endSequence =
            static_cast<uint16_t>(
                (lastResult.lastFrameNo + 1U) & 0xFFFFU);

        printf(
            "voice TX completed: segments=%d "
            "lastFHFrame=%u endSeq=%u\n",
            segmentIndex,
            static_cast<unsigned int>(
                lastResult.lastFrameNo),
            static_cast<unsigned int>(endSequence));
    }
     
    void DrainAndSendTxFrames(
        bool& sentAnyFrame,
        uint32_t& lastFrameNo,
        TimePoint& lastBusinessFrameTime,
        uint32_t& lastBusinessFrequencyWord)
    {
        FHData buffer[16]{};

        while (true)
        {
            int count = 16;
            const int ret = ASIP::GetOutTxData(buffer, count);

            /*
             * GetOutTxData 在读到最后一帧后，会再尝试读一次空环，
             * 此时返回 0 但 count 可能大于 0。不能因为 ret==0
             * 就把这一批最后一帧丢掉（结束标志帧经常就在这一批）。
             */
            if (count == 0)
            {
                return;
            }

            if (ret < 0 || count < 0 || count > 16)
            {
                throw std::runtime_error(
                    "invalid GetOutTxData result");
            }

            std::vector<FHData> frames(
                buffer,
                buffer + count);

            SendDataFrames(frames, frames.size());

            sentAnyFrame = true;

            const FHData& lastFrame =
                frames.back();

            m_lastVoiceFrame = lastFrame;

            lastFrameNo =
                lastFrame.iFrameNo;

            lastBusinessFrameTime =
                FhTimeToDateTime(lastFrame);

            const uint32_t lastFrequencyKHz =
                ResolveFrequencyKHz(lastFrame);

            /*
             * 直接使用与最后一帧业务数据相同的频率字。
             */
            lastBusinessFrequencyWord =
                FpgaProtocol::FrequencyKHzToWord(
                    lastFrequencyKHz);

            printf(
                "last business frame updated: "
                "frameNo=%u "
                "time=%s "
                "frequency=%u kHz "
                "frequencyWord=0x%08X\n",
                static_cast<unsigned int>(
                    lastFrameNo),
                FormatTime(
                    lastBusinessFrameTime).c_str(),
                static_cast<unsigned int>(
                    lastFrequencyKHz),
                static_cast<unsigned int>(
                    lastBusinessFrequencyWord));
        }
    }
    uint32_t ResolveFrequencyKHz(
        const FHData& fh) const
    {
        const uint32_t index = fh.nIndexFreq;

        // 与 Python 逻辑一致：
        // 1. nFreq 非零时优先使用 nFreq。
        // 2. nFreq 为零时通过 nIndexFreq 查询跳频集。
        uint32_t frequencyKHz = 0;

        if (fh.nFreq != 0)
        {
            frequencyKHz = fh.nFreq;

            //printf(
            //    "frequency resolved from FHData.nFreq: "
            //    "index=0x%04X frequency=%u kHz\n",
            //    static_cast<unsigned int>(index),
            //    static_cast<unsigned int>(frequencyKHz));
        }
        else
        {
            frequencyKHz =
                m_hopSet.ResolveFrequencyKHz(index);

            printf(
                "frequency resolved from hopset: "
                "index=0x%04X frequency=%u kHz\n",
                static_cast<unsigned int>(index),
                static_cast<unsigned int>(frequencyKHz));
        }

        if (
            frequencyKHz < 30000U ||
            frequencyKHz > 87975U
            )
        {
            throw std::runtime_error(
                "resolved frequency is outside hopset range: " +
                std::to_string(frequencyKHz) +
                " kHz, index=0x" +
                HopSetIndexToHex(index));
        }

        return frequencyKHz;
    }

    static std::string HopSetIndexToHex(
        uint32_t index)
    {
        char buffer[16]{};

        sprintf_s(
            buffer,
            sizeof(buffer),
            "%04X",
            static_cast<unsigned int>(index));

        return std::string(buffer);
    }

    uint16_t NextSequence()
    {
        const uint16_t value =
            static_cast<uint16_t>(
                m_sequence & 0xFFFFU);

        m_sequence =
            (m_sequence + 1U) & 0xFFFFFFFFU;

        return value;
    }

    void SendTimeSet()
    {
        const TimePoint now = CurrentUtc();

        const auto frame =
            FpgaProtocol::BuildTimeSetFrame(
                NextSequence(),
                now,
                1);

        m_fpga.SendAll(
            frame.data(),
            frame.size());

        printf(
            "sent TX time-set frame: "
            "type=0x%04X seq=%u time=%s\n",
            TX_TIME_SET,
            static_cast<unsigned int>(
                (static_cast<unsigned int>(frame[6]) << 8) |
                frame[7]),
            FormatTime(now).c_str());
    }

    void GenerateFrames(
        const std::vector<uint8_t>& data,
        std::vector<FHData>& output)
    {
        const int initRet = InitTx();

        if (initRet != 0)
        {
            throw std::runtime_error(
                "InitTx failed: " +
                std::to_string(initRet));
        }

        const int updateRet =
            ProcessTxUpdate(
                data.data(),
                static_cast<int>(data.size()));

        if (updateRet != 0)
        {
            throw std::runtime_error(
                "ProcessTxUpdate failed: " +
                std::to_string(updateRet));
        }

        DrainTxFrames(output);

        const int finalRet =
            ProcessTxFinal(
                data.data(),
                static_cast<int>(data.size()));

        if (finalRet != 0)
        {
            throw std::runtime_error(
                "ProcessTxFinal failed: " +
                std::to_string(finalRet));
        }

        DrainTxFrames(output);
    }

    void DrainTxFrames(std::vector<FHData>& output)
    {
        FHData buffer[16]{};

        while (true)
        {
            int count = 16;
            const int ret = GetOutTxData(buffer, count);

            /*
             * 同上：ret==0 只表示环已经读空，count>0 时
             * 这一批仍然是有效帧，必须保留。
             */
            if (count == 0)
            {
                break;
            }

            if (
                ret < 0 ||
                count < 0 ||
                count > 16
                )
            {
                throw std::runtime_error(
                    "invalid GetOutTxData result");
            }

            for (int i = 0; i < count; ++i)
            {
                output.push_back(buffer[i]);
            }
        }
    }

    void SendDataFrames(const std::vector<FHData>& frames, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            const FHData& fh = frames[i];

            const uint32_t frequencyKHz = ResolveFrequencyKHz(fh);

            const uint32_t frequencyWord = FpgaProtocol::FrequencyKHzToWord(frequencyKHz);
            //frequencyWord是FPGA频率配置字(32bit)，用于DDS/数字频率合成器

            const auto frame = FpgaProtocol::BuildDataFrame(fh, frequencyKHz);

            if (m_paceTxFrames &&
                m_txFramesSent >= TX_INITIAL_BURST_FRAMES)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(TX_FRAME_INTERVAL_MS));
            }

            m_fpga.SendAll(frame.data(), frame.size());
            ++m_totalFramesSent;

            if (m_paceTxFrames)
            {
                ++m_txFramesSent;
            }

            char TODStr[16];
            SecNsecToTodStr(fh.nTimeSec, fh.nTimeNSec, TODStr);

            printf("sent TX data frame %u/%u: FrameNo=%u Freq=%uKHz FreqWord=%x SendTime=%s Data=%s\n",
                static_cast<unsigned int>(i + 1),
                static_cast<unsigned int>(count),
                static_cast<unsigned int>(fh.iFrameNo),
                static_cast<unsigned int>(fh.nFreq),
                frequencyWord,
                TODStr,
                HexDump(fh.nSData, TX_DATA_SIZE).c_str());  //19:17:39.020
        }
    }

    void SendEnd(
        uint16_t sequence,
        TimePoint endTime,
        uint32_t frequencyWord)
    {
        const auto frame =
            FpgaProtocol::BuildEndFrame(
                sequence,
                endTime,
                frequencyWord);

        m_fpga.SendAll(
            frame.data(),
            frame.size());

        printf(
            "sent TX end frame: "
            "seq=%u "
            "time=%s "
            "frequencyWord=0x%08X ",
            static_cast<unsigned int>(sequence),
            FormatTime(endTime).c_str(),
            static_cast<unsigned int>(frequencyWord));
    }
private:
    void EnsureConnected()
    {
        if (!m_fpga.IsConnected())
        {
            m_fpga.Connect();
        }
    }

    void SendBridgeVoiceSegment(const std::vector<uint8_t>& pcm)
    {
        const std::vector<uint8_t> packet = BuildVoiceDownlinkPacket(pcm.data(), pcm.size());
        constexpr size_t UPDATE_CHUNK_BYTES = 40;
        size_t payloadOffset = 0;
        while (payloadOffset < pcm.size())
        {
            const size_t remainingPayload = pcm.size() - payloadOffset;
            const size_t chunkLength = (UPDATE_CHUNK_BYTES < remainingPayload)
                ? UPDATE_CHUNK_BYTES
                : remainingPayload;

            int updateRet = 0;
            {
                std::lock_guard<std::mutex> algLock(m_algorithmMutex);
                updateRet = ASIP::ProcessTxUpdate(
                    packet.data() + BRIDGE_VOICE_PACKET_HEADER_BYTES + payloadOffset,
                    static_cast<int>(chunkLength));
            }
            if (updateRet != 0)
            {
                throw std::runtime_error("ProcessTxUpdate(voice) failed: " + std::to_string(updateRet));
            }

            payloadOffset += chunkLength;
            DrainAndSendTxFrames(
                m_bridgeSentAnyFrame,
                m_bridgeLastFrameNo,
                m_bridgeLastBusinessTime,
                m_bridgeLastBusinessWord);
        }

        ++m_bridgeVoice.segments;
        printf("[bridge] voice segment sent: len=%u totalPcm=%u\n",
               static_cast<unsigned int>(pcm.size()),
               static_cast<unsigned int>(m_bridgeVoice.pcmBytes));
    }

    TcpClient m_fpga;
    uint32_t m_sequence;
    bool m_paceTxFrames = false;
    uint32_t m_txFramesSent = 0;
    std::mutex m_algorithmMutex;
    FHData m_lastVoiceFrame{};
    HopSet m_hopSet;
    std::optional<std::chrono::steady_clock::time_point>
        m_lastVoiceDataRetrievedAt;

    std::mutex m_operationMutex;
    bool m_bridgeVoiceActive = false;
    std::string m_bridgeVoiceCallId;
    std::vector<uint8_t> m_bridgeVoicePcm;
    VoiceResult m_bridgeVoice;
    size_t m_bridgeFramesStart = 0;
    bool m_bridgeSentAnyFrame = false;
    uint32_t m_bridgeLastFrameNo = 0;
    TimePoint m_bridgeLastBusinessTime{};
    uint32_t m_bridgeLastBusinessWord = 0;
    size_t m_totalFramesSent = 0;
};

// ============================================================
// 内嵌桥接服务：TCP + NDJSON（与 Spring Boot 后台通信）
// ============================================================

class BridgeServer
{
public:
    BridgeServer(
        std::string listenHost,
        uint16_t listenPort,
        Sender& tx,
        std::string voiceDir,
        std::string radioCode,
        std::string radioName)
        : m_listenHost(std::move(listenHost)),
          m_listenPort(listenPort),
          m_tx(tx),
          m_voiceDir(std::move(voiceDir)),
          m_radioCode(std::move(radioCode)),
          m_radioName(std::move(radioName))
    {
    }

    ~BridgeServer()
    {
        if (m_serverSocket != INVALID_SOCKET)
        {
            closesocket(m_serverSocket);
            m_serverSocket = INVALID_SOCKET;
        }
    }

    void Bind()
    {
        SOCKET server = socket(AF_INET, SOCK_STREAM, 0);
        if (server == INVALID_SOCKET)
        {
            throw std::runtime_error("socket() failed");
        }

        int reuse = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        if (m_listenHost.empty() || m_listenHost == "0.0.0.0" || m_listenHost == "*")
        {
            address.sin_addr.s_addr = htonl(INADDR_ANY);
        }
        else
        {
            if (inet_pton(AF_INET, m_listenHost.c_str(), &address.sin_addr) != 1)
            {
                closesocket(server);
                throw std::runtime_error("invalid listen host: " + m_listenHost);
            }
        }
        address.sin_port = htons(m_listenPort);

        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0)
        {
            closesocket(server);
            throw std::runtime_error("bind failed on " + m_listenHost + ":" +
                                     std::to_string(m_listenPort));
        }
        if (listen(server, 4) != 0)
        {
            closesocket(server);
            throw std::runtime_error("listen failed");
        }

        m_serverSocket = server;
        printf("[bridge] listening on %s:%u (NDJSON, backend connects here)\n",
               m_listenHost.c_str(),
               static_cast<unsigned int>(m_listenPort));
    }

    void StartAcceptLoop()
    {
        std::thread([this]() { AcceptLoop(); }).detach();
    }

    void RunConsoleLoop()
    {
        printf(
            "sender ready. Enter \"send\" to transmit %d blocks "
            "(%d bytes every %d ms), \"sendvoice\" for voice, "
            "or \"quit\" to exit.\n",
            TX_UPDATE_COUNT,
            TX_UPDATE_DATA_SIZE,
            TX_UPDATE_INTERVAL_MS);
        printf("[console] 可用命令：send / sendvoice / quit | data <文本> | voice [毫秒] | wav <路径> | help\n");

        std::string line;
        while (std::getline(std::cin, line))
        {
            if (!HandleConsoleLine(line))
            {
                break;
            }
        }
    }

private:
    void AcceptLoop()
    {
        while (true)
        {
            sockaddr_in client{};
            int clientLen = sizeof(client);
            SOCKET conn = accept(m_serverSocket,
                                 reinterpret_cast<sockaddr*>(&client),
                                 &clientLen);
            if (conn == INVALID_SOCKET)
            {
                continue;
            }

            int noDelay = 1;
            setsockopt(conn, IPPROTO_TCP, TCP_NODELAY,
                       reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
            {
                std::lock_guard<std::mutex> lock(m_clientMutex);
                m_clientConn = conn;
            }
            printf("[bridge] backend connected\n");
            m_relayId.clear();
            ServeClient(conn);
            {
                std::lock_guard<std::mutex> lock(m_clientMutex);
                if (m_clientConn == conn) m_clientConn = INVALID_SOCKET;
            }
            closesocket(conn);
            printf("[bridge] backend disconnected\n");
        }
    }

    void SendLine(SOCKET conn, const std::string& line)
    {
        std::lock_guard<std::mutex> lock(m_sendMutex);
        const std::string payload = line + "\n";
        size_t sent = 0;
        while (sent < payload.size())
        {
            const int ret = send(conn, payload.data() + sent,
                                 static_cast<int>(payload.size() - sent), 0);
            if (ret <= 0) return;
            sent += static_cast<size_t>(ret);
        }
    }

    bool SendToBackend(const std::string& line)
    {
        SOCKET conn;
        {
            std::lock_guard<std::mutex> lock(m_clientMutex);
            conn = m_clientConn;
        }
        if (conn == INVALID_SOCKET) return false;
        SendLine(conn, line);
        return true;
    }

    bool SendRxDataToFrontend(const std::string& text)
    {
        std::ostringstream out;
        out << "{\"type\":\"rxData\",\"text\":\"" << JsonEscape(text)
            << "\",\"radioCode\":\"" << JsonEscape(m_radioCode)
            << "\",\"radioName\":\"" << JsonEscape(m_radioName) << "\"}";
        return SendToBackend(out.str());
    }

    void PrintConsoleHelp()
    {
        printf("[console] send          发送一次测试突发数据到 FPGA\n"
               "[console] sendvoice     发送 ./output.wav 本地话音文件到 FPGA\n"
               "[console] quit|exit     退出程序\n"
               "[console] data <文本>   向后台发送一条文本数据，前台通讯列表显示为电台消息\n"
               "[console] voice [毫秒]  向后台发送一段模拟话音（默认 1500ms），前台实时播放并生成话音记录\n"
               "[console] wav <路径>    读取本地 .wav 文件发送到前台，前台生成话音记录并可播放\n");
    }

    bool HandleConsoleLine(std::string line)
    {
        line = Trim(line);
        if (line.empty()) return true;

        std::string lowered = line;
        std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                       [](unsigned char value)
                       {
                           return static_cast<char>(std::tolower(value));
                       });

        if (lowered == "quit" || lowered == "exit")
        {
            return false;
        }
        if (lowered == "send")
        {
            m_tx.SendTestBurst();
            return true;
        }
        if (lowered == "sendvoice")
        {
            m_tx.SendVoiceOnce("./output.wav");
            return true;
        }
        if (line == "help")
        {
            PrintConsoleHelp();
            return true;
        }
        if (line.rfind("data", 0) == 0 && (line.size() == 4 || line[4] == ' ' || line[4] == '\t'))
        {
            std::string text = line.size() > 5 ? line.substr(5) : "";
            size_t textStart = 0;
            while (textStart < text.size() && (text[textStart] == ' ' || text[textStart] == '\t'))
            {
                ++textStart;
            }
            if (textStart > 0) text.erase(0, textStart);
            if (text.empty())
            {
                printf("[console] 用法：data <文本>\n");
                return true;
            }
            if (SendRxDataToFrontend(text))
            {
                printf("[tx] 已向后台发送数据 -> %s\n", text.c_str());
            }
            else
            {
                printf("[tx] 发送失败：后台未连接（请确认 Spring Boot 已启动，且 radio.bridge.host 指向本机 IP，端口与桥接监听端口一致）\n");
            }
            return true;
        }
        if (line == "voice" || line.rfind("voice ", 0) == 0)
        {
            int durationMs = 1500;
            if (line.size() > 6)
            {
                try
                {
                    durationMs = std::stoi(line.substr(6));
                }
                catch (...)
                {
                    durationMs = 1500;
                }
            }
            durationMs = MaxValue(200, MinValue(10000, durationMs));
            SendSimulatedVoice(durationMs);
            return true;
        }
        if (line == "wav" || line.compare(0, 4, "wav ") == 0)
        {
            const std::string path = line.size() > 3 ? Trim(line.substr(3)) : "";
            if (path.empty())
            {
                printf("[console] 用法：wav <本地 .wav 文件路径>\n");
                return true;
            }
            SendLocalWavFile(path);
            return true;
        }
        printf("unknown command: %s; use send, sendvoice, quit, help, data, voice, or wav\n", line.c_str());
        return true;
    }

    void SendLocalWavFile(const std::string& rawPath)
    {
        std::string path = rawPath;
        if (path.size() >= 2 &&
            ((path.front() == '"' && path.back() == '"') ||
             (path.front() == '\'' && path.back() == '\'')))
        {
            path = path.substr(1, path.size() - 2);
        }
        const std::filesystem::path filePath = std::filesystem::u8path(path);
        std::ifstream input(filePath, std::ios::binary);
        if (!input)
        {
            printf("[tx] 无法打开本地 wav 文件：%s\n", path.c_str());
            return;
        }
        input.seekg(0, std::ios::end);
        const std::streamoff length = input.tellg();
        if (length <= 0 || length > 20 * 1024 * 1024)
        {
            printf("[tx] 本地 wav 文件为空或超过 20MB 限制：%s\n", path.c_str());
            return;
        }
        input.seekg(0, std::ios::beg);
        std::string raw(static_cast<size_t>(length), '\0');
        input.read(&raw[0], static_cast<std::streamsize>(length));
        if (!input)
        {
            printf("[tx] 读取本地 wav 文件失败：%s\n", path.c_str());
            return;
        }

        ConvertedWav converted;
        std::string error;
        if (!ConvertWavToPcm16(raw, converted, error))
        {
            printf("[tx] 解析本地 wav 失败：%s\n", error.c_str());
            return;
        }

        const std::string fileName = SanitizeFileName(filePath.filename().u8string());
        const std::string payload = Base64Encode(
            reinterpret_cast<const uint8_t*>(converted.bytes.data()), converted.bytes.size());

        printf("[tx] 读取本地 wav: name=%s sourceFormat=%d sourceBits=%d sampleRate=%d channels=%d durationMs=%d wavBytes=%u\n",
               fileName.c_str(),
               converted.sourceFormat,
               converted.sourceBits,
               converted.sampleRate,
               converted.channels,
               converted.durationMs,
               static_cast<unsigned int>(converted.bytes.size()));

        std::ostringstream out;
        out << "{\"type\":\"rxVoiceFile\",\"fileName\":\"" << JsonEscape(fileName)
            << "\",\"mime\":\"audio/wav\",\"sampleRate\":" << converted.sampleRate
            << ",\"channels\":" << converted.channels
            << ",\"durationMs\":" << converted.durationMs
            << ",\"radioCode\":\"" << JsonEscape(m_radioCode)
            << "\",\"radioName\":\"" << JsonEscape(m_radioName)
            << "\",\"payload\":\"" << payload << "\"}";
        if (!SendToBackend(out.str()))
        {
            printf("[tx] 发送失败：后台未连接（请先启动 Spring Boot 后端）\n");
            return;
        }
        printf("[tx] 本地话音已发送到前台 fileName=%s durationMs=%d\n",
               fileName.c_str(), converted.durationMs);
    }

    void SendSimulatedVoice(int durationMs)
    {
        const int frameCount = MaxValue(1, durationMs / 20);
        const std::string callId = "cpp-voice-" + std::to_string(++m_voiceCallSeq);
        {
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceStart\",\"callId\":\"" << callId
                << "\",\"radioCode\":\"" << JsonEscape(m_radioCode)
                << "\",\"radioName\":\"" << JsonEscape(m_radioName) << "\"}";
            if (!SendToBackend(out.str()))
            {
                printf("[tx] 发送话音失败：后台未连接（请确认 Spring Boot 已启动，且 radio.bridge.host 指向本机 IP，端口与桥接监听端口一致）\n");
                return;
            }
        }
        printf("[tx] 开始向后台发送模拟话音 callId=%s durationMs=%d\n",
               callId.c_str(), frameCount * 20);

        const double twoPi = 6.28318530717958647692;
        int sampleIndex = 0;
        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
        {
            std::vector<uint8_t> alaw(BRIDGE_ALAW_FRAME_BYTES);
            for (int i = 0; i < BRIDGE_ALAW_FRAME_BYTES; ++i)
            {
                const double t = static_cast<double>(sampleIndex++) / 8000.0;
                const double envelope = 0.55 + 0.45 * std::sin(twoPi * 4.0 * t);
                const double sample = 7000.0 * envelope * std::sin(twoPi * 520.0 * t);
                alaw[i] = AlawEncodeSample(static_cast<int16_t>(sample));
            }
            const std::string frameBase64 = Base64Encode(alaw.data(), alaw.size());
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceFrame\",\"callId\":\"" << callId
                << "\",\"seq\":" << frameIndex
                << ",\"frame\":\"" << frameBase64 << "\"}";
            if (!SendToBackend(out.str()))
            {
                printf("[tx] 话音帧发送中断：后台连接已断开\n");
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        {
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceEnd\",\"callId\":\"" << callId
                << "\",\"durationMs\":" << (frameCount * 20) << "}";
            SendToBackend(out.str());
        }
        printf("[tx] 模拟话音发送完成 callId=%s\n", callId.c_str());
    }

    void ServeClient(SOCKET conn)
    {
        std::string buffer;
        char chunk[4096];
        while (true)
        {
            const int received = recv(conn, chunk, sizeof(chunk), 0);
            if (received <= 0) break;
            buffer.append(chunk, static_cast<size_t>(received));

            size_t newline = 0;
            while ((newline = buffer.find('\n')) != std::string::npos)
            {
                std::string line = buffer.substr(0, newline);
                buffer.erase(0, newline + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                HandleLine(conn, line);
            }
        }
    }

    void ReplyError(SOCKET conn, long long id, const std::string& message)
    {
        std::ostringstream out;
        out << "{\"type\":\"error\",\"id\":" << id
            << ",\"message\":\"" << JsonEscape(message) << "\"}";
        SendLine(conn, out.str());
    }

    void Relay(SOCKET conn, const std::string& line, const std::string& type, long long id)
    {
        const auto call = JsonGetString(line, "callId");
        if (call.empty() || call.size() > 64 ||
            call.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != std::string::npos)
            throw std::runtime_error("invalid relay callId");
        std::ostringstream event;
        event << "{\"callId\":\"" << call << "\",\"relay\":\"group\",\"type\":\"rxVoice";
        if (type == "voiceStart")
        {
            if (JsonGetInt(line, "sampleRate", 0) != 8000) throw std::runtime_error("invalid relay rate");
            m_relayId = call;
            m_relaySeq = 0;
            event << "Start\",\"sampleRate\":8000}";
        }
        else if (call != m_relayId)
        {
            throw std::runtime_error("inactive relay call");
        }
        else if (type == "voiceFrame")
        {
            const auto seq = JsonGetInt(line, "seq", -1);
            const auto frame = JsonGetString(line, "frame");
            if (seq != m_relaySeq || seq >= 3000 || frame.size() != 216 ||
                Base64Decode(frame).size() != static_cast<size_t>(BRIDGE_ALAW_FRAME_BYTES))
                throw std::runtime_error("invalid relay frame");
            event << "Frame\",\"seq\":" << seq << ",\"frame\":\"" << JsonEscape(frame) << "\"}";
            ++m_relaySeq;
        }
        else
        {
            event << "End\",\"frames\":" << m_relaySeq << "}";
            m_relayId.clear();
        }
        SendLine(conn, event.str());
        if (type != "voiceFrame")
        {
            printf("[relay] %s callId=%s frames=%d\n", type.c_str(), call.c_str(), m_relaySeq);
            SendLine(conn, "{\"type\":\"" + std::string(type == "voiceStart" ? "voiceStarted" : "voiceResult") +
                "\",\"id\":" + std::to_string(id) + ",\"callId\":\"" + call + "\"}");
        }
    }

    void HandleLine(SOCKET conn, const std::string& line)
    {
        const std::string type = JsonGetString(line, "type");
        const long long id = JsonGetInt(line, "id", 0);

        try
        {
            if (type == "ping")
            {
                std::ostringstream out;
                out << "{\"type\":\"pong\",\"id\":" << id << "}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "status")
            {
                std::ostringstream out;
                out << "{\"type\":\"status\",\"id\":" << id
                    << ",\"payload\":{\"fpgaConnected\":" << (m_tx.IsFpgaConnected() ? "true" : "false")
                    << ",\"mode\":\"asip\",\"codec\":\"alaw8k->pcm16-8k\",\"voiceActive\":"
                    << (m_tx.IsVoiceActive() ? "true" : "false") << "}}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "attachmentChunk")
            {
                const auto transfer = JsonGetString(line, "transfer");
                const auto seq = JsonGetInt(line, "seq", -1);
                const auto encoded = JsonGetString(line, "data");
                if (transfer.size() != 36 || transfer.find_first_not_of("0123456789abcdef-") != std::string::npos ||
                    seq < 0 || encoded.empty() || encoded.size() > 87384)
                    throw std::runtime_error("invalid attachment chunk");
                const auto data = Base64Decode(encoded);
                if (data.empty() || data.size() > 65536) throw std::runtime_error("invalid attachment size");
                std::ostringstream out;
                out << "{\"type\":\"attachmentResult\",\"id\":" << id
                    << ",\"transfer\":\"" << transfer << "\",\"seq\":" << seq
                    << ",\"data\":\"" << Base64Encode(data.data(), data.size()) << "\"}";
                SendLine(conn, out.str());
                if (seq == 0 || JsonGetInt(line, "last", 0) == 1)
                    printf("[attachment] %s seq=%lld bytes=%u\n",
                           transfer.c_str(), seq, static_cast<unsigned int>(data.size()));
                return;
            }

            if (type == "txData")
            {
                std::vector<uint8_t> payload;
                const std::string base64 = JsonGetString(line, "payload");
                const std::string text = JsonGetString(line, "text");
                if (!base64.empty())
                {
                    payload = Base64Decode(base64);
                }
                else if (!text.empty())
                {
                    payload.assign(text.begin(), text.end());
                }
                else
                {
                    throw std::runtime_error("txData requires payload(base64) or text");
                }

                printf("[rx] 收到前台数据 txData bytes=%u\n", static_cast<unsigned int>(payload.size()));
                if (!base64.empty())
                {
                    const size_t preview = MinValue<size_t>(payload.size(), 64);
                    printf(" payload(base64) hex=%s\n", HexDump(payload.data(), preview).c_str());
                }
                else
                {
                    printf(" text=\"%s\"\n", text.c_str());
                }

                const std::string echoText = base64.empty()
                    ? text
                    : ("HEX: " + HexDump(payload.data(), payload.size()));
                if (SendRxDataToFrontend(echoText))
                {
                    printf("[tx] 已将收到的数据回传到前台 -> %s\n", echoText.c_str());
                }
                else
                {
                    printf("[tx] 回传数据失败：后台连接不可用\n");
                }

                const auto result = m_tx.SendData(payload);
                std::ostringstream out;
                out << "{\"type\":\"txDataResult\",\"id\":" << id
                    << ",\"ok\":true,\"bytes\":" << result.bytes
                    << ",\"frames\":" << result.frames << "}";
                SendLine(conn, out.str());
                return;
            }

            if ((type == "voiceStart" || type == "voiceFrame" || type == "voiceEnd")
                && JsonGetString(line, "relay") == "group")
            {
                Relay(conn, line, type, id);
                return;
            }

            if (type == "voiceStart")
            {
                const std::string callId = JsonGetString(line, "callId");
                const long long sampleRate = JsonGetInt(line, "sampleRate", 8000);
                printf("[rx] 收到话音开始 voiceStart callId=%s sampleRate=%lld\n",
                       (callId.empty() ? "default" : callId).c_str(), sampleRate);
                if (sampleRate != 8000) throw std::runtime_error("only sampleRate=8000 is supported");
                if (m_voiceActive) throw std::runtime_error("voice session already active");
                m_voiceCallId = callId.empty() ? "default" : callId;
                m_tx.BeginVoice(m_voiceCallId);
                m_voiceActive = true;

                std::ostringstream out;
                out << "{\"type\":\"voiceStarted\",\"id\":" << id
                    << ",\"callId\":\"" << JsonEscape(m_voiceCallId) << "\""
                    << ",\"sampleRate\":8000,\"codec\":\"alaw\"}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "voiceFrame")
            {
                const std::string callId = JsonGetString(line, "callId");
                const long long seq = JsonGetInt(line, "seq", 0);
                const std::string frame = JsonGetString(line, "frame");
                if (frame.empty()) throw std::runtime_error("voiceFrame missing frame");
                const std::vector<uint8_t> alaw = Base64Decode(frame);
                printf("[rx] 收到话音帧 voiceFrame callId=%s seq=%lld bytes=%u\n",
                       (callId.empty() ? m_voiceCallId : callId).c_str(),
                       seq,
                       static_cast<unsigned int>(alaw.size()));
                if (!m_voiceActive) throw std::runtime_error("voice session is not active");
                if (!callId.empty() && callId != m_voiceCallId)
                {
                    throw std::runtime_error("callId mismatch");
                }
                if (static_cast<int>(alaw.size()) != BRIDGE_ALAW_FRAME_BYTES)
                {
                    throw std::runtime_error("voice frame must be 160 bytes (20ms A-law)");
                }
                m_tx.PushAlawFrame(alaw);
                return;
            }

            if (type == "voiceEnd")
            {
                const std::string callId = JsonGetString(line, "callId");
                printf("[rx] 收到话音结束 voiceEnd callId=%s\n",
                       (callId.empty() ? m_voiceCallId : callId).c_str());
                if (!m_voiceActive) throw std::runtime_error("voice session is not active");
                if (!callId.empty() && callId != m_voiceCallId)
                {
                    throw std::runtime_error("callId mismatch");
                }
                const auto result = m_tx.EndVoice();
                m_voiceActive = false;

                std::ostringstream out;
                out << "{\"type\":\"voiceResult\",\"id\":" << id
                    << ",\"ok\":true,\"callId\":\"" << JsonEscape(m_voiceCallId) << "\""
                    << ",\"alawBytes\":" << result.alawBytes
                    << ",\"pcmBytes\":" << result.pcmBytes
                    << ",\"segments\":" << result.segments
                    << ",\"frames\":" << result.frames
                    << ",\"durationMs\":" << result.durationMs << "}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "voiceFile")
            {
                const std::string rawName = JsonGetString(line, "fileName");
                const std::string payload = JsonGetString(line, "payload");
                const std::string fileName = SanitizeFileName(
                    rawName.empty() ? "voice_download.wav" : rawName);
                if (payload.empty())
                {
                    ReplyError(conn, id, "voiceFile payload 为空或不是合法的 Base64 字符串");
                    return;
                }
                std::vector<uint8_t> bytes;
                try
                {
                    bytes = Base64Decode(payload);
                }
                catch (const std::exception&)
                {
                    ReplyError(conn, id, "voiceFile payload 为空或不是合法的 Base64 字符串");
                    return;
                }
                if (bytes.empty())
                {
                    ReplyError(conn, id, "voiceFile payload 解码后为空");
                    return;
                }

                const size_t previewLength = MinValue<size_t>(100, bytes.size());
                const std::string first100Hex = HexDump(bytes.data(), previewLength);
                const std::string first100Ascii = ToAsciiPreview(bytes.data(), previewLength);

                printf("[file] 收到前台话音文件 name=%s bytes=%u\n",
                       fileName.c_str(), static_cast<unsigned int>(bytes.size()));
                printf("[file] 前 %u 字节(HEX): %s\n",
                       static_cast<unsigned int>(previewLength), first100Hex.c_str());
                printf("[file] 前 %u 字节(ASCII): %s\n",
                       static_cast<unsigned int>(previewLength), first100Ascii.c_str());

                std::error_code dirError;
                const std::filesystem::path dir = std::filesystem::u8path(m_voiceDir);
                std::filesystem::create_directories(dir, dirError);
                if (dirError)
                {
                    const std::string message = "创建话音保存目录失败: " + dirError.message();
                    printf("[file] %s\n", message.c_str());
                    ReplyError(conn, id, message);
                    return;
                }
                const std::filesystem::path target = dir / std::filesystem::u8path(fileName);
                std::ofstream output(target, std::ios::binary | std::ios::trunc);
                if (!output)
                {
                    const std::string message = "无法写入话音文件: " + target.u8string();
                    printf("[file] %s\n", message.c_str());
                    ReplyError(conn, id, message);
                    return;
                }
                output.write(reinterpret_cast<const char*>(bytes.data()),
                             static_cast<std::streamsize>(bytes.size()));
                output.close();
                if (!output)
                {
                    const std::string message = "保存话音文件失败: " + target.u8string();
                    printf("[file] %s\n", message.c_str());
                    ReplyError(conn, id, message);
                    return;
                }

                std::error_code absoluteError;
                const std::filesystem::path absolutePath =
                    std::filesystem::absolute(target, absoluteError);
                const std::string savedPath =
                    absoluteError ? target.u8string() : absolutePath.u8string();
                printf("[file] 已保存话音文件 -> %s\n", savedPath.c_str());

                std::ostringstream out;
                out << "{\"type\":\"voiceFileResult\",\"id\":" << id
                    << ",\"ok\":true,\"fileName\":\"" << JsonEscape(fileName)
                    << "\",\"bytes\":" << bytes.size()
                    << ",\"first100Hex\":\"" << first100Hex
                    << "\",\"first100Ascii\":\"" << JsonEscape(first100Ascii)
                    << "\",\"savedPath\":\"" << JsonEscape(savedPath) << "\"}";
                SendLine(conn, out.str());
                return;
            }

            ReplyError(conn, id, "unknown message type: " + type);
        }
        catch (const std::exception& error)
        {
            if (type == "voiceEnd" && JsonGetString(line, "relay") != "group")
            {
                m_voiceActive = false;
                m_tx.AbortVoice();
            }
            ReplyError(conn, id, error.what());
        }
    }

    std::string m_listenHost;
    uint16_t m_listenPort;
    Sender& m_tx;
    std::string m_voiceDir;
    std::string m_radioCode;
    std::string m_radioName;
    bool m_voiceActive = false;
    std::string m_voiceCallId;
    std::string m_relayId;
    int m_relaySeq = 0;
    std::mutex m_clientMutex;
    std::mutex m_sendMutex;
    SOCKET m_clientConn = INVALID_SOCKET;
    SOCKET m_serverSocket = INVALID_SOCKET;
    uint64_t m_voiceCallSeq = 0;
};

// ============================================================
// 命令行参数
// ============================================================

static void PrintUsage(const char* program)
{
    printf(
        "Usage: %s [--fpga-ip IP] [--fpga-port PORT] "
        "[--voice PCM_OR_WAV] "
        "[--listen-host 0.0.0.0] [--listen-port 9100] "
        "[--voice-dir voice_downloads] "
        "[--radio-code 02] [--radio-name 电台2]\n",
        program);
}

int main(int argc, char* argv[])
{
    RadioLog::Init("send.log");
    RADIO_LOG_INFO("main_send starting");

    //SaveConfig();

    std::string fpgaIp = DEFAULT_FPGA_IP;
    uint16_t fpgaPort = DEFAULT_FPGA_PORT;
    std::string voiceFile;
    std::string listenHost = "0.0.0.0";
    uint16_t listenPort = 9100;
    std::string voiceDir = "voice_downloads";
    std::string radioCode = "02";
    std::string radioName = "电台2";

    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];

        if (argument == "--fpga-ip" && i + 1 < argc)
        {
            fpgaIp = argv[++i];
            continue;
        }

        if (
            argument == "--fpga-port" &&
            i + 1 < argc
            )
        {
            const int port =
                std::atoi(argv[++i]);

            if (port <= 0 || port > 65535)
            {
                fprintf(stderr, "invalid FPGA port\n");
                return 1;
            }

            fpgaPort =
                static_cast<uint16_t>(port);
            continue;
        }

        if (
            argument == "--voice" &&
            i + 1 < argc
            )
        {
            voiceFile = argv[++i];
            continue;
        }

        if (
            (argument == "--listen-host" || argument == "--listen-ip") &&
            i + 1 < argc
            )
        {
            listenHost = argv[++i];
            continue;
        }

        if (
            argument == "--listen-port" &&
            i + 1 < argc
            )
        {
            const int port = std::atoi(argv[++i]);

            if (port <= 0 || port > 65535)
            {
                fprintf(stderr, "invalid listen port\n");
                return 1;
            }

            listenPort = static_cast<uint16_t>(port);
            continue;
        }

        if (
            argument == "--voice-dir" &&
            i + 1 < argc
            )
        {
            voiceDir = argv[++i];
            continue;
        }

        if (
            argument == "--radio-code" &&
            i + 1 < argc
            )
        {
            radioCode = argv[++i];
            continue;
        }

        if (
            argument == "--radio-name" &&
            i + 1 < argc
            )
        {
            radioName = argv[++i];
            continue;
        }

        if (
            argument == "--help" ||
            argument == "-h"
            )
        {
            PrintUsage(argv[0]);
            return 0;
        }

        fprintf(
            stderr,
            "unknown argument: %s\n",
            argument.c_str());

        PrintUsage(argv[0]);
        return 1;
    }

    WSADATA wsaData{};

    const int wsaResult =
        WSAStartup(
            MAKEWORD(2, 2),
            &wsaData);

    if (wsaResult != 0)
    {
        fprintf(
            stderr,
            "WSAStartup failed: %d\n",
            wsaResult);
        return 1;
    }

    int exitCode = 0;

    try
    {
        SaveConfig();
        std::string configPath = "./configchan7.txt";

        Sender sender(
            fpgaIp,
            fpgaPort,
            configPath);
        sender.Connect();

        BridgeServer server(
            listenHost,
            listenPort,
            sender,
            voiceDir,
            radioCode,
            radioName);

        try
        {
            server.Bind();
            server.StartAcceptLoop();
        }
        catch (const std::exception& serverError)
        {
            fprintf(
                stderr,
                "bridge server start failed: %s\n",
                serverError.what());
        }

        if (!voiceFile.empty())
        {
            sender.RunVoice(voiceFile);
        }
        else
        {
            server.RunConsoleLoop();
        }
    }
    catch (const std::exception& error)
    {
        fprintf(
            stderr,
            "main_send failed: %s\n",
            error.what());

        exitCode = 1;
    }

    WSACleanup();

    return exitCode;
}
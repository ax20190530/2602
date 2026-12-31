#ifdef SINCGARS_TCP_LAB
#include "test/TcpStation.h"
int main(int argc, char** argv) { return lab::run(argc, argv, false); }
#else
#include <winsock2.h>
#include <ws2tcpip.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
#include<array>
#include <deque>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <cmath>
#include "StationConfigWrite.h"
#include "DataTran.h"
#include "Config.h"

#pragma comment(lib, "Ws2_32.lib")

using namespace ASIP;
#include "RadioLog.h"
#define printf RadioLog::Printf
#define fprintf RadioLog::Fprintf

// ============================================================
// 桥接能力：常量与通用工具（嵌入自 radio_bridge.cpp）
// ============================================================

static constexpr int ALAW_FRAME_BYTES = 160;          // 20ms @ 8k/8bit

static int MinInt(int a, int b)
{
    return a < b ? a : b;
}

static int MaxInt(int a, int b)
{
    return a > b ? a : b;
}

static size_t MinSize(size_t a, size_t b)
{
    return a < b ? a : b;
}

static float MinFloat(float a, float b)
{
    return a < b ? a : b;
}

static float MaxFloat(float a, float b)
{
    return a > b ? a : b;
}



#include "StationBase64.h"

static uint8_t AlawEncodeSample(int16_t pcm)
{
    const int value = static_cast<int>(pcm);
    const int sign = value < 0 ? 0x80 : 0;
    const int mag = MinInt(32767, std::abs(value));
    int exponent;
    int mantissa;
    if (mag < 0x100)
    {
        exponent = 0;
        mantissa = MinInt(15, MaxInt(0, (mag - 8 + 8) / 16));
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
        mantissa = MinInt(15, MaxInt(0, (scaled - 264 + 8) / 16));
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
        const size_t effectiveSize = MinSize(chunkSize, available);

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
            sample = MaxFloat(-1.0f, MinFloat(1.0f, sample));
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

#include "StationJson.h"

#ifndef FPGA_MOCK
#define FPGA_MOCK 0
#endif

static std::string g_voiceOutputPath = "outvoice.wav";
//添加
int m_nSPro_Search_Freq = 0; 

// ============================================================
// 配置
// ============================================================

static uint16_t  sequence = 0;

static constexpr const char* DEFAULT_FPGA_IP = "127.0.0.1";
static constexpr uint16_t DEFAULT_FPGA_PORT = 5001;

static constexpr uint8_t VOICE_END_MARKER[18] =
{
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55,
    0x55, 0xAA, 0xAA, 0x55, 0x55, 0xAA,
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55
};

// FPGA -> 计算机帧头
static constexpr uint8_t FPGA_RX_HEADER[4] =
{
    0xBD, 0x2A, 0x5A, 0x74
};

// 计算机 -> FPGA 帧头
static constexpr uint8_t FPGA_TX_HEADER[4] =
{
    0x7F, 0x7F, 0x7E, 0x7E
};

// 计算机 -> 接收 FPGA
static constexpr uint16_t FPGA_RX_FREQ_SET = 0x0012;
static constexpr uint16_t FPGA_RX_END = 0x0013;

// 当前版本使用 0x0005 时间设置帧
static constexpr uint16_t FPGA_TIME_SET = 0x0005;

// FPGA -> 计算机
static constexpr uint16_t FPGA_RX_EMPTY = 0x0010;
static constexpr uint16_t FPGA_RX_SYNC = 0x0011;
static constexpr uint16_t FPGA_RX_DATA = 0x0012;
static constexpr uint16_t FPGA_RX_END_OUTPUT = 0x0013;
static constexpr uint16_t FPGA_RX_TIME = 0x0014;

static constexpr int RX_CONTROL_FRAME_SIZE = 20;
static constexpr int RX_FRAME_SIZE = 40;
static constexpr int TIME_SET_FRAME_SIZE = 40;  

static constexpr int BUSINESS_HOP_COUNT = 16;
static constexpr int RX_HOP_INTERVAL_US = 9000;

static constexpr int SEARCH_INTERVAL_SECONDS = 2;
static constexpr int SEARCH_LEAD_MS = 0;

static constexpr uint16_t INVALID_FREQ_INDEX = 0xFFFF;

// 原生 DataTran.cpp 中的 ProcessRxSyn 要求 nLen == 20。
// FPGA 协议有效数据为 18 字节，因此补两个 0 字节。
static constexpr int SYNC_ALGORITHM_INPUT_SIZE = 18;
static constexpr int FPGA_PAYLOAD_SIZE = 20;
static constexpr int ALGORITHM_DATA_SIZE = 18;

static constexpr int HOP_EARLY_TOLERANCE_US = 1500;
static constexpr int HOP_LATE_TOLERANCE_US = 4000;

static constexpr int RX_IDLE_END_TIMEOUT_MS = 800;
static constexpr int RX_END_RESPONSE_TIMEOUT_MS = 200;
static constexpr int RX_SOCKET_POLL_TIMEOUT_MS = 5;



// ============================================================
// 全局 Ctrl+C 标志
// ============================================================

static std::atomic<bool> g_interrupted{ false };

static BOOL WINAPI ConsoleHandler(DWORD signal)
{
    if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT || signal == CTRL_CLOSE_EVENT)
    {
        g_interrupted.store(true);
        return TRUE;
    }

    return FALSE;
}

// ============================================================
// 基础工具
// ============================================================

static uint16_t ReadU16BE(const uint8_t* data)
{
    //把输入数据流前2字节按照大端模式拼接
    //return (static_cast<uint16_t>(data[0]) << 8) | static_cast<uint16_t>(data[1]);
    return ((uint16_t)(data[0]) << 8) | (uint16_t)(data[1]);
}

static uint32_t ReadU32BE(const uint8_t* data)
{
    //把输入数据流前4字节按照大端模式拼接
    return (static_cast<uint32_t>(data[0]) << 24) |
        (static_cast<uint32_t>(data[1]) << 16) |
        (static_cast<uint32_t>(data[2]) << 8) |
        static_cast<uint32_t>(data[3]);
}

static void WriteU16BE(uint8_t* data, uint16_t value)
{
    data[0] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[1] = static_cast<uint8_t>(value & 0xFF);
}

static void WriteWavLe16(uint8_t* data, uint16_t value)
{
    data[0] = static_cast<uint8_t>(value & 0xFF);
    data[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

static void WriteWavLe32(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>(value & 0xFF);
    data[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[2] = static_cast<uint8_t>((value >> 16) & 0xFF);
    data[3] = static_cast<uint8_t>((value >> 24) & 0xFF);
}

static void WriteVoiceWavFile(
    const std::string& path,
    const std::vector<uint8_t>& pcm)
{
    if (path.empty())
    {
        return;
    }

    std::ofstream output(
        path,
        std::ios::binary | std::ios::trunc);

    if (!output)
    {
        fprintf(
            stderr,
            "cannot write voice WAV: %s\n",
            path.c_str());
        return;
    }

    uint8_t header[44]{};

    std::memcpy(header, "RIFF", 4);
    WriteWavLe32(
        header + 4,
        static_cast<uint32_t>(36 + pcm.size()));

    std::memcpy(header + 8, "WAVE", 4);
    std::memcpy(header + 12, "fmt ", 4);
    WriteWavLe32(header + 16, 16);
    WriteWavLe16(header + 20, 1);       // PCM
    WriteWavLe16(header + 22, 1);       // mono
    WriteWavLe32(header + 24, 8000);    // 8 kHz
    WriteWavLe32(header + 28, 16000);   // 8k * 16bit * mono
    WriteWavLe16(header + 32, 2);       // block align
    WriteWavLe16(header + 34, 16);      // bits per sample
    std::memcpy(header + 36, "data", 4);
    WriteWavLe32(
        header + 40,
        static_cast<uint32_t>(pcm.size()));

    output.write(
        reinterpret_cast<const char*>(header),
        sizeof(header));

    if (!pcm.empty())
    {
        output.write(
            reinterpret_cast<const char*>(pcm.data()),
            static_cast<std::streamsize>(pcm.size()));
    }
}

static std::vector<uint8_t> BuildVoiceWavBytes(
    const std::vector<uint8_t>& pcm)
{
    std::vector<uint8_t> wav(44 + pcm.size());
    uint8_t* header = wav.data();

    std::memcpy(header, "RIFF", 4);
    WriteWavLe32(
        header + 4,
        static_cast<uint32_t>(36 + pcm.size()));

    std::memcpy(header + 8, "WAVE", 4);
    std::memcpy(header + 12, "fmt ", 4);
    WriteWavLe32(header + 16, 16);
    WriteWavLe16(header + 20, 1);       // PCM
    WriteWavLe16(header + 22, 1);       // mono
    WriteWavLe32(header + 24, 8000);    // 8 kHz
    WriteWavLe32(header + 28, 16000);   // 8k * 16bit * mono
    WriteWavLe16(header + 32, 2);       // block align
    WriteWavLe16(header + 34, 16);      // bits per sample
    std::memcpy(header + 36, "data", 4);
    WriteWavLe32(
        header + 40,
        static_cast<uint32_t>(pcm.size()));

    if (!pcm.empty())
    {
        std::memcpy(header + 44, pcm.data(), pcm.size());
    }

    return wav;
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
// FPGA 协议时间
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

static TimePoint MakeUtcTime(
    int year,
    int month,
    int day,
    int hour,
    int minute,
    int second,
    int millisecond,
    int microsecond)
{
    std::tm value{};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    value.tm_hour = hour;
    value.tm_min = minute;
    value.tm_sec = second;
    value.tm_isdst = 0;

    const __time64_t seconds = _mkgmtime64(&value);

    if (seconds == -1)
    {
        throw std::runtime_error(
            "failed to construct UTC time");
    }

    TimePoint result =
        std::chrono::system_clock::from_time_t(
            static_cast<std::time_t>(seconds));

    result += std::chrono::milliseconds(millisecond);
    result += std::chrono::microseconds(microsecond);

    return result;
}

static void EncodeTime(
    uint8_t* output,
    TimePoint value)
{
    const auto epoch =
        std::chrono::time_point_cast<
        std::chrono::microseconds
        >(value);

    const auto remainder =
        epoch.time_since_epoch()
        % std::chrono::seconds(1);

    const auto totalMicroseconds =
        remainder.count();

    const int millisecond =
        static_cast<int>(totalMicroseconds / 1000);

    // FPGA 时间统一只保留毫秒，微秒部分为 000。
    const int microsecond = 0;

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

static TimePoint DecodeTime(const uint8_t* frame)
{
    const uint32_t calendar =
        ReadU32BE(frame + 8);

    const uint32_t subsecond =
        ReadU32BE(frame + 12);

    const int year =
        2000 + static_cast<int>((calendar >> 26) & 0x3F);

    const int month =
        static_cast<int>((calendar >> 22) & 0x0F);

    const int day =
        static_cast<int>((calendar >> 17) & 0x1F);

    const int hour =
        static_cast<int>((calendar >> 12) & 0x1F);

    const int minute =
        static_cast<int>((calendar >> 6) & 0x3F);

    const int second =
        static_cast<int>(calendar & 0x3F);

    const int millisecond =
        static_cast<int>((subsecond >> 10) & 0x3FF);

    const int microsecond =
        static_cast<int>(subsecond & 0x3FF);
const int rawMillisecond =
    static_cast<int>((subsecond >> 10) & 0x3FF);

const int rawMicrosecond =
    static_cast<int>(subsecond & 0x3FF);

// 将 FPGA 时间向上取整到毫秒。
// 例如 805502 us -> 806000 us；若已是整毫秒则保持不变。
const int totalMicroseconds =
    rawMillisecond * 1000 + rawMicrosecond;

const int roundedMilliseconds =
    (totalMicroseconds + 999) / 1000;

TimePoint result = MakeUtcTime(
    year,
    month,
    day,
    hour,
    minute,
    second,
    0,
    0);

return result + std::chrono::milliseconds(roundedMilliseconds);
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

        const std::string port =
            std::to_string(m_port);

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
                m_ip + ":" + std::to_string(m_port));
        }

        m_socket = connectedSocket;

        // 设置接收超时，便于 Ctrl+C 后退出接收线程。
        DWORD timeoutMs = RX_SOCKET_POLL_TIMEOUT_MS;

        setsockopt(
            m_socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            reinterpret_cast<const char*>(&timeoutMs),
            sizeof(timeoutMs));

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
        std::lock_guard<std::mutex> lock(m_sendMutex);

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

    int Receive(
        uint8_t* buffer,
        int capacity)
    {
        if (m_socket == INVALID_SOCKET)
        {
            return -1;
        }

        const int ret =
            recv(
                m_socket,
                reinterpret_cast<char*>(buffer),
                capacity,
                0);

        if (ret == SOCKET_ERROR)
        {
            const int error = WSAGetLastError();

            if (
                error == WSAETIMEDOUT ||
                error == WSAEINTR
                )
            {
                return 0;
            }

            return -1;
        }

        if (ret == 0)
        {
            return -1;
        }

        return ret;
    }

    void Close()
    {
        std::lock_guard<std::mutex> lock(m_sendMutex);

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
    std::mutex m_sendMutex;
};

// ============================================================
// FPGA 协议封装
// ============================================================

class FpgaProtocol
{
public:
    static std::vector<uint8_t> BuildTimeSetFrame(uint16_t sequence, TimePoint time, uint32_t setMode)
    {
        std::vector<uint8_t> frame(TIME_SET_FRAME_SIZE, 0);
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));

        WriteU16BE(frame.data() + 4, FPGA_TIME_SET);
        WriteU16BE(frame.data() + 6, sequence);
        EncodeTime(frame.data() + 8, time);

        // 1：人工设置，优先级最高
        // 2：系统设置，优先级低于 GPS
        WriteU32BE(frame.data() + 16, setMode);

        return frame;
    }

    static std::vector<uint8_t> BuildFrequencyFrame(uint16_t sequence, uint32_t frequencyKHz, TimePoint executeTime)
    {
        std::vector<uint8_t> frame(RX_CONTROL_FRAME_SIZE, 0);
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));

        WriteU16BE(frame.data() + 4, FPGA_RX_FREQ_SET);
        WriteU16BE(frame.data() + 6, sequence);
        EncodeTime(frame.data() + 8, executeTime);
        WriteU32BE(frame.data() + 16, FrequencyKHzToWord(frequencyKHz));

        return frame;
    }

    static std::vector<uint8_t> BuildSearchFrame(uint16_t sequence, uint32_t frequencyKHz, TimePoint executeTime)
    {
        std::vector<uint8_t> frame(RX_CONTROL_FRAME_SIZE, 0);
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));

        WriteU16BE(frame.data() + 4, 0x0016);
        WriteU16BE(frame.data() + 6, sequence);
        EncodeTime(frame.data() + 8, executeTime);
        WriteU32BE(frame.data() + 16, FrequencyKHzToWord(frequencyKHz));

        return frame;
    }


    static std::vector<uint8_t> BuildEndFrame(uint16_t sequence)
    {
        std::vector<uint8_t> frame(RX_CONTROL_FRAME_SIZE, 0);
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));

        WriteU16BE(frame.data() + 4, FPGA_RX_END);
        WriteU16BE(frame.data() + 6, sequence);

        return frame;
    }

    static uint32_t FrequencyKHzToWord(uint32_t frequencyKHz)
    {
        // frequency_word = frequency_hz * 2^32 / 200000000
        // 算法 nFreq 当前按 kHz 处理。
        const uint64_t frequencyHz = static_cast<uint64_t>(frequencyKHz) * 1000ULL;
        const uint64_t word = frequencyHz * (1ULL << 32) / 200000000ULL;
        return static_cast<uint32_t>(word & 0xFFFFFFFFULL);
    }

    static std::vector<uint8_t> ExtractPayload18(const uint8_t* frame)
    {
        //输出144bit有效数据
        if (frame == nullptr)
        {
            throw std::runtime_error("null FPGA frame");
        }

        // FPGA 数据字段为 frame[20..39]，共 20 字节。
        // 协议格式：
        //   前 6 bit  : 前导
        //   中间 144 bit：有效数据
        //   后 10 bit : 尾部
        // 去除前 6 bit 后，将中间 144 bit 转成 18 字节。
        std::vector<uint8_t> result(ALGORITHM_DATA_SIZE, 0);  //ALGORITHM_DATA_SIZE=18
        int outputBit = 0;

        for (int inputBit = 6; inputBit < 6 + 144; ++inputBit)
        {
            //跳过前6bit数据
            const int sourceByte = 20 + inputBit / 8;
            const int sourceBit = 7 - (inputBit % 8);
            const uint8_t bit = static_cast<uint8_t>((frame[sourceByte] >> sourceBit) & 0x01);

            if (bit != 0)
            {
                const int outputByte = outputBit / 8;
                const int outputBitInByte = 7 - (outputBit % 8);
                result[outputByte] |= static_cast<uint8_t>(1U << outputBitInByte);
            }

            ++outputBit;
        }

        return result;
    }

    static std::array<uint8_t, SYNC_ALGORITHM_INPUT_SIZE> BuildSyncAlgorithmInput(const uint8_t* frame)
    {
        std::array<uint8_t, SYNC_ALGORITHM_INPUT_SIZE> result{};  //SYNC_ALGORITHM_INPUT_SIZE=18
        const std::vector<uint8_t> payload = ExtractPayload18(frame);
        std::memcpy(result.data(), payload.data(), payload.size());

        return result;
    }
};

static bool IsDirtyAlgorithmPayload(const uint8_t* data, size_t length, int* ffCount = nullptr)
{
    static constexpr size_t CHECK_BYTE_COUNT = 5;
    static constexpr int DIRTY_FF_THRESHOLD = 2;

    if (ffCount != nullptr)
    {
        *ffCount = 0;
    }

    if (data == nullptr || length < CHECK_BYTE_COUNT)
    {
        // 数据长度不足，不按 FF 脏数据规则判断。
        return false;
    }

    int count = 0;

    for (size_t i = 0; i < CHECK_BYTE_COUNT; ++i)
    {
        if (data[i] == 0xFF)
        {
            ++count;
        }
    }

    if (ffCount != nullptr)
    {
        *ffCount = count;
    }

    return count >= DIRTY_FF_THRESHOLD;
}

// ============================================================
// 接收状态
// ============================================================

enum class RxStage
{
    Searching,  //0
    Correlating,  //1
    WaitingFirstBusiness,  //2
    Streaming,  //3
    WaitingEnd  //4
};


static const char* StageName(RxStage stage)
{
    switch (stage)
    {
    case RxStage::Searching:
        return "SEARCHING";

    case RxStage::Correlating:
        return "CORRELATING";

    case RxStage::WaitingFirstBusiness:
        return "WAITING_FIRST_BUSINESS";

    case RxStage::Streaming:
        return "STREAMING";

    case RxStage::WaitingEnd:
        return "WAITING_END";

    default:
        return "UNKNOWN";
    }
}

struct ExpectedBusinessHop
{
    uint16_t index = INVALID_FREQ_INDEX;
    uint32_t frequencyKHz = 0;
    uint32_t frequencyWord = 0;
    TimePoint executeTime{};
};
// ============================================================
// 接收端主类
// ============================================================

class BridgeServer;

#include "StationProtocol.h"

// CVSD decoder output: big-endian PCM16. Preserve split samples across drain calls.
typedef void (*VoiceFrameEmitFn)(const uint8_t* frame, void* context);

class VoiceFrames {
    std::vector<uint8_t> remaining;
public:
    void append(const uint8_t* pcm, size_t size, VoiceFrameEmitFn emit, void* context) {
        remaining.insert(remaining.end(),pcm,pcm+size);
        size_t i=0;
        for (; i+320<=remaining.size(); i+=320) {
            uint8_t frame[160];
            for (size_t k=0;k<160;k++) {
                unsigned sample = (remaining[i+2*k]<<8) | remaining[i+2*k+1];
                frame[k]=AlawEncodeSample(static_cast<int16_t>(sample));
            }
            emit(frame, context);
        }
        remaining.erase(remaining.begin(),remaining.begin()+i);
    }
    void finish(VoiceFrameEmitFn emit, void* context) {
        if (remaining.size()>=2) {
            uint8_t silence[320]={};
            append(silence,320-remaining.size(),emit,context);
        }
        remaining.clear();
    }
};


class Receiver
{
public:
    Receiver(std::string ip, uint16_t port): m_fpga(std::move(ip),port),
            m_stop(false),
            m_stage(RxStage::Searching),
            m_sequence(0),
            m_nextPrefetchBusinessTime{},
            m_lastAcceptedBusinessTime{},
            m_lastAcceptedFrequencyWord(0),
            m_lastAcceptedFrameSequence(0),
            m_lastFpgaDataAt{},
            m_idleEndTimeoutArmed(false)
    {
    }

    ~Receiver()
    {
        Stop();
    }

    void Start()
    {
        m_fpga.Connect();

        if (!g_voiceOutputPath.empty())
        {
            m_voicePcm.clear();
            m_voiceBytesSinceWrite = 0;
            m_voiceEmptyDrainLogs = 0;
            m_voiceComplete.store(false);
        }
        m_decodedPayload.clear();

        // 启动时向 FPGA 发送当前 UTC 时间。
        SendTimeSet("startup");

        m_stage.store(RxStage::Searching);
        m_stop.store(false);

        m_receiveThread = std::thread(&Receiver::ReceiveWorker, this);
        m_searchThread = std::thread(&Receiver::SearchWorker, this);
        printf("receiver started\n");
    }

    void Stop()
    {
        const bool wasStopped = m_stop.exchange(true);

        (void)wasStopped;

        m_fpga.Close();

        if (m_receiveThread.joinable() && m_receiveThread.get_id() != std::this_thread::get_id())
        {
            m_receiveThread.join();
        }

        if (m_searchThread.joinable() && m_searchThread.get_id() != std::this_thread::get_id())
        {
            m_searchThread.join();
        }

        m_decodedPayload.clear();

        if (!g_voiceOutputPath.empty() && !m_voicePcm.empty())
        {
            WriteVoiceWavFile(g_voiceOutputPath, m_voicePcm);
        }

        printf("receiver stopped\n");
    }

    bool IsStopped() const
    {
        return m_stop.load();
    }

    bool IsVoiceComplete() const
    {
        return m_voiceComplete.load();  //多线下拿到最新的变量值
    }

    bool IsConfigured()
    {
        std::lock_guard<std::mutex> guard(m_cycleMutex);
        return !IsStopped() && m_active.revision > 0 && IsFpgaConnected();
    }

    int Configure(const StationRadioConfig& cfg, const StationConfig& requested)
    {
        std::lock_guard<std::mutex> guard(m_cycleMutex);
        if (IsStopped() || !IsFpgaConnected()) throw std::runtime_error("FPGA disconnected");
        if (m_stage.load()!=RxStage::Searching) throw std::runtime_error("RX busy");
        std::lock_guard<std::mutex> lock(m_algorithmMutex);
        m_active = {};
        ++m_generation;
        m_nSPro_Search_Freq = 0;
        m_audio = VoiceFrames{};
        m_rxCall.clear();
        m_decodedPayload.clear();
        ClearBusinessTracking();
        StationRadioConfig local = cfg;
        int rc;
        {
            STATION_CONFIG_LOCK();
            rc = ASIP::SaveConfig(&local, 1);
        }
        if (rc == ASIP_SAVE_CONFIG_OK && !IsStopped() && IsFpgaConnected())
        {
            m_active = requested;
        }
        return rc;
    }

    bool IsFpgaConnected() const
    {
        return m_fpga.IsConnected();
    }

    void SetExitOnVoice(bool value)
    {
        m_exitOnVoice = value;
    }

    void SetBridgeServer(BridgeServer* bridge)
    {
        m_bridge = bridge;
    }

    void Publish(const std::string& line);

private:
    uint16_t NextSequence()
    {
        std::lock_guard<std::mutex> lock(m_sequenceMutex);
        const uint16_t value = static_cast<uint16_t>(m_sequence & 0xFFFFU);
        m_sequence = (m_sequence + 1U) & 0xFFFFFFFFU;

        return value;
    }

    int InitRx()
    {
        int rc;
        {
            STATION_CONFIG_LOCK();
            rc = ASIP::InitRx();
        }
        if (rc != ASIP_INIT_OK) {
            m_active = {};
            Publish("{\"type\":\"configurationLost\",\"role\":\"recv\"}");
            throw std::runtime_error("InitRx failed: " + std::to_string(rc));
        }
        return rc;
    }

    RxFreqOut GetSearchFrequency()
    {
        return ASIP::GetSearchSynFreq();
    }

    int GetHopIndex()
    {
        return ASIP::GetRxHopNumber();
    }

    RxFreqOut ProcessSync(uint8_t* data, int length)
    {
        return ASIP::ProcessRxSyn(data, length);
    }

    RxFreqOut GetBusinessFrequency()
    {
        return ASIP::GetRxDataFreq();
    }

    int ProcessData(uint8_t* data, int length)
    {
        return ASIP::ProcessRxData(data, length);
    }

    static int64_t TimeDifferenceUs(TimePoint left, TimePoint right)
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(left - right).count();
    }

    static bool IsWithinExpectedHopWindow(TimePoint receivedTime, const ExpectedBusinessHop& expected)
    {
        const int64_t differenceUs = TimeDifferenceUs(receivedTime, expected.executeTime);

        return differenceUs >= -static_cast<int64_t>(HOP_EARLY_TOLERANCE_US)
                && differenceUs <= static_cast<int64_t>(HOP_LATE_TOLERANCE_US);
    }

    static bool IsAfterExpectedHopWindow(TimePoint receivedTime, const ExpectedBusinessHop& expected)
    {
        return TimeDifferenceUs(receivedTime, expected.executeTime)
                > static_cast<int64_t>(HOP_LATE_TOLERANCE_US);
    }

    static ExpectedBusinessHop MakeExpectedBusinessHop(const RxFreqOut& frequency, TimePoint executeTime)
    {
        if (frequency.bFind == 0 || frequency.index == INVALID_FREQ_INDEX || frequency.nFreq == 0)
        {
            throw std::runtime_error("invalid expected business frequency");
        }

        ExpectedBusinessHop result{};
        result.index = frequency.index;
        result.frequencyKHz = frequency.nFreq;
        result.frequencyWord = FpgaProtocol::FrequencyKHzToWord(frequency.nFreq);
        result.executeTime = executeTime;

        return result;
    }

    void ClearBusinessTracking()
    {
        m_expectedBusinessHops.clear();
        m_nextPrefetchBusinessTime = TimePoint{};
        m_lastAcceptedBusinessTime = TimePoint{};
        m_lastAcceptedFrequencyWord = 0;
        m_lastAcceptedFrameSequence = 0;
        m_idleEndTimeoutArmed = false;
        m_lastFpgaDataAt = std::chrono::steady_clock::time_point{};
    }

    void AddInitialBusinessHopPlan(const std::vector<RxFreqOut>& frequencies, TimePoint firstBusinessTime)
    {
        if (frequencies.size()!= BUSINESS_HOP_COUNT)
        {
            throw std::runtime_error("invalid initial business hop count");
        }

        m_expectedBusinessHops.clear();

        for (int i = 0; i < BUSINESS_HOP_COUNT; ++i)
        {
            const TimePoint executeTime = firstBusinessTime + std::chrono::microseconds(i * RX_HOP_INTERVAL_US);
            const ExpectedBusinessHop expected = MakeExpectedBusinessHop(frequencies[i], executeTime);
            m_expectedBusinessHops.push_back(expected);

            printf("armed business hop: position=%d/%d freq=%uKHz execute=%s\n",
                    i + 1,
                    BUSINESS_HOP_COUNT,
                    static_cast<unsigned int>(expected.frequencyKHz),
                    FormatTime(expected.executeTime).c_str());
        }
    }

    void SendEndAndWaitResponse(const char* reason)
    {
        FinalizeReceivedPayload();

        const RxStage currentStage = m_stage.load();

        if (currentStage == RxStage::WaitingEnd || currentStage == RxStage::Searching)
        {
            return;
        }
        printf("business receive completed: %s\n", reason);

        ClearBusinessTracking();

        m_stage.store(RxStage::WaitingEnd);
        m_waitingEndAt = std::chrono::steady_clock::now();

        SendEndFrame();

        // 接收结束后重新下发最新 UTC 时间，供下一轮接收/跳频使用。
        //SendTimeSet("after receive");
    }

    void ReceiveWorker()
    {
        std::vector<uint8_t> pending;
        pending.reserve(8192);
        uint64_t generation = 0;

        uint8_t receiveBuffer[4096]{};

        while (!m_stop.load())
        {
            const auto before = m_generation.load();
            const int received = m_fpga.Receive(receiveBuffer, static_cast<int>(sizeof(receiveBuffer)));

            std::lock_guard<std::mutex> guard(m_cycleMutex);
            if (generation != m_generation) {
                pending.clear();
                generation = m_generation.load();
                if (received >= 0 && before != generation) continue;
            }
            if (received >= 0 && !m_active.revision) continue;
            if (received == 0)
            {
                CheckFpgaDataIdleTimeout();
                continue;
            }

            if (received < 0)
            {
                if (!m_stop.load())
                {
                    fprintf(stderr, "TCP receive failed or connection closed\n");
                    m_stop.store(true);
                    Publish("{\"type\":\"configurationLost\",\"role\":\"recv\"}");
                }

                break;
            }

            pending.insert(pending.end(), receiveBuffer, receiveBuffer + received);
            ParsePendingFrames(pending);
        }
    }

    void ParsePendingFrames(std::vector<uint8_t>& pending)
    {
        //只要不触发停止，就可以持续接收信号
        while (!m_stop.load())
        {
            if (pending.size() < 4)
            {
                //printf("数据不足");
                return;  //数据不足4字节太少
            }

            size_t headerPosition = FindRxHeader(pending);  //若找到，返回帧头的位置索引

            if (headerPosition == std::string::npos)
            {
                // 只保留最后 3 字节，防止帧头跨 TCP 数据包。
                if (pending.size() > 3)
                {
                    pending.erase(pending.begin(), pending.end() - 3);
                }
                return;
            }

            if (headerPosition > 0)
            {
                //删除帧头前的无效数据
                pending.erase(pending.begin(), pending.begin() + headerPosition);
            }

            if (pending.size() < RX_FRAME_SIZE)
            {
                //RX_FRAME_SIZE = 40，小于
                return;
            }

            std::array<uint8_t, RX_FRAME_SIZE> frame{}; //frame是char[40]，且初始化清零
            std::copy_n(pending.begin(), RX_FRAME_SIZE, frame.begin());
            pending.erase(pending.begin(), pending.begin() + RX_FRAME_SIZE);  //把已经copy的数据内容从缓冲区中删除
            HandleFrame(frame.data());  //对FPGA送来的数据进行后续处理
        }
    }

    static size_t FindRxHeader(const std::vector<uint8_t>& data)
    {
        //FPGA->计算机 帧头固定4bit内容，FPGA_RX_HEADER是char[4]
        for (size_t i = 0; i + sizeof(FPGA_RX_HEADER) <= data.size(); ++i)
        {
            if (data[i] == FPGA_RX_HEADER[0] && data[i + 1] == FPGA_RX_HEADER[1] &&
                data[i + 2] == FPGA_RX_HEADER[2] && data[i + 3] == FPGA_RX_HEADER[3])
            {
                return i;
            }
        }

        return std::string::npos;  //-1
    }

    void SearchWorker()
    {
        //功能：从S程序获取新的搜索频率
        auto nextSearch = std::chrono::steady_clock::now();

        while (!m_stop.load())
        {
            const auto now = std::chrono::steady_clock::now();

            if (now < nextSearch)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            std::lock_guard<std::mutex> guard(m_cycleMutex);
            if (!m_active.revision) {
                nextSearch = now + std::chrono::milliseconds(50);
                continue;
            }
            nextSearch = now + std::chrono::seconds(SEARCH_INTERVAL_SECONDS);

            if (m_stage.load() != RxStage::Searching)
            {
                continue;
            }

            try
            {
                RxFreqOut frequency;

                std::lock_guard<std::mutex> lock(m_algorithmMutex);
                InitRx();
                frequency =  GetSearchFrequency();
                const uint32_t frequencyWord = FpgaProtocol::FrequencyKHzToWord(frequency.nFreq);
                m_nSPro_Search_Freq = frequency.nFreq;  //保存S程序当前的搜索频率

                if (frequency.bFind == 0 || frequency.index == INVALID_FREQ_INDEX || frequency.nFreq == 0)
                {
                    fprintf(stderr, "invalid search frequency: find=%u freq=%u\n",
                        static_cast<unsigned int>(frequency.bFind),
                        static_cast<unsigned int>(frequency.nFreq));

                    continue;
                }

                const TimePoint executeTime = CurrentUtc() + std::chrono::milliseconds(SEARCH_LEAD_MS);
#if FPGA_MOCK
                const std::vector<uint8_t> frame = FpgaProtocol::BuildSearchFrame(
                                                                    NextSequence(),
                                                                    frequency.nFreq,
                                                                    executeTime);
#else
                const std::vector<uint8_t> frame = FpgaProtocol::BuildFrequencyFrame(
                    NextSequence(),
                    frequency.nFreq,
                    executeTime);
#endif
                m_fpga.SendAll(frame.data(), frame.size());

                printf("Change Search Freq: Seq=%u Freq=%uKHz FreqWord=%x Execute=%s\n",
                    static_cast<unsigned int>(ReadU16BE(frame.data() + 6)),
                    static_cast<unsigned int>(frequency.nFreq),
                    frequencyWord,
                    FormatTime(executeTime).c_str());
            }
            catch (const std::exception& error)
            {
                fprintf(stderr, "search worker failed: %s\n", error.what());
                if (!m_active.revision) continue;
                Publish("{\"type\":\"configurationLost\",\"role\":\"recv\"}");
                m_stop.store(true);
                m_fpga.Close();
                break;
            }
        }
    }

    void HandleFrame(const uint8_t* frame)
    {
        const uint16_t frameType = ReadU16BE(frame + 4);
        const uint16_t sequence = ReadU16BE(frame + 6);
        const uint32_t frequencyWord = ReadU32BE(frame + 16);
        uint32_t RDataFreq = frequencyWord / (1ULL << 32) * 200000000 / 1000;  //当前数据的接收频率KHz
        //const uint64_t word = frequencyHz * (1ULL << 32) / FREQUENCY_REFERENCE_HZ;

        //printf("frameType=%u\n", frameType);  //打印接收数据帧的类型
        switch (frameType)
        {
        case FPGA_RX_SYNC:  //17
            HandleSyncFrame(frame);
            break;

        case FPGA_RX_DATA:  //18
            HandleDataFrame(frame);
            break;

        case FPGA_RX_END_OUTPUT:  //19
            HandleEndResponse(frame);
            break;

        case FPGA_RX_EMPTY:  //16
        case FPGA_RX_TIME:  //20
            // 空帧和时间回送帧当前不参与业务处理。
            break;

        default:
            fprintf(stderr, "unknown FPGA frame type=0x%04X\n", static_cast<unsigned int>(frameType));
            break;
        }
    }

    void HandleSyncFrame(const uint8_t* frame)
    {
        //m_stage 表示当前接收机的状态
        if (m_stage.load()!= RxStage::Searching)
        {
            printf("sync frame ignored, current stage=%s\n", StageName(m_stage.load()));
            return;
        }

        m_stage.store(RxStage::Correlating);  //进入此处，直接将接收机状态修改为'相关'

        try
        {
            const uint16_t syncSequence = ReadU16BE(frame + 6);
            const TimePoint syncTime = DecodeTime(frame);
            const uint32_t RfrequencyWord = ReadU32BE(frame + 16);  //当前接收数据对应的频率字

            const auto syncInput = FpgaProtocol::BuildSyncAlgorithmInput(frame);
            //把原始帧封装成同步算法需要的输入格式

            RxFreqOut correlation{};
            std::vector<RxFreqOut> frequencies;
            int hopNumber = -1;

            {
                std::lock_guard<std::mutex> lock(m_algorithmMutex);
                //lock_guard 作用域结束自动释放互斥锁，防止多线程竞争修改成员变量

                uint64_t SProFreqWord = m_nSPro_Search_Freq * 1000ULL * (1ULL << 32) / 200000000ULL;
                //将当前S程序的搜索频率转换成频率字

                if (RfrequencyWord == SProFreqWord)
                {
                    correlation = ProcessSync(const_cast<uint8_t*>(syncInput.data()), SYNC_ALGORITHM_INPUT_SIZE);
                    printf("ProcessRxSyn: RDataFreqWord:%x Seq=%u Find=%u Freq=%u SProFreqWord=%llx\n",
                        RfrequencyWord,
                        static_cast<unsigned int>(syncSequence),
                        static_cast<unsigned int>(correlation.bFind),
                        static_cast<unsigned int>(correlation.nFreq),
                        SProFreqWord);
                }
                else
                {
                    correlation.bFind = 0;
                }
                
                if (correlation.bFind != 1)
                {
                    m_stage.store(RxStage::Searching);  //同步失败，则将接收机切回'搜索'状态
                    printf("synchronization failed, return to SEARCHING! RDataFreqWord:%x SProFreqWord=%llx m_stage = %d\n", 
                        RfrequencyWord,
                        SProFreqWord,
                        static_cast<int>(m_stage.load()));
                    return;
                }

                m_stage.store(RxStage::Correlating);  //进入此处，直接将接收机状态修改为'相关'
                frequencies = GetBusinessFrequencyBatchLocked();  //同步成功则取获取整组业务频点序列
                hopNumber = GetHopIndex();
                printf("ProcessRxSyn: hopNumber=%d, syncSequence=%u\n", hopNumber, static_cast<unsigned int>(syncSequence));
            }

            if (hopNumber < 0 || hopNumber >= BUSINESS_HOP_COUNT)
            {
                throw std::runtime_error("invalid synchronized hop number: " + std::to_string(hopNumber));
            }

            const int hopCountToFirstBusiness = BUSINESS_HOP_COUNT - hopNumber;
            const TimePoint firstBusinessTime = syncTime + std::chrono::microseconds((hopCountToFirstBusiness) * RX_HOP_INTERVAL_US);
            printf("synchronization succeeded:  syncSeq=%u hopNumber=%d syncTime=%s firstBusinessTime=%s\n",
                    static_cast<unsigned int>(syncSequence),
                    hopNumber,
                    FormatTime(syncTime).c_str(),
                    FormatTime(firstBusinessTime).c_str());

            /* 先保存完整的 FPGA 接收跳频计划。
             * 后续只有匹配队列首项的数据帧，才能进入 ProcessRxData。*/
            ClearBusinessTracking();
            AddInitialBusinessHopPlan(frequencies, firstBusinessTime);

            /* 初始 16 个频点为业务 FH 第 17 至 32 帧。 */
            SendBusinessFrequencyBatch(frequencies, firstBusinessTime, "initial business");

            /* 首次 ProcessRxData() 成功后，GetRxDataFreq() 得到的
             * 新频点对应业务 FH 第 33 帧。*/
            m_nextPrefetchBusinessTime = firstBusinessTime + std::chrono::microseconds(BUSINESS_HOP_COUNT * RX_HOP_INTERVAL_US);

            printf("waiting first business hop: expectedWord=0x%08X expectedTime=%s\n",
                static_cast<unsigned int>(m_expectedBusinessHops.front().frequencyWord),
                FormatTime(m_expectedBusinessHops.front().executeTime).c_str());

            /* 同步成功后，FPGA 可能仍驻留在同步搜索频点。
             * 此阶段的所有不匹配数据都必须丢弃。*/
            m_stage.store(RxStage::WaitingFirstBusiness);
        }
        catch (const std::exception& error)
        {
            fprintf(stderr, "sync handling failed: %s\n", error.what());
            ClearBusinessTracking();
            m_waitingEndAt = {};
            m_stage.store(RxStage::Searching);
        }
    }

    std::vector<RxFreqOut> GetBusinessFrequencyBatchLocked()
    {
        std::vector<RxFreqOut> frequencies;

        frequencies.reserve(BUSINESS_HOP_COUNT);

        for (
            int i = 0;
            i < BUSINESS_HOP_COUNT;
            ++i
            )
        {
            const RxFreqOut frequency =
                GetBusinessFrequency();

            if (
                frequency.bFind == 0 ||
                frequency.index == INVALID_FREQ_INDEX ||
                frequency.nFreq == 0
                )
            {
                throw std::runtime_error(
                    "invalid business frequency at position " +
                    std::to_string(i + 1) +
                    ": find=" +
                    std::to_string(
                        static_cast<unsigned int>(
                            frequency.bFind)) +
                    " index=0x" +
                    std::to_string(
                        static_cast<unsigned int>(
                            frequency.index)) +
                    " freq=" +
                    std::to_string(
                        static_cast<unsigned int>(
                            frequency.nFreq)));
            }

            frequencies.push_back(frequency);
        }

        return frequencies;
    }

    void SendBusinessFrequencyBatch(
        const std::vector<RxFreqOut>& frequencies,
        TimePoint firstBusinessTime,
        const char* batchName)
    {
        if (
            frequencies.size()
            != BUSINESS_HOP_COUNT
            )
        {
            throw std::runtime_error(
                "invalid business frequency batch count");
        }

        std::vector<uint8_t> batch;

        batch.reserve(
            BUSINESS_HOP_COUNT
            * RX_CONTROL_FRAME_SIZE);

        for (
            int i = 0;
            i < BUSINESS_HOP_COUNT;
            ++i
            )
        {
            const TimePoint executeTime =
                firstBusinessTime +
                std::chrono::microseconds(
                    i * RX_HOP_INTERVAL_US);

            const std::vector<uint8_t> frequencyFrame =
                FpgaProtocol::BuildFrequencyFrame(
                    NextSequence(),
                    frequencies[i].nFreq,
                    executeTime);

            batch.insert(
                batch.end(),
                frequencyFrame.begin(),
                frequencyFrame.end());

            printf("%s frequency frame: position=%d/%d index=0x%04X freq=%u kHz word=0x%08X execute=%s\n",
                batchName,
                i + 1,
                BUSINESS_HOP_COUNT,
                static_cast<unsigned int>(frequencies[i].index),
                static_cast<unsigned int>(frequencies[i].nFreq),
                static_cast<unsigned int>(ReadU32BE(frequencyFrame.data() + 16)),
                FormatTime(executeTime).c_str());
        }

        if (
            batch.size()
            != BUSINESS_HOP_COUNT
            * RX_CONTROL_FRAME_SIZE
            )
        {
            throw std::runtime_error(
                "invalid FPGA business frequency batch size");
        }

        m_fpga.SendAll(
            batch.data(),
            batch.size());

        printf(
            "sent %s frequency batch: count=%d "
            "firstExecute=%s\n",
            batchName,
            BUSINESS_HOP_COUNT,
            FormatTime(firstBusinessTime).c_str());
    }

    void SendPrefetchedBusinessFrequency(const RxFreqOut& frequency, TimePoint executeTime, uint16_t receivedFrameSequence)
    {
        const ExpectedBusinessHop expected = MakeExpectedBusinessHop(frequency, executeTime);
        const std::vector<uint8_t> frequencyFrame = FpgaProtocol::BuildFrequencyFrame(NextSequence(),
                                                                                    expected.frequencyKHz,
                                                                                    expected.executeTime);

        m_fpga.SendAll(frequencyFrame.data(), frequencyFrame.size());
        m_expectedBusinessHops.push_back(expected);
        m_lastFpgaDataAt = std::chrono::steady_clock::now();
        m_idleEndTimeoutArmed = true;
    }

    void HandleDataFrame(
        const uint8_t* frame)
    {
        if (m_voiceMode.load())
        {
            const std::vector<uint8_t> markerPayload =
                FpgaProtocol::ExtractPayload18(frame);

            if (markerPayload.size() >= sizeof(VOICE_END_MARKER) &&
                std::memcmp(
                    markerPayload.data(),
                    VOICE_END_MARKER,
                    sizeof(VOICE_END_MARKER)) == 0)
            {
                FinalizeReceivedPayload();
                if (!g_voiceOutputPath.empty() && !m_voicePcm.empty())
                    WriteVoiceWavFile(g_voiceOutputPath,m_voicePcm);
                printf(
                    "voice end marker received, totalPcm=%u, audio complete\n",
                    static_cast<unsigned int>(m_voicePcm.size()));

                if (m_exitOnVoice)
                {
                    m_voiceComplete.store(true);
                    return;
                }

                m_voicePcm.clear();
                m_voiceBytesSinceWrite = 0;
                m_voiceEmptyDrainLogs = 0;
                m_voiceComplete.store(false);
                RestartRxAndSearch("voice end marker received");

                return;
            }
        }

        const RxStage stage = m_stage.load();

        if (stage != RxStage::WaitingFirstBusiness && stage != RxStage::Streaming)
        {
            printf("data frame ignored, current stage=%s\n", StageName(stage));
            return;
        }

        if (m_idleEndTimeoutArmed)
        {
            m_lastFpgaDataAt = std::chrono::steady_clock::now();
        }

        try
        {
            const uint16_t sequence =  ReadU16BE(frame + 6);
            const TimePoint receivedTime = DecodeTime(frame);
            const uint32_t receivedFrequencyWord = ReadU32BE(frame + 16);

            if (m_expectedBusinessHops.empty())
            {
                /*
                 * 不应出现该情况。没有待接收的业务跳频计划时，
                 * 任何 FPGA_RX_DATA 都不能传给 ProcessRxData。
                 */
                printf("data frame ignored, no expected business hop: seq=%u word=0x%08X time=%s\n",
                    static_cast<unsigned int>(sequence),
                    static_cast<unsigned int>(receivedFrequencyWord),
                    FormatTime(receivedTime).c_str());

                RestartRxAndSearch("no expected business hop");

                return;
            }

            const ExpectedBusinessHop expected = m_expectedBusinessHops.front();
            const int64_t timeDifferenceUs = TimeDifferenceUs(receivedTime, expected.executeTime);
            const bool frequencyMatched = receivedFrequencyWord == expected.frequencyWord;
            const bool timeMatched = IsWithinExpectedHopWindow(receivedTime, expected);

            /*
             * 必须先匹配跳频计划。
             *
             * 不匹配时绝不能调用 ProcessRxData()，否则 FPGA 的
             * 搜索频点驻留数据或末尾驻留数据会推进 ASIP 状态。
             */
            if (!frequencyMatched)
            {
                if (IsAfterExpectedHopWindow(receivedTime, expected))
                {
                    /*
                     * 当前应接收的业务跳频窗口已经过去，
                     * 但 FPGA 没有提供匹配该跳点的数据。
                     *
                     * 这是末尾驻留数据的典型特征：
                     * FPGA 继续输出最后驻留频点的数据，但真实业务
                     * 已经没有下一帧。
                     */
                    printf("business hop timeout / resident dirty frame: seq=%u receivedWord=0x%08X "
                            "receivedTime=%s expectedIndex=0x%04X expectedWord=0x%08X expectedTime=%s differenceUs=%lld\n",
                            static_cast<unsigned int>(sequence),
                            static_cast<unsigned int>(receivedFrequencyWord),
                            FormatTime(receivedTime).c_str(),
                            static_cast<unsigned int>(expected.index),
                            static_cast<unsigned int>(expected.frequencyWord),
                            FormatTime(expected.executeTime).c_str(),
                            static_cast<long long>(timeDifferenceUs));

                    SendEndAndWaitResponse("expected business hop did not arrive");

                    return;
                }

                /*
                 * 首业务跳之前或当前跳频窗口内的不匹配帧，
                 * 认为是 FPGA 驻留于同步频点或上一业务频点产生的脏数据。
                 */
                printf(
                    "dirty/unmatched data frame ignored: "
                    "seq=%u "
                    "receivedWord=0x%08X "
                    "receivedTime=%s "
                    "expectedIndex=0x%04X "
                    "expectedWord=0x%08X "
                    "expectedTime=%s "
                    "differenceUs=%lld "
                    "frequencyMatched=%d "
                    "timeMatched=%d "
                    "stage=%s\n",
                    static_cast<unsigned int>(
                        sequence),
                    static_cast<unsigned int>(
                        receivedFrequencyWord),
                    FormatTime(receivedTime).c_str(),
                    static_cast<unsigned int>(
                        expected.index),
                    static_cast<unsigned int>(
                        expected.frequencyWord),
                    FormatTime(
                        expected.executeTime).c_str(),
                    static_cast<long long>(
                        timeDifferenceUs),
                    frequencyMatched ? 1 : 0,
                    timeMatched ? 1 : 0,
                    StageName(stage));

                return;
            }

            /*
             * 到这里，当前 FPGA_RX_DATA 已经同时匹配：
             *
             * 1. 当前待接收业务跳点的执行时间；
             * 2. 当前待接收业务跳点的频率字。
             *
             * 因此才允许传给 ProcessRxData。
             */
            const std::vector<uint8_t> payload = FpgaProtocol::ExtractPayload18(frame);

            /*
             * 脏数据检测：
             * 如果 18 字节算法数据的前 5 字节中，
             * 至少有 2 个字节等于 0xFF，则不送入 ProcessRxData，
             * 直接启动接收结束流程。
             */
            int leadingFfCount = 0;

            if (
                g_voiceOutputPath.empty() &&
                IsDirtyAlgorithmPayload(
                    payload.data(),
                    payload.size(),
                    &leadingFfCount)
                )
            {
                fprintf(
                    stderr,
                    "dirty FPGA payload detected: "
                    "seq=%u "
                    "ffCount=%d "
                    "first5=%s "
                    "payload=%s; "
                    "ProcessRxData skipped\n",
                    static_cast<unsigned int>(sequence),
                    leadingFfCount,
                    HexDump(
                        payload.data(),
                        5).c_str(),
                    HexDump(
                        payload.data(),
                        payload.size()).c_str());

                /*
                 * 脏数据没有有效业务内容，不能进入 WaitingEnd
                 * 等待 RX_END_OUTPUT；直接校时、InitRx 并回到搜索态。
                 */
                RestartRxAndSearch(
                    "dirty FPGA payload");

                return;
            }

            int terminate = 0;
            bool hasPrefetchedFrequency = false;
            RxFreqOut prefetchedFrequency{};

            {
                std::lock_guard<std::mutex> lock(
                    m_algorithmMutex);

                terminate =
                    ProcessData(
                        const_cast<uint8_t*>(
                            payload.data()),
                        ALGORITHM_DATA_SIZE);

                     /*printf(
                         " hex=%s \n",
                         HexDump(payload.data(), 10).c_str()
                     );*/

                DrainAlgorithmOutput();

                /*
                 * 当前有效业务帧已经消费。
                 *
                 * 先删除队列首项，再把 ProcessRxData() 推进后得到的
                 * 一个未来频点放到队列尾部。
                 */
                m_expectedBusinessHops.pop_front();

                if (terminate == 0)
                {
                    prefetchedFrequency =
                        GetBusinessFrequency();

                    if (
                        prefetchedFrequency.bFind != 0 &&
                        prefetchedFrequency.index
                        != INVALID_FREQ_INDEX &&
                        prefetchedFrequency.nFreq != 0
                        )
                    {
                        hasPrefetchedFrequency = true;
                    }
                    else
                    {
                        /*
                         * 没有新的未来频点不立即调用结束。
                         *
                         * 队列中可能仍存在之前已经预置的未来频点。
                         * 接收端继续等待队列首项；如果该跳频时间窗口过去
                         * 仍未匹配到数据，则由上面的 timeout 分支判定为
                         * 末尾驻留并发送结束帧。
                         */
                        printf(
                            "GetRxDataFreq returned no new future hop: "
                            "afterRxSeq=%u "
                            "remainingPendingHops=%zu\n",
                            static_cast<unsigned int>(
                                sequence),
                            m_expectedBusinessHops.size());
                    }
                }
            }

            m_lastAcceptedBusinessTime =
                receivedTime;

            m_lastAcceptedFrequencyWord =
                receivedFrequencyWord;

            m_lastAcceptedFrameSequence =
                sequence;

            /*
             * ProcessRxData 返回 1 时，当前这帧就是已确认的最后有效业务帧。
             * 后续 FPGA 驻留数据不再进入 ProcessRxData。
             */
            if (terminate != 0)
            {
                SendEndAndWaitResponse(
                    "ProcessRxData returned end");

                return;
            }

            /*
             * 只在当前帧已经通过计划验证、且算法未结束时，
             * 才允许预取一个新的未来频点。
             */
            if (hasPrefetchedFrequency)
            {
                const TimePoint executeTime =
                    m_nextPrefetchBusinessTime;

                SendPrefetchedBusinessFrequency(
                    prefetchedFrequency,
                    executeTime,
                    sequence);

                m_nextPrefetchBusinessTime +=
                    std::chrono::microseconds(
                        RX_HOP_INTERVAL_US);
            }

            if (
                stage == RxStage::WaitingFirstBusiness
                )
            {
                m_stage.store(RxStage::Streaming);

                printf(
                    "first business hop verified, "
                    "receiver entered STREAMING stage\n");
            }
        }
        catch (const std::exception& error)
        {
            fprintf(
                stderr,
                "data handling failed: %s\n",
                error.what());

            ClearBusinessTracking();
            m_waitingEndAt = {};

            m_stage.store(RxStage::Searching);
        }
    }

    void AppendVoiceReport(
        uint16_t frameSequence,
        TimePoint time,
        uint16_t frequencyIndex,
        const uint8_t* cvsdData,
        size_t cvsdSize)
    {
        if (!m_voiceReportFile.is_open() ||
            cvsdData == nullptr ||
            cvsdSize < 18)
        {
            return;
        }

        /*
         * 3.2 S程序 cvsd 数据上报：
         * AA55 E001 001E
         * 帧计数(2) + 时间(8) + 频率索引(2) + cvsd(18)
         */
        uint8_t report[36]{};

        WriteU16BE(report, 0xAA55);
        WriteU16BE(report + 2, 0xE001);
        WriteU16BE(report + 4, 0x001E);
        WriteU16BE(report + 6, frameSequence);
        EncodeTime(report + 8, time);
        WriteU16BE(report + 16, frequencyIndex);
        std::memcpy(report + 18, cvsdData, 18);

        m_voiceReportFile.write(
            reinterpret_cast<const char*>(report),
            sizeof(report));
    }

    void EmitVoiceFrame(const uint8_t* frame)
    {
        if (m_rxCall.empty()) {
            m_rxCall = "rx-" + std::to_string(++m_callNumber);
            m_rxSeq = 0;
            std::string source;
#ifdef STATION_RX_SOURCE
            source = STATION_RX_SOURCE();
#endif
            Publish("{\"type\":\"rxVoiceStart\",\"callId\":\"" + m_rxCall +
                    "\",\"sampleRate\":8000,\"radioCode\":\"" + JsonEscape(source) + "\"}");
        }
        Publish("{\"type\":\"rxVoiceFrame\",\"callId\":\"" + m_rxCall +
                "\",\"seq\":" + std::to_string(m_rxSeq++) +
                ",\"frame\":\"" + Base64Encode(frame,160) + "\"}");
    }

    static void EmitVoiceFrameCallback(const uint8_t* frame, void* context)
    {
        static_cast<Receiver*>(context)->EmitVoiceFrame(frame);
    }

    void FinalizeReceivedPayload()
    {
        m_audio.finish(EmitVoiceFrameCallback, this);
        if (!m_rxCall.empty()) {
            Publish("{\"type\":\"rxVoiceEnd\",\"callId\":\"" + m_rxCall +
                    "\",\"frames\":" + std::to_string(m_rxSeq) + "}");
            m_rxCall.clear();
        }
        if (!m_decodedPayload.empty()) {
            Publish("{\"type\":\"rxPacket\",\"payload\":\"" +
                    Base64Encode(m_decodedPayload.data(),m_decodedPayload.size()) + "\"}");
            m_decodedPayload.clear();
        }
    }

    void DrainAlgorithmOutput()
    {
        // 按块读取解调后的业务数据。
        std::vector<uint8_t> output(50);

        while (!m_stop.load())
        {
            int outputLength =
                static_cast<int>(output.size());
            const int ret =
                ASIP::GetOutRxData(
                    output.data(),
                    outputLength);

            /*
             * GetOutRxData 读到最后一小批后会返回 0，但 outputLength
             * 仍大于 0；不能把最后一批 PCM 丢掉。
             */
            if (outputLength <= 0)
            {
                if (m_voiceEmptyDrainLogs < 20)
                {
                    //printf("GetOutRxData empty\n");
                    ++m_voiceEmptyDrainLogs;
                }

                break;
            }

            if (
                ret < 0 ||
                outputLength
                > static_cast<int>(output.size())
                )
            {
                throw std::runtime_error(
                    "invalid GetOutRxData result");
            }

            if (!m_voiceMode.load()) {
                if (m_decodedPayload.size()+outputLength > 256*1024)
                    throw std::runtime_error("oversize RX packet");
                m_decodedPayload.insert(m_decodedPayload.end(),output.begin(),output.begin()+outputLength);
                continue;
            }
            m_audio.append(output.data(),outputLength,EmitVoiceFrameCallback,this);
            if (!g_voiceOutputPath.empty()) {
                for (int i=0; i+1<outputLength; i+=2) {
                    m_voicePcm.push_back(output[i+1]);
                    m_voicePcm.push_back(output[i]);
                }
            }
        }
    }

    void SendTimeSet(const char* reason)
    {
        const TimePoint now = CurrentUtc();

        const std::vector<uint8_t> timeFrame =
            FpgaProtocol::BuildTimeSetFrame(
                NextSequence(),
                now,
                1);

        m_fpga.SendAll(
            timeFrame.data(),
            timeFrame.size());

        printf(
            "sent time-set frame (%s): type=0x%04X "
            "time=%s\n",
            reason,
            FPGA_TIME_SET,
            FormatTime(now).c_str());
    }

    void RestartRxAndSearch(const char* reason)
    {
        FinalizeReceivedPayload();

        // 先下发最新时间，再重新初始化算法并回到搜索态。
        try
        {
            //SendTimeSet(reason);
        }
        catch (const std::exception& error)
        {
            fprintf(
                stderr,
                "send time-set after %s failed: %s\n",
                reason,
                error.what());
        }

        try
        {
            std::lock_guard<std::mutex> lock(
                m_algorithmMutex);

            const int ret = InitRx();

            if (ret != 0)
            {
                throw std::runtime_error(
                    "InitRx after invalid data failed: " +
                    std::to_string(ret));
            }
        }
        catch (const std::exception& error)
        {
            fprintf(
                stderr,
                "RX restart after %s failed: %s\n",
                reason,
                error.what());
        }

        ClearBusinessTracking();
        m_waitingEndAt = {};

        m_stage.store(RxStage::Searching);

        printf(
            "RX restarted after %s, stage=SEARCHING\n",
            reason);
    }

    void SendEndFrame()
    {
        const std::vector<uint8_t> frame =
            FpgaProtocol::BuildEndFrame(
                NextSequence());

        m_fpga.SendAll(
            frame.data(),
            frame.size());

        printf(
            "sent RX end frame: seq=%u\n",
            static_cast<unsigned int>(
                ReadU16BE(frame.data() + 6)));
    }

    void HandleEndResponse(
        const uint8_t* frame)
    {
        const uint16_t sequence =
            ReadU16BE(frame + 6);

        printf(
            "received FPGA end response: seq=%u\n",
            static_cast<unsigned int>(sequence));

        try
        {
            {
                std::lock_guard<std::mutex> lock(
                    m_algorithmMutex);

                const int ret =
                    InitRx();

                if (ret != 0)
                {
                    throw std::runtime_error(
                        "InitRx after end failed: " +
                        std::to_string(ret));
                }
            }

            ClearBusinessTracking();
            m_waitingEndAt = {};
            m_decodedPayload.clear();

            m_stage.store(RxStage::Searching);

            printf(
                "RX restarted, stage=SEARCHING\n");
        }
        catch (const std::exception& error)
        {
            fprintf(
                stderr,
                "end response handling failed: %s\n",
                error.what());

            ClearBusinessTracking();
            m_waitingEndAt = {};

            m_stage.store(RxStage::Searching);
        }
    }

    void CheckFpgaDataIdleTimeout()
    {
        /*
         * 某些异常路径（例如驻留脏数据/跳点超时）发出 RX_END 后，
         * FPGA 可能不回 RX_END_OUTPUT。等待超过 1 秒就不再死等，
         * 直接校时、InitRx 并回到搜索态。
         */
        if (m_stage.load() == RxStage::WaitingEnd)
        {
            const auto now =
                std::chrono::steady_clock::now();

            if (m_waitingEndAt ==
                std::chrono::steady_clock::time_point{})
            {
                m_waitingEndAt = now;
            }
            else if (
                now - m_waitingEndAt >=
                std::chrono::milliseconds(
                    RX_END_RESPONSE_TIMEOUT_MS))
            {
                RestartRxAndSearch(
                    "RX end response timeout");
            }

            return;
        }

        if (!m_idleEndTimeoutArmed)
        {
            return;
        }

        const auto now =
            std::chrono::steady_clock::now();

        const auto idleDuration =
            now - m_lastFpgaDataAt;

        if (
            idleDuration <
            std::chrono::milliseconds(
                RX_IDLE_END_TIMEOUT_MS)
            )
        {
            return;
        }

        m_idleEndTimeoutArmed = false;

        printf(
            "FPGA data idle timeout: idleMs=%lld, "
            "sending RX end frame\n",
            static_cast<long long>(
                std::chrono::duration_cast<
                std::chrono::milliseconds>(
                    idleDuration)
                .count()));

        SendEndAndWaitResponse(
            "FPGA data idle timeout after sliding prefetch");
    }
private:
    TcpClient m_fpga;

    std::atomic<bool> m_stop;
    std::atomic<RxStage> m_stage;

    uint32_t m_sequence;
    // Serialize an entire frame/search cycle with mode changes, never blocking recv().
    std::mutex m_cycleMutex;
    StationConfig m_active;
    std::atomic<uint64_t> m_generation{0};
    std::atomic<bool> m_voiceMode{false};
    VoiceFrames m_audio;
    std::string m_rxCall;
    unsigned m_rxSeq = 0;
    uint64_t m_callNumber = 0;
    std::mutex m_sequenceMutex;

    /*
     * ASIP 使用全局内部状态。
     * InitRx、ProcessRxSyn、GetRxDataFreq、ProcessRxData、
     * GetOutRxData 必须串行调用。
     */
    std::mutex m_algorithmMutex;

    /*
     * 已经下发给 FPGA、但尚未被确认接收的数据跳频计划。
     *
     * 只有 FPGA 回送帧同时匹配队列首项的：
     *   1. 时间窗口；
     *   2. 频率字；
     *
     * 才能调用 ProcessRxData。
     */
    std::deque<ExpectedBusinessHop> m_expectedBusinessHops;

    /*
     * 下一次滑动预取频点的 FPGA 生效时间。
     *
     * 初始为业务 FH 第 33 帧时间；每消费一个真实业务帧并
     * 得到一个新频点后递增一个跳频周期。
     */
    TimePoint m_nextPrefetchBusinessTime;
    TimePoint m_lastAcceptedBusinessTime;
    uint32_t m_lastAcceptedFrequencyWord;
    uint16_t m_lastAcceptedFrameSequence;

    std::thread m_receiveThread;
    std::thread m_searchThread;
    std::chrono::steady_clock::time_point m_lastFpgaDataAt;
    bool m_idleEndTimeoutArmed;
    std::chrono::steady_clock::time_point m_waitingEndAt{};

    std::vector<uint8_t> m_voicePcm;
    std::vector<uint8_t> m_decodedPayload;
    std::atomic<bool> m_voiceComplete{false};
    std::ofstream m_voiceReportFile;
    size_t m_voiceBytesSinceWrite = 0;
    size_t m_voiceEmptyDrainLogs = 0;
    bool m_exitOnVoice = false;
    BridgeServer* m_bridge = nullptr;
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
        Receiver& rx,
        std::string voiceDir,
        std::string radioCode,
        std::string radioName)
        : m_listenHost(std::move(listenHost)),
          m_listenPort(listenPort),
          m_rx(rx),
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

    void Publish(const std::string& line) { SendToBackend(line); }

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
            m_mode.clear();
            m_radioCode.clear();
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

            if (type == "configure")
            {
                m_mode.clear();
                m_radioCode.clear();
                if (id < 1) throw std::runtime_error("invalid configuration id");
                const StationConfig requested = StationConfig::parse(line);
                const StationRadioConfig cfg = ParseRadioConfig(line, requested);
                RADIO_LOG_INFO("[config][recv] SetRadioConfig id=%lld rev=%lld ChannelIndex=%u Waveform=0x%02X "
                               "Dataformat=0x%02X Rate=0x%02X Version=0x%02X FskWidth=0x%02X NetMode=0x%02X Netid=%u",
                               id, requested.revision, unsigned(cfg.ChannelIndex), unsigned(cfg.Waveform),
                               unsigned(cfg.Dataformat), unsigned(cfg.Rate), unsigned(cfg.Version),
                               unsigned(cfg.FskWidth), unsigned(cfg.NetMode), unsigned(cfg.Netid));
                const int rc = m_rx.Configure(cfg, requested);
                RADIO_LOG_INFO("[config][recv] ASIP::SaveConfig Configflag=1 id=%lld rev=%lld rc=%d",
                               id, requested.revision, rc);
                if (rc != ASIP_SAVE_CONFIG_OK)
                {
                    ReplyError(conn, id, "SaveConfig failed rc=" + std::to_string(rc));
                    return;
                }
                if (!m_rx.IsConfigured())
                {
                    ReplyError(conn, id, "FPGA disconnected");
                    return;
                }
                m_mode = requested.mode;
                m_radioCode = requested.networkId;
                SendLine(conn, requested.ack(id, "recv"));
                return;
            }

            if (type == "status")
            {
                if (!m_rx.IsConfigured()) {
                    m_mode.clear();
                    m_radioCode.clear();
                }
                std::ostringstream out;
                out << "{\"type\":\"status\",\"id\":" << id
                    << ",\"payload\":{\"fpgaConnected\":" << (m_rx.IsFpgaConnected() ? "true" : "false")
                    << ",\"networkId\":\"" << m_radioCode << "\",\"mode\":\"" << m_mode << "\",\"codec\":\"alaw8k->pcm16-8k\",\"voiceActive\":false}}";
                SendLine(conn, out.str());
                return;
            }

            ReplyError(conn, id, "unknown message type: " + type);
        }
        catch (const std::exception& error)
        {
            if (type == "configure") {
                RADIO_LOG_ERROR("[config][recv] failed id=%lld revision=%lld reason=%s",
                                id, JsonGetInt(line, "revision", -1), error.what());
            }
            ReplyError(conn, id, error.what());
        }
    }

    std::string m_listenHost;
    uint16_t m_listenPort;
    Receiver& m_rx;
    std::string m_voiceDir;
    std::string m_radioCode;
    std::string m_radioName;
    std::string m_mode;
    std::mutex m_clientMutex;
    std::mutex m_sendMutex;
    SOCKET m_clientConn = INVALID_SOCKET;
    SOCKET m_serverSocket = INVALID_SOCKET;
    uint64_t m_voiceCallSeq = 0;
};

void Receiver::Publish(const std::string& line)
{
    if (m_bridge) m_bridge->Publish(line);
}

static void PrintUsage(const char* program)
{
    printf(
        "Usage: %s [--fpga-ip IP] [--fpga-port PORT] [--voice-out RECV_WAV] "
        "[--listen-host 0.0.0.0] [--listen-port 9101] "
        "[--voice-dir voice_downloads] [--radio-code 02] [--radio-name 电台2] "
        "[--exit-on-voice]\n",
        program);
}

int main(int argc, char* argv[])
{
    RadioLog::Init("recv.log");
    RADIO_LOG_INFO("main_recv starting");
    RADIO_LOG_INFO("[config][recv] waiting for SetRadioConfig requests");

    std::string fpgaIp = DEFAULT_FPGA_IP;
    uint16_t fpgaPort = DEFAULT_FPGA_PORT;
    std::string voiceOutput = "outvoice.wav";
    std::string listenHost = "0.0.0.0";
    uint16_t listenPort = 9101;
    std::string voiceDir = "voice_downloads";
    std::string radioCode = "02";
    std::string radioName = "电台2";
    bool exitOnVoice = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];

        if (argument == "--fpga-ip" && i + 1 < argc)
        {
            fpgaIp = argv[++i];
            continue;
        }

        if (argument == "--fpga-port" && i + 1 < argc)
        {
            const int port = std::atoi(argv[++i]);

            if (port <= 0 || port > 65535)
            {
                fprintf(stderr, "invalid FPGA port\n");
                return 1;
            }

            fpgaPort = static_cast<uint16_t>(port);
            continue;
        }

        if (argument == "--voice-out" && i + 1 < argc )
        {
            voiceOutput = argv[++i];
            continue;
        }

        if ((argument == "--listen-host" || argument == "--listen-ip") && i + 1 < argc)
        {
            listenHost = argv[++i];
            continue;
        }

        if (argument == "--listen-port" && i + 1 < argc)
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

        if (argument == "--voice-dir" && i + 1 < argc)
        {
            voiceDir = argv[++i];
            continue;
        }

        if (argument == "--radio-code" && i + 1 < argc)
        {
            radioCode = argv[++i];
            continue;
        }

        if (argument == "--radio-name" && i + 1 < argc)
        {
            radioName = argv[++i];
            continue;
        }

        if (argument == "--exit-on-voice")
        {
            exitOnVoice = true;
            continue;
        }

        if (argument == "--help" || argument == "-h")
        {
            PrintUsage(argv[0]);
            return 0;
        }

        fprintf(stderr, "unknown argument: %s\n", argument.c_str());

        PrintUsage(argv[0]);
        return 1;
    }

    g_voiceOutputPath = voiceOutput;

    std::string configError;

    printf("voice audio output: %s\n", g_voiceOutputPath.c_str());

    // 算法输出是原始二进制数据，stdout 使用二进制模式。
    _setmode(_fileno(stdout), _O_BINARY);

    if (!SetConsoleCtrlHandler(ConsoleHandler, TRUE))
    {
        fprintf(stderr, "SetConsoleCtrlHandler failed\n");
    }

    WSADATA wsaData{};
    const int wsaResult = WSAStartup(MAKEWORD(2, 2), &wsaData);  //Windows Socket库加载
    if (wsaResult != 0)
    {
        fprintf(stderr, "WSAStartup failed: %d\n", wsaResult);
        return 1;
    }

    int exitCode = 0;
    try
    {
        Receiver receiver(fpgaIp, fpgaPort);
        receiver.SetExitOnVoice(exitOnVoice);

        BridgeServer server(
            listenHost,
            listenPort,
            receiver,
            voiceDir,
            radioCode,
            radioName);
        receiver.SetBridgeServer(&server);

        try
        {
            server.Bind();
            // Start accepting only after the receiver has initialized.
        }
        catch (const std::exception& serverError)
        {
            fprintf(
                stderr,
                "bridge server start failed: %s\n",
                serverError.what());
        }


        receiver.Start();
        server.StartAcceptLoop();  //构建Receiver对象，并启动接收线程
        printf("main_recv connected to %s:%u\n", fpgaIp.c_str(), static_cast<unsigned int>(fpgaPort));
        printf("Press Ctrl+C to exit.\n");

        //反复检查接收器是否主动停止、语音是否接收完毕、是否输入Ctrl+C
        while (!receiver.IsStopped() && !(exitOnVoice && receiver.IsVoiceComplete()) && !g_interrupted.load())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));  
            //每隔200ms休眠一次，重新检查条件
        }

        receiver.Stop();
    }
    catch (const std::exception& error)
    {
        fprintf(stderr, "main_recv failed: %s\n", error.what());
        exitCode = 1;
    }

    WSACleanup();
    return exitCode;
}
#endif // SINCGARS_TCP_LAB

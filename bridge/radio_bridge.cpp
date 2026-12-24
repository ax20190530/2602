// SINCGARS Radio Bridge（可独立编译运行的模拟版）
// 作用：接收后台（Spring Boot）下发的数据/话音，沿用 Radio_send.cpp 中定义的
//       FpgaProtocol 组帧方法与 ASIP 接口调用顺序，经 TCP 发送给 FPGA。
//
// 说明：
//   1. FpgaProtocol、常量、VOICE_END_MARKER、END_DATA 等均沿用 Radio_send.cpp 的定义；
//   2. ASIP::InitTx / ProcessTxUpdate / ProcessTxFinal / GetOutTxData 保持原签名，
//      当前为 mock 实现（把业务字节按 18 字节切成 FHData），方便无硬件跑通；
//      接入真实 DataTran.h 时只需把 asip_stub 部分替换为真实库，调用点不变；
//   3. 后台 <-> 桥接 使用 TCP + NDJSON（每行一条 JSON），默认 127.0.0.1:9100；
//   4. 音频：后台下发 8kHz/8bit A-law（160B/20ms），桥接解码为 8kHz/16bit PCM，
//      每 1600B 作为一段，按 AA55 2001 长度 + PCM 的格式喂给 ASIP。

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
#endif

// ============================================================
// 基础工具：字节序、十六进制、Base64
// ============================================================

// 将 16 位无符号整数按大端序写入缓冲区。
static void WriteU16BE(uint8_t* data, uint16_t value) {
    data[0] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[1] = static_cast<uint8_t>(value & 0xFF);
}

// 将 32 位无符号整数按大端序写入缓冲区。
static void WriteU32BE(uint8_t* data, uint32_t value) {
    data[0] = static_cast<uint8_t>((value >> 24) & 0xFF);
    data[1] = static_cast<uint8_t>((value >> 16) & 0xFF);
    data[2] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[3] = static_cast<uint8_t>(value & 0xFF);
}

// 将字节序列格式化为空格分隔的十六进制字符串（用于打印和回显）。
[[maybe_unused]] static std::string HexDump(const uint8_t* data, size_t length) {
    static const char* kHex = "0123456789ABCDEF";
    std::string result;
    result.reserve(length * 3);
    for (size_t i = 0; i < length; ++i) {
        if (i) result.push_back(' ');
        result.push_back(kHex[(data[i] >> 4) & 0x0F]);
        result.push_back(kHex[data[i] & 0x0F]);
    }
    return result;
}

// 返回标准 Base64 编码字符表（静态单例）。
static const std::string& Base64Chars() {
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return chars;
}

// 将字节数组编码为标准 Base64 字符串。
[[maybe_unused]] static std::string Base64Encode(const uint8_t* data, size_t length) {
    std::string out;
    out.reserve(((length + 2) / 3) * 4);
    const std::string& chars = Base64Chars();
    size_t i = 0;
    while (i + 2 < length) {
        const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8) |
                           static_cast<uint32_t>(data[i + 2]);
        out.push_back(chars[(v >> 18) & 0x3F]);
        out.push_back(chars[(v >> 12) & 0x3F]);
        out.push_back(chars[(v >> 6) & 0x3F]);
        out.push_back(chars[v & 0x3F]);
        i += 3;
    }
    if (i < length) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < length) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(chars[(v >> 18) & 0x3F]);
        out.push_back(chars[(v >> 12) & 0x3F]);
        out.push_back(i + 1 < length ? chars[(v >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

// 将 Base64 字符串解码为字节数组，遇到非法字符抛出异常。
static std::vector<uint8_t> Base64Decode(const std::string& text) {
    static int table[256];
    static bool initialized = false;
    if (!initialized) {
        std::fill(std::begin(table), std::end(table), -1);
        const std::string& chars = Base64Chars();
        for (size_t i = 0; i < chars.size(); ++i) {
            table[static_cast<unsigned char>(chars[i])] = static_cast<int>(i);
        }
        initialized = true;
    }
    std::vector<uint8_t> out;
    out.reserve((text.size() / 4) * 3);
    uint32_t value = 0;
    int bits = 0;
    for (unsigned char c : text) {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ') continue;
        const int decoded = table[c];
        if (decoded < 0) throw std::runtime_error("invalid base64 character");
        value = (value << 6) | decoded;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((value >> bits) & 0xFF));
        }
    }
    return out;
}

// ============================================================
// G.711 A-law 编解码（与前端 alaw-codec.js 保持一致）
// ============================================================

// 将 16 位 PCM 采样编码为 8 位 G.711 A-law 字节。
[[maybe_unused]] static uint8_t AlawEncodeSample(int16_t pcm) {
    const int value = static_cast<int>(pcm);
    const int sign = value < 0 ? 0x80 : 0;
    const int mag = std::min(32767, std::abs(value));
    int exponent;
    int mantissa;
    if (mag < 0x100) {
        exponent = 0;
        mantissa = std::min(15, std::max(0, (mag - 8 + 8) / 16));
    } else {
        exponent = 1;
        while (exponent < 7 && mag >= (0x108 << exponent)) {
            exponent += 1;
        }
        const int scaled = exponent == 1
            ? mag
            : (mag + (1 << (exponent - 2))) >> (exponent - 1);
        mantissa = std::min(15, std::max(0, (scaled - 264 + 8) / 16));
    }
    return static_cast<uint8_t>(((sign | (exponent << 4) | mantissa) ^ 0x55) & 0xFF);
}

// 将 8 位 G.711 A-law 字节解码为 16 位 PCM 采样。
static int16_t AlawDecodeSample(uint8_t alaw) {
    const int value = (alaw ^ 0x55) & 0xFF;
    const int sign = value & 0x80;
    const int exponent = (value >> 4) & 0x07;
    int sample = ((value & 0x0F) << 4) + 8;
    if (exponent != 0) sample = (sample + 0x100) << (exponent - 1);
    return static_cast<int16_t>(sign != 0 ? -sample : sample);
}

// G.711 mu-law -> 16 位 PCM。
static int16_t MulawDecodeSample(uint8_t mulaw) {
    const int value = (~mulaw) & 0xFF;
    const int sign = value & 0x80;
    const int exponent = (value >> 4) & 0x07;
    int sample = ((value & 0x0F) << 3) + 0x84;
    sample <<= exponent;
    sample -= 0x84;
    return static_cast<int16_t>(sign != 0 ? -sample : sample);
}

// 字节序列转可打印 ASCII 预览，不可打印字节用 '.' 代替。
static std::string ToAsciiPreview(const uint8_t* data, size_t length) {
    std::string out;
    out.reserve(length);
    for (size_t i = 0; i < length; ++i) {
        out.push_back((data[i] >= 0x20 && data[i] <= 0x7E)
                          ? static_cast<char>(data[i]) : '.');
    }
    return out;
}

// 只保留文件名本身，过滤路径分隔符和 Windows 非法字符，避免路径穿越。
static std::string SanitizeFileName(const std::string& raw) {
    std::string name = raw;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    std::string clean;
    for (char c : name) {
        const unsigned char value = static_cast<unsigned char>(c);
        if (value < 0x20 || c == '<' || c == '>' || c == ':' || c == '"' ||
            c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
            clean.push_back('_');
        } else {
            clean.push_back(c);
        }
    }
    if (clean.empty() || clean == "." || clean == "..") clean = "voice_download.wav";
    return clean;
}

// 去掉首尾空白（空格/制表符/换行）。
static std::string Trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' ||
                           text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                           text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

static uint16_t ReadU16LE(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8);
}

static uint32_t ReadU32LE(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

static void AppendU16LE(std::string& out, uint16_t value) {
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
}

static void AppendU32LE(std::string& out, uint32_t value) {
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
    out.push_back(static_cast<char>((value >> 16) & 0xFF));
    out.push_back(static_cast<char>((value >> 24) & 0xFF));
}

// 把本地 WAV（PCM 8/16/24/32bit、IEEE float、A-law、mu-law）统一转成 PCM16 WAV，
// 保证前台浏览器可以直接解码播放；采样率和声道数保持不变。
struct ConvertedWav {
    std::string bytes;
    int sampleRate = 0;
    int channels = 0;
    int durationMs = 0;
    int sourceFormat = 0;
    int sourceBits = 0;
};

static bool ConvertWavToPcm16(const std::string& raw, ConvertedWav& result,
                              std::string& error) {
    if (raw.size() < 12 || raw.compare(0, 4, "RIFF") != 0 ||
        raw.compare(8, 4, "WAVE") != 0) {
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
    while (offset + 8 <= raw.size()) {
        const uint32_t chunkSize = ReadU32LE(
            reinterpret_cast<const uint8_t*>(raw.data() + offset + 4));
        const size_t payloadOffset = offset + 8;
        const size_t available = raw.size() - payloadOffset;
        const size_t effectiveSize = std::min<size_t>(chunkSize, available);

        if (raw.compare(offset, 4, "fmt ") == 0) {
            if (effectiveSize < 16) {
                error = "fmt 块长度不足";
                return false;
            }
            const uint8_t* fmt = reinterpret_cast<const uint8_t*>(raw.data() + payloadOffset);
            audioFormat = ReadU16LE(fmt);
            channels = ReadU16LE(fmt + 2);
            sampleRate = ReadU32LE(fmt + 4);
            blockAlign = ReadU16LE(fmt + 12);
            bitsPerSample = ReadU16LE(fmt + 14);
            if (audioFormat == 0xFFFE && effectiveSize >= 40) {
                audioFormat = ReadU16LE(fmt + 24);
            }
            haveFormat = true;
        } else if (raw.compare(offset, 4, "data") == 0) {
            dataOffset = payloadOffset;
            dataSize = effectiveSize;
            haveData = true;
        }

        const size_t chunkTotal = 8 + static_cast<size_t>(chunkSize) + (chunkSize & 1u);
        if (chunkTotal > raw.size() - offset) break;
        offset += chunkTotal;
    }

    if (!haveFormat || !haveData) {
        error = "WAV 缺少 fmt 或 data 块";
        return false;
    }
    if (channels == 0 || channels > 8 || sampleRate == 0) {
        error = "WAV 声道数或采样率非法";
        return false;
    }
    (void)blockAlign;

    const uint8_t* data = reinterpret_cast<const uint8_t*>(raw.data() + dataOffset);
    std::string pcm16;
    auto appendSample = [&pcm16](int16_t sample) {
        AppendU16LE(pcm16, static_cast<uint16_t>(sample));
    };

    if (audioFormat == 1 && bitsPerSample == 16) {
        const size_t frameBytes = static_cast<size_t>(channels) * 2;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.assign(reinterpret_cast<const char*>(data), usable);
    } else if (audioFormat == 1 && bitsPerSample == 8) {
        const size_t usable = dataSize - (dataSize % channels);
        pcm16.reserve(usable * 2);
        for (size_t i = 0; i < usable; ++i) {
            appendSample(static_cast<int16_t>((static_cast<int>(data[i]) - 128) * 256));
        }
    } else if (audioFormat == 1 && bitsPerSample == 24) {
        const size_t frameBytes = static_cast<size_t>(channels) * 3;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 3) * 2);
        for (size_t i = 0; i + 2 < usable; i += 3) {
            int32_t value = static_cast<int32_t>(data[i]) |
                            (static_cast<int32_t>(data[i + 1]) << 8) |
                            (static_cast<int32_t>(data[i + 2]) << 16);
            if ((value & 0x800000) != 0) value |= ~0xFFFFFF;
            appendSample(static_cast<int16_t>(value >> 8));
        }
    } else if (audioFormat == 1 && bitsPerSample == 32) {
        const size_t frameBytes = static_cast<size_t>(channels) * 4;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 4) * 2);
        for (size_t i = 0; i + 3 < usable; i += 4) {
            const int32_t value = static_cast<int32_t>(ReadU32LE(data + i));
            appendSample(static_cast<int16_t>(value >> 16));
        }
    } else if (audioFormat == 3 && bitsPerSample == 32) {
        const size_t frameBytes = static_cast<size_t>(channels) * 4;
        const size_t usable = dataSize - (dataSize % frameBytes);
        pcm16.reserve((usable / 4) * 2);
        for (size_t i = 0; i + 3 < usable; i += 4) {
            float sample = 0.0f;
            std::memcpy(&sample, data + i, 4);
            if (!std::isfinite(sample)) sample = 0.0f;
            sample = std::max(-1.0f, std::min(1.0f, sample));
            appendSample(static_cast<int16_t>(sample * 32767.0f));
        }
    } else if (audioFormat == 6 || audioFormat == 7) {
        const size_t usable = dataSize - (dataSize % channels);
        pcm16.reserve(usable * 2);
        for (size_t i = 0; i < usable; ++i) {
            appendSample(audioFormat == 6 ? AlawDecodeSample(data[i])
                                          : MulawDecodeSample(data[i]));
        }
    } else {
        error = "暂不支持的 WAV 编码：format=" + std::to_string(audioFormat) +
                " bits=" + std::to_string(bitsPerSample);
        return false;
    }

    if (pcm16.empty()) {
        error = "WAV 没有可转换的音频数据";
        return false;
    }
    if (pcm16.size() > 0xFFFFFFFFu - 36) {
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

// ============================================================
// 时间编码（沿用 Radio_send.cpp 的 EncodeTime）
// ============================================================

using TimePoint = std::chrono::system_clock::time_point;

// 获取当前 UTC 时间点。
static TimePoint CurrentUtc() {
    return std::chrono::system_clock::now();
}

// 将时间点转换为 UTC 日历字段（年/月/日/时/分/秒）。
static std::tm ToUtcTm(TimePoint value) {
    const std::time_t seconds = std::chrono::system_clock::to_time_t(value);
    std::tm result{};
#ifdef _WIN32
    gmtime_s(&result, &seconds);
#else
    gmtime_r(&seconds, &result);
#endif
    return result;
}

// 将 UTC 时间编码为 FPGA 协议的 8 字节时间字段（日历 + 亚秒）。
static void EncodeTime(uint8_t* output, TimePoint value) {
    const auto duration =
        std::chrono::duration_cast<std::chrono::microseconds>(value.time_since_epoch());
    const auto remainder = duration % std::chrono::seconds(1);
    const int totalMicroseconds = static_cast<int>(remainder.count());
    const int millisecond = totalMicroseconds / 1000;
    const int microsecond = totalMicroseconds % 1000;

    const std::tm utc = ToUtcTm(value);
    const int yearFrom2000 = utc.tm_year + 1900 - 2000;
    if (yearFrom2000 < 0 || yearFrom2000 > 63) {
        throw std::runtime_error("UTC time is outside FPGA protocol range");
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

// ============================================================
// FPGA 协议常量（沿用 Radio_send.cpp）
// ============================================================

static constexpr int TX_FRAME_SIZE = 40;
static constexpr int TX_DATA_SIZE = 18;
static constexpr int TX_UPDATE_DATA_SIZE = 40;
[[maybe_unused]] static constexpr int TX_UPDATE_INTERVAL_MS = 5;
[[maybe_unused]] static constexpr int TX_UPDATE_COUNT = 20;
static constexpr int TX_END_INTERVAL_MS = 9;
static constexpr int TX_FRAME_INTERVAL_MS = 6;
[[maybe_unused]] static constexpr size_t TX_INITIAL_BURST_FRAMES = 32;

static constexpr uint8_t VOICE_END_MARKER[18] = {
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55,
    0x55, 0xAA, 0xAA, 0x55, 0x55, 0xAA,
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55
};

static constexpr uint8_t END_DATA[20] = {
    0x55, 0xAA, 0x55, 0xAA, 0xAA,
    0x55, 0xAA, 0x55, 0x55, 0xAA,
    0x55, 0xAA, 0xAA, 0x55, 0xAA,
    0x55, 0x55, 0xAA, 0x55, 0xAA
};

static constexpr uint8_t FPGA_TX_HEADER[4] = {0x7F, 0x7F, 0x7E, 0x7E};

static constexpr uint16_t TX_TIME_SET = 0x0005;
static constexpr uint16_t TX_DATA = 0x0002;
static constexpr uint16_t TX_END = 0x0003;

static constexpr uint64_t FREQUENCY_REFERENCE_HZ = 200000000ULL;

static constexpr size_t VOICE_SEGMENT_BYTES = 1600;   // 100ms @ 8k/16bit
static constexpr size_t VOICE_PACKET_HEADER_BYTES = 6;
static constexpr int ALAW_FRAME_BYTES = 160;           // 20ms @ 8k/8bit

// ============================================================
// FHData 与 HopSet（字段与 Radio_send.cpp 保持一致）
// ============================================================

struct FHData {
    uint32_t iFrameNo = 0;
    uint32_t nTimeSec = 0;
    uint32_t nTimeNSec = 0;
    uint32_t nFreq = 0;
    uint32_t nIndexFreq = 0;
    uint8_t nSData[TX_DATA_SIZE]{};
};

class HopSet {
public:
    // 构造默认跳频表（模拟用 9 个频点，与 Radio_send.cpp 的 HopSet 结构对应）。
    HopSet() {
        // 模拟用默认跳频点：与控制台频谱 9 个波峰频率一致；
        // 接入真实环境时替换为 Radio_send.cpp 中的 HopSet::LoadFromConfig。
        m_frequencies = {33600, 38400, 43200, 48500, 54000, 60200, 67500, 75000, 83500};
    }

    // 按跳频索引取对应频率（kHz），索引越界时循环取模。
    uint32_t ResolveFrequencyKHz(uint32_t index) const {
        if (m_frequencies.empty()) throw std::runtime_error("hopset is empty");
        return m_frequencies[index % m_frequencies.size()];
    }

    // 返回跳频表的频点数量。
    size_t Size() const { return m_frequencies.size(); }

private:
    std::vector<uint32_t> m_frequencies;
};

static HopSet g_hopSet;

// ============================================================
// ASIP 模拟实现（签名与 DataTran.h 中现有调用完全一致）
// ============================================================

namespace ASIP {

namespace {
std::mutex g_mutex;
std::vector<uint8_t> g_pending;
std::deque<FHData> g_queue;
uint32_t g_frameNo = 0;
TimePoint g_baseTime{};

// 在持锁状态下把一块数据封装成 FHData 帧（含帧号、时间、频点）并入发送队列。
void emitFrameLocked(const uint8_t* data, size_t length) {
    FHData frame{};
    frame.iFrameNo = g_frameNo;
    frame.nIndexFreq = static_cast<uint32_t>(g_frameNo % g_hopSet.Size());
    frame.nFreq = g_hopSet.ResolveFrequencyKHz(frame.nIndexFreq);

    const TimePoint frameTime =
        g_baseTime + std::chrono::milliseconds(static_cast<int64_t>(g_frameNo) * TX_FRAME_INTERVAL_MS);
    const auto us =
        std::chrono::duration_cast<std::chrono::microseconds>(frameTime.time_since_epoch()).count();
    frame.nTimeSec = static_cast<uint32_t>(us / 1000000);
    frame.nTimeNSec = static_cast<uint32_t>((us % 1000000) * 1000);

    if (length > TX_DATA_SIZE) length = TX_DATA_SIZE;
    std::memcpy(frame.nSData, data, length);

    g_queue.push_back(frame);
    ++g_frameNo;
}

// 在持锁状态下追加业务字节，按 18 字节切分为 FHData 帧并保留不足一帧的余量。
void appendBytesLocked(const uint8_t* data, int length) {
    if (data == nullptr || length <= 0) return;
    g_pending.insert(g_pending.end(), data, data + length);
    size_t offset = 0;
    while (g_pending.size() - offset >= TX_DATA_SIZE) {
        emitFrameLocked(g_pending.data() + offset, TX_DATA_SIZE);
        offset += TX_DATA_SIZE;
    }
    if (offset > 0) {
        g_pending.erase(g_pending.begin(), g_pending.begin() + static_cast<std::ptrdiff_t>(offset));
    }
}
}  // namespace

// 初始化发送状态：清空缓存与帧队列，重置帧号与基准时间（模拟 ASIP::InitTx）。
int InitTx() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_pending.clear();
    g_queue.clear();
    g_frameNo = 0;
    g_baseTime = CurrentUtc();
    return 0;
}

// 接收业务/话音字节流并追加到发送缓存分帧（模拟 ASIP::ProcessTxUpdate）。
int ProcessTxUpdate(const uint8_t* data, int length) {
    std::lock_guard<std::mutex> lock(g_mutex);
    appendBytesLocked(data, length);
    return 0;
}

// 提交发送：把缓存中的剩余字节按 18 字节补零切帧并清空缓存（模拟 ASIP::ProcessTxFinal）。
int ProcessTxFinal(const uint8_t* /*data*/, int /*length*/) {
    // 原代码注释：ProcessTxFinal 只提交结束状态，不重复提交业务数据
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_pending.empty()) {
        // 剩余字节连续切帧，末帧补 0 到 18 字节
        const size_t remainder = g_pending.size() % TX_DATA_SIZE;
        if (remainder != 0) {
            g_pending.resize(g_pending.size() + (TX_DATA_SIZE - remainder), 0);
        }
        size_t offset = 0;
        while (offset < g_pending.size()) {
            emitFrameLocked(g_pending.data() + offset, TX_DATA_SIZE);
            offset += TX_DATA_SIZE;
        }
        g_pending.clear();
    }
    return 0;
}

// 从发送队列取出若干 FHData 帧给调用方，并回写实际取出数量（模拟 ASIP::GetOutTxData）。
int GetOutTxData(FHData* buffer, int& count) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (buffer == nullptr || count <= 0) {
        count = 0;
        return 0;
    }
    int produced = 0;
    while (produced < count && !g_queue.empty()) {
        buffer[produced++] = g_queue.front();
        g_queue.pop_front();
    }
    count = produced;
    return 0;
}

}  // namespace ASIP

// ============================================================
// FPGA 协议组帧（沿用 Radio_send.cpp 的 FpgaProtocol）
// ============================================================

class FpgaProtocol {
public:
    // 将频率（kHz）按协议公式换算为 FPGA 使用的 32 位频率字。
    static uint32_t FrequencyKHzToWord(uint32_t frequencyKHz) {
        const uint64_t frequencyHz = static_cast<uint64_t>(frequencyKHz) * 1000ULL;
        const uint64_t word = frequencyHz * (1ULL << 32) / FREQUENCY_REFERENCE_HZ;
        return static_cast<uint32_t>(word & 0xFFFFFFFFULL);
    }

    // 构建 TX 时间设置帧（帧类型 0x0005，携带序号、UTC 时间、设置模式）。
    static std::array<uint8_t, TX_FRAME_SIZE> BuildTimeSetFrame(
        uint16_t sequence, TimePoint time, uint32_t setMode = 1) {
        std::array<uint8_t, TX_FRAME_SIZE> frame{};
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));
        WriteU16BE(frame.data() + 4, TX_TIME_SET);
        WriteU16BE(frame.data() + 6, sequence);
        EncodeTime(frame.data() + 8, time);
        WriteU32BE(frame.data() + 16, setMode);
        return frame;
    }

    // 构建 TX 数据帧（帧类型 0x0002，携带 FHData 的帧号、时间、频率与 18 字节数据）。
    static std::array<uint8_t, TX_FRAME_SIZE> BuildDataFrame(
        const FHData& fh, uint32_t frequencyKHz) {
        std::array<uint8_t, TX_FRAME_SIZE> frame{};
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));
        WriteU16BE(frame.data() + 4, TX_DATA);
        WriteU16BE(frame.data() + 6, static_cast<uint16_t>(fh.iFrameNo & 0xFFFFU));

        const auto us =
            static_cast<uint64_t>(fh.nTimeSec) * 1000000ULL + fh.nTimeNSec / 1000ULL;
        const TimePoint frameTime{std::chrono::microseconds(us)};
        EncodeTime(frame.data() + 8, frameTime);

        WriteU32BE(frame.data() + 16, FrequencyKHzToWord(frequencyKHz));
        std::memcpy(frame.data() + 20, fh.nSData, TX_DATA_SIZE);
        return frame;
    }

    // 构建 TX 结束帧（帧类型 0x0003，携带结束序号、时间、频率字与固定结束数据）。
    static std::array<uint8_t, TX_FRAME_SIZE> BuildEndFrame(
        uint16_t sequence, TimePoint endTime, uint32_t frequencyWord) {
        std::array<uint8_t, TX_FRAME_SIZE> frame{};
        std::memcpy(frame.data(), FPGA_TX_HEADER, sizeof(FPGA_TX_HEADER));
        WriteU16BE(frame.data() + 4, TX_END);
        WriteU16BE(frame.data() + 6, sequence);
        EncodeTime(frame.data() + 8, endTime);
        WriteU32BE(frame.data() + 16, frequencyWord);
        std::memcpy(frame.data() + 20, END_DATA, sizeof(END_DATA));
        return frame;
    }
};

// 话音下行业务包：AA55 2001 LEN(2字节大端) + PCM
static std::vector<uint8_t> BuildVoiceDownlinkPacket(const std::vector<uint8_t>& pcm) {
    if (pcm.empty() || pcm.size() > 0x12C0) {
        throw std::runtime_error("voice packet length must be 1..4800 bytes");
    }
    std::vector<uint8_t> packet(VOICE_PACKET_HEADER_BYTES + pcm.size());
    packet[0] = 0xAA;
    packet[1] = 0x55;
    packet[2] = 0x20;
    packet[3] = 0x01;
    packet[4] = static_cast<uint8_t>((pcm.size() >> 8) & 0xFF);
    packet[5] = static_cast<uint8_t>(pcm.size() & 0xFF);
    std::memcpy(packet.data() + VOICE_PACKET_HEADER_BYTES, pcm.data(), pcm.size());
    return packet;
}

// ============================================================
// TCP 客户端（跨平台）
// ============================================================

class TcpClient {
public:
    // 默认构造 TCP 客户端。
    TcpClient() = default;
    // 析构时自动关闭 TCP 连接。
    ~TcpClient() { Close(); }

    // 解析地址并连接 FPGA 的 TCP 服务，成功后启用 TCP_NODELAY。
    void Connect(const std::string& ip, uint16_t port) {
        if (m_socket != kInvalidSocket) return;

        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        addrinfo* addresses = nullptr;
        const std::string portText = std::to_string(port);
        if (getaddrinfo(ip.c_str(), portText.c_str(), &hints, &addresses) != 0) {
            throw std::runtime_error("getaddrinfo failed for " + ip + ":" + portText);
        }

        SocketHandle connected = kInvalidSocket;
        for (addrinfo* address = addresses; address != nullptr; address = address->ai_next) {
            connected = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
            if (connected == kInvalidSocket) continue;
            if (connect(connected, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0) {
                break;
            }
            CloseHandle(connected);
            connected = kInvalidSocket;
        }
        freeaddrinfo(addresses);

        if (connected == kInvalidSocket) {
            throw std::runtime_error("failed to connect FPGA at " + ip + ":" + portText);
        }
        m_socket = connected;
        int noDelay = 1;
        setsockopt(m_socket, IPPROTO_TCP, TCP_NODELAY,
                   reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
        m_ip = ip;
        m_port = port;
    }

    // 判断当前是否已建立 TCP 连接。
    bool IsConnected() const { return m_socket != kInvalidSocket; }

    // 线程安全地循环发送，直到整段数据全部写入 socket。
    void SendAll(const uint8_t* data, size_t length) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_socket == kInvalidSocket) throw std::runtime_error("TCP socket is not connected");
        size_t sent = 0;
        while (sent < length) {
#ifdef _WIN32
            const int ret = send(m_socket, reinterpret_cast<const char*>(data + sent),
                                 static_cast<int>(length - sent), 0);
#else
            const ssize_t ret = send(m_socket, data + sent, length - sent, 0);
#endif
            if (ret <= 0) throw std::runtime_error("TCP send failed");
            sent += static_cast<size_t>(ret);
        }
    }

    // 线程安全地关闭 TCP 连接并重置 socket 状态。
    void Close() {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_socket == kInvalidSocket) return;
        CloseHandle(m_socket);
        m_socket = kInvalidSocket;
    }

private:
    // 跨平台关闭底层 socket 句柄。
    static void CloseHandle(SocketHandle handle) {
#ifdef _WIN32
        closesocket(handle);
#else
        close(handle);
#endif
    }

    SocketHandle m_socket = kInvalidSocket;
    std::string m_ip;
    uint16_t m_port = 0;
    std::mutex m_mutex;
};

// ============================================================
// 发送端：数据下发 + 实时话音流
// ============================================================

class RadioTx {
public:
    // 构造发送器，保存 FPGA 地址、端口与 no-fpga 开关。
    RadioTx(std::string fpgaIp, uint16_t fpgaPort, bool noFpga = false)
        : m_fpgaIp(std::move(fpgaIp)), m_fpgaPort(fpgaPort), m_noFpga(noFpga) {}

    // 建立发送器状态并连接 FPGA（no-fpga 模式下只打印提示，不连接）。
    void Connect() {
        if (m_noFpga) {
            std::cout << "[bridge] no-fpga mode：跳过 FPGA 下发，公共对讲仍会回传"
                      << std::endl;
            return;
        }
        m_fpga.Connect(m_fpgaIp, m_fpgaPort);
        std::cout << "[bridge] connected FPGA " << m_fpgaIp << ":" << m_fpgaPort << std::endl;
    }

    // 判断当前是否可以向 FPGA 发送数据（no-fpga 模式始终为 false）。
    bool IsConnected() const { return !m_noFpga && m_fpga.IsConnected(); }

    struct DataResult {
        size_t bytes = 0;
        size_t frames = 0;
    };

    struct VoiceResult {
        size_t alawBytes = 0;
        size_t pcmBytes = 0;
        size_t segments = 0;
        size_t frames = 0;
        int durationMs = 0;
    };

    // 数据下发：沿用 Run() 中「SendTimeSet → InitTx → ProcessTxUpdate → ProcessTxFinal → SendEnd」顺序
    DataResult SendData(const std::vector<uint8_t>& payload) {
        if (payload.empty()) throw std::runtime_error("data payload is empty");
        EnsureConnected();

        SendTimeSet();
        const int initRet = ASIP::InitTx();
        if (initRet != 0) throw std::runtime_error("InitTx failed: " + std::to_string(initRet));

        m_framesSent = 0;
        m_lastFrame = FHData{};
        m_hasLastFrame = false;

        size_t offset = 0;
        while (offset < payload.size()) {
            const size_t remaining = payload.size() - offset;
            const size_t chunk = std::min<size_t>(TX_UPDATE_DATA_SIZE, remaining);
            const int updateRet =
                ASIP::ProcessTxUpdate(payload.data() + offset, static_cast<int>(chunk));
            if (updateRet != 0) {
                throw std::runtime_error("ProcessTxUpdate failed: " + std::to_string(updateRet));
            }
            offset += chunk;
            DrainAndSendTxFrames();
        }

        const int finalRet = ASIP::ProcessTxFinal(END_DATA, sizeof(END_DATA));
        if (finalRet != 0) {
            throw std::runtime_error("ProcessTxFinal failed: " + std::to_string(finalRet));
        }
        DrainAndSendTxFrames();

        if (!m_hasLastFrame) throw std::runtime_error("algorithm generated no FHData");

        const uint16_t endSequence = static_cast<uint16_t>((m_lastFrame.iFrameNo + 1U) & 0xFFFFU);
        const TimePoint endTime = FhTime(m_lastFrame) + std::chrono::milliseconds(TX_END_INTERVAL_MS);
        const uint32_t freqWord =
            FpgaProtocol::FrequencyKHzToWord(ResolveFrequencyKHz(m_lastFrame));
        SendEnd(endSequence, endTime, freqWord);

        DataResult result;
        result.bytes = payload.size();
        result.frames = m_framesSent;
        return result;
    }

    // 开始讲话：只初始化一次，后续帧持续送入，避免每段重新 InitTx
    void BeginVoice(const std::string& callId) {
        EnsureConnected();
        SendTimeSet();
        const int initRet = ASIP::InitTx();
        if (initRet != 0) throw std::runtime_error("InitTx failed: " + std::to_string(initRet));

        m_voiceCallId = callId;
        m_voiceActive = true;
        m_voicePcm.clear();
        m_voiceA = {};
        m_framesSent = 0;
        m_lastFrame = FHData{};
        m_hasLastFrame = false;
        std::cout << "[bridge] voice start callId=" << callId << std::endl;
    }

    // 接收一帧 A-law（160B），解码成 PCM16 并缓存，满 1600B 发一段
    void PushAlawFrame(const std::vector<uint8_t>& alaw) {
        if (!m_voiceActive) throw std::runtime_error("voice session is not active");
        if (alaw.empty()) throw std::runtime_error("empty alaw frame");

        m_voiceA.alawBytes += alaw.size();
        for (uint8_t sample : alaw) {
            const int16_t pcm = AlawDecodeSample(sample);
            m_voicePcm.push_back(static_cast<uint8_t>(pcm & 0xFF));
            m_voicePcm.push_back(static_cast<uint8_t>((pcm >> 8) & 0xFF));
        }
        m_voiceA.pcmBytes = m_voiceA.pcmBytes + alaw.size() * 2;

        while (m_voicePcm.size() >= VOICE_SEGMENT_BYTES) {
            std::vector<uint8_t> segment(m_voicePcm.begin(),
                                         m_voicePcm.begin() + VOICE_SEGMENT_BYTES);
            m_voicePcm.erase(m_voicePcm.begin(),
                             m_voicePcm.begin() + VOICE_SEGMENT_BYTES);
            SendVoiceSegment(segment);
        }
    }

    // 结束讲话：冲刷尾包 → ProcessTxFinal → 结束标记帧 → SendEnd
    VoiceResult EndVoice() {
        if (!m_voiceActive) throw std::runtime_error("voice session is not active");

        if (!m_voicePcm.empty()) {
            if (m_voicePcm.size() % 2 != 0) m_voicePcm.push_back(0);
            SendVoiceSegment(m_voicePcm);
            m_voicePcm.clear();
        }

        const int finalRet = ASIP::ProcessTxFinal(END_DATA, sizeof(END_DATA));
        if (finalRet != 0) {
            throw std::runtime_error("ProcessTxFinal failed: " + std::to_string(finalRet));
        }
        DrainAndSendTxFrames();

        if (!m_hasLastFrame) {
            m_voiceActive = false;
            throw std::runtime_error("voice session generated no FHData");
        }

        const FHData lastBusinessFrame = m_lastFrame;
        const uint16_t endSequence =
            static_cast<uint16_t>((lastBusinessFrame.iFrameNo + 1U) & 0xFFFFU);
        const TimePoint endTime =
            FhTime(lastBusinessFrame) + std::chrono::milliseconds(TX_END_INTERVAL_MS);
        const uint32_t freqWord =
            FpgaProtocol::FrequencyKHzToWord(ResolveFrequencyKHz(lastBusinessFrame));

        // 话音结束标记：沿用 SentVoiceEndMarker 的做法
        FHData marker = lastBusinessFrame;
        marker.iFrameNo += 1U;
        marker.nTimeNSec += 9U * 1000U * 1000U;
        while (marker.nTimeNSec >= 1000000000U) {
            marker.nTimeNSec -= 1000000000U;
            marker.nTimeSec += 1U;
        }
        std::memcpy(marker.nSData, VOICE_END_MARKER, sizeof(VOICE_END_MARKER));
        SendDataFrames(std::vector<FHData>{marker});

        SendEnd(endSequence, endTime, freqWord);

        VoiceResult result = m_voiceA;
        result.segments = m_voiceSegments;
        result.frames = m_framesSent - 1;  // 去掉结束标记帧
        result.durationMs = static_cast<int>(
            (static_cast<double>(result.pcmBytes) / 2.0 / 8000.0) * 1000.0);

        m_voiceActive = false;
        m_voiceSegments = 0;
        std::cout << "[bridge] voice end callId=" << m_voiceCallId
                  << " pcmBytes=" << result.pcmBytes
                  << " segments=" << result.segments
                  << " frames=" << result.frames
                  << " durationMs=" << result.durationMs << std::endl;
        return result;
    }

private:
    // 确保 FPGA 已连接，未连接时尝试重新建立 TCP 连接。
    void EnsureConnected() {
        if (m_noFpga) return;
        if (!m_fpga.IsConnected()) Connect();
    }

    // 生成下一个递增的帧序号（16 位回绕）。
    uint16_t NextSequence() {
        return static_cast<uint16_t>(m_sequence++);
    }

    // 将 FHData 中的秒/纳秒时间字段转换为 TimePoint。
    static TimePoint FhTime(const FHData& frame) {
        const uint64_t us =
            static_cast<uint64_t>(frame.nTimeSec) * 1000000ULL + frame.nTimeNSec / 1000ULL;
        return TimePoint(std::chrono::microseconds(us));
    }

    // 解析帧使用的频率（kHz）：优先取帧内频率，否则按频点索引查跳频表，并校验范围。
    uint32_t ResolveFrequencyKHz(const FHData& frame) const {
        uint32_t freq = frame.nFreq;
        if (freq == 0) freq = g_hopSet.ResolveFrequencyKHz(frame.nIndexFreq);
        if (freq < 30000U || freq > 87975U) {
            throw std::runtime_error("resolved frequency out of hopset range");
        }
        return freq;
    }

    // 构建并发送 TX 时间设置帧（no-fpga 模式仅打印日志）。
    void SendTimeSet() {
        const auto frame = FpgaProtocol::BuildTimeSetFrame(NextSequence(), CurrentUtc());
        if (!m_noFpga) m_fpga.SendAll(frame.data(), frame.size());
        std::cout << "[bridge] sent TX time set frame" << std::endl;
    }

    // 循环从 ASIP 取出全部待发 FHData 帧并发送给 FPGA。
    void DrainAndSendTxFrames() {
        while (true) {
            FHData buffer[16]{};
            int count = 16;
            const int ret = ASIP::GetOutTxData(buffer, count);
            if (ret < 0 || count < 0 || count > 16) {
                throw std::runtime_error("invalid GetOutTxData result");
            }
            if (count == 0) return;
            SendDataFrames(std::vector<FHData>(buffer, buffer + count));
        }
    }

    // 将 FHData 列表逐帧封装为 FPGA 数据帧并通过 TCP 发送。
    void SendDataFrames(const std::vector<FHData>& frames) {
        for (const FHData& frame : frames) {
            const uint32_t frequencyKHz = ResolveFrequencyKHz(frame);
            const auto fpgaFrame = FpgaProtocol::BuildDataFrame(frame, frequencyKHz);
            if (!m_noFpga) m_fpga.SendAll(fpgaFrame.data(), fpgaFrame.size());
            m_lastFrame = frame;
            m_hasLastFrame = true;
            ++m_framesSent;
        }
    }

    // 将一段 PCM 话音（通常 1600B）封装为下行业务包，按 40B 块送入 ASIP 并发送生成的帧。
    void SendVoiceSegment(const std::vector<uint8_t>& pcm) {
        const std::vector<uint8_t> packet = BuildVoiceDownlinkPacket(pcm);
        constexpr size_t kUpdateChunk = 40;
        size_t payloadOffset = 0;
        while (payloadOffset < pcm.size()) {
            const size_t chunk =
                std::min<size_t>(kUpdateChunk, pcm.size() - payloadOffset);
            const int ret =
                ASIP::ProcessTxUpdate(packet.data() + VOICE_PACKET_HEADER_BYTES + payloadOffset,
                                      static_cast<int>(chunk));
            if (ret != 0) {
                throw std::runtime_error("ProcessTxUpdate(voice) failed: " + std::to_string(ret));
            }
            payloadOffset += chunk;
            DrainAndSendTxFrames();
        }
        ++m_voiceSegments;
        std::cout << "[bridge] voice segment sent: len=" << pcm.size()
                  << " totalPcm=" << m_voiceA.pcmBytes << std::endl;
    }

    // 构建并发送 TX 结束帧。
    void SendEnd(uint16_t sequence, TimePoint endTime, uint32_t frequencyWord) {
        const auto frame = FpgaProtocol::BuildEndFrame(sequence, endTime, frequencyWord);
        if (!m_noFpga) m_fpga.SendAll(frame.data(), frame.size());
        std::cout << "[bridge] sent TX end frame seq=" << sequence
                  << " freqWord=0x" << std::hex << frequencyWord << std::dec << std::endl;
    }

    std::string m_fpgaIp;
    uint16_t m_fpgaPort;
    bool m_noFpga = false;
    TcpClient m_fpga;
    uint32_t m_sequence = 0;

    bool m_voiceActive = false;
    std::string m_voiceCallId;
    std::vector<uint8_t> m_voicePcm;
    size_t m_voiceSegments = 0;
    VoiceResult m_voiceA;

    FHData m_lastFrame{};
    bool m_hasLastFrame = false;
    size_t m_framesSent = 0;
};

// ============================================================
// JSON 极简读取（只覆盖本协议需要的字段）
// ============================================================

// 极简 JSON 解析：提取指定键对应的字符串值（支持常见转义），未找到返回空串。
static std::string JsonGetString(const std::string& line, const std::string& key) {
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
    while (pos < line.size()) {
        char c = line[pos++];
        if (c == '\\' && pos < line.size()) {
            char next = line[pos++];
            switch (next) {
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

// 极简 JSON 解析：提取指定键对应的整数值，解析失败或缺失时返回 fallback。
static long long JsonGetInt(const std::string& line, const std::string& key, long long fallback = 0) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = line.find(pattern);
    if (pos == std::string::npos) return fallback;
    pos = line.find(':', pos + pattern.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size()) return fallback;
    try {
        return std::stoll(line.substr(pos));
    } catch (...) {
        return fallback;
    }
}

// 转义 JSON 字符串中的引号、反斜杠及换行/制表符等特殊字符。
static std::string JsonEscape(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        switch (c) {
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

// ============================================================
// 后台连接服务：TCP + NDJSON
// ============================================================

static constexpr const char* RX_RADIO_CODE = "02";
static constexpr const char* RX_RADIO_NAME = "电台2";

class BridgeServer {
public:
    // 构造后台连接服务，保存监听地址、端口、发送器引用与话音文件保存目录。
    BridgeServer(std::string listenHost, uint16_t listenPort, RadioTx& tx,
                 const std::string& voiceDir)
        : m_listenHost(std::move(listenHost)), m_listenPort(listenPort),
          m_tx(tx), m_voiceDir(voiceDir) {}

    // 绑定指定监听地址并循环接受后台连接，同时启动控制台输入线程。
    void Run() {
        SocketHandle server = socket(AF_INET, SOCK_STREAM, 0);
        if (server == kInvalidSocket) throw std::runtime_error("socket() failed");

        int reuse = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        if (m_listenHost.empty() || m_listenHost == "0.0.0.0" || m_listenHost == "*") {
            address.sin_addr.s_addr = htonl(INADDR_ANY);
        } else {
            address.sin_addr.s_addr = inet_addr(m_listenHost.c_str());
            if (address.sin_addr.s_addr == INADDR_NONE) {
                CloseHandle(server);
                throw std::runtime_error("invalid listen host: " + m_listenHost);
            }
        }
        address.sin_port = htons(m_listenPort);

        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            CloseHandle(server);
            throw std::runtime_error("bind failed on " + m_listenHost + ":" +
                                     std::to_string(m_listenPort));
        }
        if (listen(server, 4) != 0) {
            CloseHandle(server);
            throw std::runtime_error("listen failed");
        }

        std::cout << "[bridge] listening on " << m_listenHost << ":" << m_listenPort
                  << " (NDJSON, backend connects here)" << std::endl;

        std::thread([this]() { InputLoop(); }).detach();

        while (true) {
            sockaddr_in client{};
#ifdef _WIN32
            int clientLen = sizeof(client);
#else
            socklen_t clientLen = sizeof(client);
#endif
            SocketHandle conn = accept(server, reinterpret_cast<sockaddr*>(&client), &clientLen);
            if (conn == kInvalidSocket) continue;

            int noDelay = 1;
            setsockopt(conn, IPPROTO_TCP, TCP_NODELAY,
                       reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
            {
                std::lock_guard<std::mutex> lock(m_clientMutex);
                m_clientConn = conn;
            }
            std::cout << "[bridge] backend connected" << std::endl;
            m_relayId.clear();
            ServeClient(conn);
            {
                std::lock_guard<std::mutex> lock(m_clientMutex);
                if (m_clientConn == conn) m_clientConn = kInvalidSocket;
            }
            CloseHandle(conn);
            std::cout << "[bridge] backend disconnected" << std::endl;
        }
    }

private:
    // 跨平台关闭底层 socket 句柄。
    static void CloseHandle(SocketHandle handle) {
#ifdef _WIN32
        closesocket(handle);
#else
        close(handle);
#endif
    }

    // 线程安全地向指定连接发送一行 NDJSON（自动追加换行符）。
    void SendLine(SocketHandle conn, const std::string& line) {
        std::lock_guard<std::mutex> lock(m_sendMutex);
        const std::string payload = line + "\n";
        size_t sent = 0;
        while (sent < payload.size()) {
#ifdef _WIN32
            const int ret = send(conn, payload.data() + sent,
                                 static_cast<int>(payload.size() - sent), 0);
#else
            const ssize_t ret = send(conn, payload.data() + sent, payload.size() - sent, 0);
#endif
            if (ret <= 0) return;
            sent += static_cast<size_t>(ret);
        }
    }

    // 获取当前已连接的后台客户端并发送一行 NDJSON，未连接时返回 false。
    bool SendToBackend(const std::string& line) {
        SocketHandle conn;
        {
            std::lock_guard<std::mutex> lock(m_clientMutex);
            conn = m_clientConn;
        }
        if (conn == kInvalidSocket) return false;
        SendLine(conn, line);
        return true;
    }

    // 把数据回传给后台，由后台广播到前台界面显示（C++ → 后台 → 前端）
    bool SendRxDataToFrontend(const std::string& text) {
        std::ostringstream out;
        out << "{\"type\":\"rxData\",\"text\":\"" << JsonEscape(text)
            << "\",\"radioCode\":\"" << RX_RADIO_CODE
            << "\",\"radioName\":\"" << JsonEscape(RX_RADIO_NAME) << "\"}";
        return SendToBackend(out.str());
    }

    // ========================================================
    // C++ 控制台：向后台/前台发送数据与模拟话音
    // ========================================================
    // 控制台输入线程：循环读取标准输入，并交给命令解析函数处理。
    void InputLoop() {
        std::cout << "[console] 可用命令：data <文本> 发送到前台 | voice [毫秒] 发送模拟话音 | wav <路径> 发送本地 wav 文件 | help"
                  << std::endl;
        std::string line;
        while (std::getline(std::cin, line)) {
            HandleConsoleLine(line);
        }
    }

    // 打印控制台可用命令及说明。
    void PrintConsoleHelp() {
        std::cout << "[console] data <文本>   向后台发送一条文本数据，前台通讯列表显示为电台消息\n"
                  << "[console] voice [毫秒]  向后台发送一段模拟话音（默认 1500ms），前台实时播放并生成话音记录\n"
                  << "[console] wav <路径>    读取本地 .wav 文件发送到前台，前台生成话音记录并可播放\n"
                  << std::endl;
    }

    // 解析控制台输入的命令并执行：help / data <文本> / voice [毫秒]。
    void HandleConsoleLine(std::string line) {
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        size_t start = 0;
        while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
        if (start > 0) line.erase(0, start);
        if (line.empty()) return;

        if (line == "help") {
            PrintConsoleHelp();
            return;
        }
        if (line.rfind("data", 0) == 0 && (line.size() == 4 || line[4] == ' ' || line[4] == '\t')) {
            std::string text = line.size() > 5 ? line.substr(5) : "";
            size_t textStart = 0;
            while (textStart < text.size() && (text[textStart] == ' ' || text[textStart] == '\t')) {
                ++textStart;
            }
            if (textStart > 0) text.erase(0, textStart);
            if (text.empty()) {
                std::cout << "[console] 用法：data <文本>" << std::endl;
                return;
            }
            if (SendRxDataToFrontend(text)) {
                std::cout << "[tx] 已向后台发送数据 -> " << text << std::endl;
            } else {
                std::cout << "[tx] 发送失败：后台未连接（请确认 Spring Boot 已启动，且 radio.bridge.host 指向本机 IP，端口与桥接监听端口一致）" << std::endl;
            }
            return;
        }
        if (line == "voice" || line.rfind("voice ", 0) == 0) {
            int durationMs = 1500;
            if (line.size() > 6) {
                try {
                    durationMs = std::stoi(line.substr(6));
                } catch (...) {
                    durationMs = 1500;
                }
            }
            durationMs = std::max(200, std::min(10000, durationMs));
            SendSimulatedVoice(durationMs);
            return;
        }
        if (line == "wav" || line.compare(0, 4, "wav ") == 0) {
            const std::string path = line.size() > 3 ? Trim(line.substr(3)) : "";
            if (path.empty()) {
                std::cout << "[console] 用法：wav <本地 .wav 文件路径>" << std::endl;
                return;
            }
            SendLocalWavFile(path);
            return;
        }
        std::cout << "[console] 未知命令：" << line << "（输入 help 查看命令）" << std::endl;
    }

    // 读取本地 .wav 文件，转为浏览器可播放的 PCM16 WAV 后推送给前台。
    void SendLocalWavFile(const std::string& rawPath) {
        std::string path = rawPath;
        if (path.size() >= 2 &&
            ((path.front() == '"' && path.back() == '"') ||
             (path.front() == '\'' && path.back() == '\''))) {
            path = path.substr(1, path.size() - 2);
        }
        const std::filesystem::path filePath = std::filesystem::u8path(path);
        std::ifstream input(filePath, std::ios::binary);
        if (!input) {
            std::cout << "[tx] 无法打开本地 wav 文件：" << path << std::endl;
            return;
        }
        input.seekg(0, std::ios::end);
        const std::streamoff length = input.tellg();
        if (length <= 0 || length > 20 * 1024 * 1024) {
            std::cout << "[tx] 本地 wav 文件为空或超过 20MB 限制：" << path << std::endl;
            return;
        }
        input.seekg(0, std::ios::beg);
        std::string raw(static_cast<size_t>(length), '\0');
        input.read(&raw[0], static_cast<std::streamsize>(length));
        if (!input) {
            std::cout << "[tx] 读取本地 wav 文件失败：" << path << std::endl;
            return;
        }

        ConvertedWav converted;
        std::string error;
        if (!ConvertWavToPcm16(raw, converted, error)) {
            std::cout << "[tx] 解析本地 wav 失败：" << error << std::endl;
            return;
        }

        const std::string fileName = SanitizeFileName(filePath.filename().u8string());
        const std::string payload = Base64Encode(
            reinterpret_cast<const uint8_t*>(converted.bytes.data()), converted.bytes.size());

        std::cout << "[tx] 读取本地 wav: name=" << fileName
                  << " sourceFormat=" << converted.sourceFormat
                  << " sourceBits=" << converted.sourceBits
                  << " sampleRate=" << converted.sampleRate
                  << " channels=" << converted.channels
                  << " durationMs=" << converted.durationMs
                  << " wavBytes=" << converted.bytes.size() << std::endl;

        std::ostringstream out;
        out << "{\"type\":\"rxVoiceFile\",\"fileName\":\"" << JsonEscape(fileName)
            << "\",\"mime\":\"audio/wav\",\"sampleRate\":" << converted.sampleRate
            << ",\"channels\":" << converted.channels
            << ",\"durationMs\":" << converted.durationMs
            << ",\"radioCode\":\"" << RX_RADIO_CODE
            << "\",\"radioName\":\"" << JsonEscape(RX_RADIO_NAME)
            << "\",\"payload\":\"" << payload << "\"}";
        if (!SendToBackend(out.str())) {
            std::cout << "[tx] 发送失败：后台未连接（请先启动 Spring Boot 后端）" << std::endl;
            return;
        }
        std::cout << "[tx] 本地话音已发送到前台 fileName=" << fileName
                  << " durationMs=" << converted.durationMs << std::endl;
    }

    // 合成指定时长的测试话音，按 20ms/160B A-law 帧通过 rxVoice* 消息传回后台供前台播放显示。
    void SendSimulatedVoice(int durationMs) {
        const int frameCount = std::max(1, durationMs / 20);
        const std::string callId = "cpp-voice-" + std::to_string(++m_voiceCallSeq);
        {
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceStart\",\"callId\":\"" << callId
                << "\",\"radioCode\":\"" << RX_RADIO_CODE
                << "\",\"radioName\":\"" << JsonEscape(RX_RADIO_NAME) << "\"}";
            if (!SendToBackend(out.str())) {
                std::cout << "[tx] 发送话音失败：后台未连接（请确认 Spring Boot 已启动，且 radio.bridge.host 指向本机 IP，端口与桥接监听端口一致）" << std::endl;
                return;
            }
        }
        std::cout << "[tx] 开始向后台发送模拟话音 callId=" << callId
                  << " durationMs=" << (frameCount * 20) << std::endl;

        const double twoPi = 6.28318530717958647692;
        int sampleIndex = 0;
        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            std::vector<uint8_t> alaw(ALAW_FRAME_BYTES);
            for (int i = 0; i < ALAW_FRAME_BYTES; ++i) {
                const double t = static_cast<double>(sampleIndex++) / 8000.0;
                // 520Hz 载波 + 4Hz 幅度起伏，听感像测试话音
                const double envelope = 0.55 + 0.45 * std::sin(twoPi * 4.0 * t);
                const double sample = 7000.0 * envelope * std::sin(twoPi * 520.0 * t);
                alaw[i] = AlawEncodeSample(static_cast<int16_t>(sample));
            }
            const std::string frameBase64 = Base64Encode(alaw.data(), alaw.size());
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceFrame\",\"callId\":\"" << callId
                << "\",\"seq\":" << frameIndex
                << ",\"frame\":\"" << frameBase64 << "\"}";
            if (!SendToBackend(out.str())) {
                std::cout << "[tx] 话音帧发送中断：后台连接已断开" << std::endl;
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
        std::cout << "[tx] 模拟话音发送完成 callId=" << callId << std::endl;
    }

    // 持续读取后台连接的字节流，按换行拆分为 NDJSON 并逐条处理。
    void ServeClient(SocketHandle conn) {
        std::string buffer;
        char chunk[4096];
        while (true) {
#ifdef _WIN32
            const int received = recv(conn, chunk, sizeof(chunk), 0);
#else
            const ssize_t received = recv(conn, chunk, sizeof(chunk), 0);
#endif
            if (received <= 0) break;
            buffer.append(chunk, static_cast<size_t>(received));

            size_t newline = 0;
            while ((newline = buffer.find('\n')) != std::string::npos) {
                std::string line = buffer.substr(0, newline);
                buffer.erase(0, newline + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                HandleLine(conn, line);
            }
        }
    }

    // 向后台回复一条带请求 id 和错误描述的 error 消息。
    void ReplyError(SocketHandle conn, long long id, const std::string& message) {
        std::ostringstream out;
        out << "{\"type\":\"error\",\"id\":" << id
            << ",\"message\":\"" << JsonEscape(message) << "\"}";
        SendLine(conn, out.str());
    }

    // 公共对讲组独立于硬件下发。只回传当前 TCP 会话的连续原始帧。
    void Relay(SocketHandle conn, const std::string& line, const std::string& type, long long id) {
        const auto call = JsonGetString(line, "callId");
        if (call.empty() || call.size() > 64 ||
            call.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != std::string::npos)
            throw std::runtime_error("invalid relay callId");
        std::ostringstream event;
        event << "{\"callId\":\"" << call << "\",\"relay\":\"group\",\"type\":\"rxVoice";
        if (type == "voiceStart") {
            if (JsonGetInt(line, "sampleRate", 0) != 8000) throw std::runtime_error("invalid relay rate");
            // 单个 Java 仲裁者的新会话替换因超时遗留的旧会话。
            m_relayId = call;
            m_relaySeq = 0;
            event << "Start\",\"sampleRate\":8000}";
        } else if (call != m_relayId) {
            throw std::runtime_error("inactive relay call");
        } else if (type == "voiceFrame") {
            const auto seq = JsonGetInt(line, "seq", -1);
            const auto frame = JsonGetString(line, "frame");
            if (seq != m_relaySeq || seq >= 3000 || frame.size() != 216 ||
                Base64Decode(frame).size() != ALAW_FRAME_BYTES) throw std::runtime_error("invalid relay frame");
            event << "Frame\",\"seq\":" << seq << ",\"frame\":\"" << JsonEscape(frame) << "\"}";
            ++m_relaySeq;
        } else {
            event << "End\",\"frames\":" << m_relaySeq << "}";
            m_relayId.clear();
        }
        SendLine(conn, event.str());
        if (type != "voiceFrame") {
            std::cout << "[relay] " << type << " callId=" << call << " frames=" << m_relaySeq << std::endl;
            SendLine(conn, "{\"type\":\"" + std::string(type == "voiceStart" ? "voiceStarted" : "voiceResult") +
                "\",\"id\":" + std::to_string(id) + ",\"callId\":\"" + call + "\"}");
        }
    }

    // 解析并分发后台发来的 NDJSON 请求：ping/status/txData/voiceStart/voiceFrame/voiceEnd。
    void HandleLine(SocketHandle conn, const std::string& line) {
        const std::string type = JsonGetString(line, "type");
        const long long id = JsonGetInt(line, "id", 0);

        try {
            if (type == "ping") {
                std::ostringstream out;
                out << "{\"type\":\"pong\",\"id\":" << id << "}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "status") {
                std::ostringstream out;
                out << "{\"type\":\"status\",\"id\":" << id
                    << ",\"payload\":{\"fpgaConnected\":" << (m_tx.IsConnected() ? "true" : "false")
                    << ",\"mode\":\"mock-asip\",\"codec\":\"alaw8k->pcm16-8k\",\"voiceActive\":"
                    << (m_voiceActive ? "true" : "false") << "}}";
                SendLine(conn, out.str());
                return;
            }

            // 公共组附件与话音共用 TCP。每次只处理并返回一个分片，不进入 FPGA 数据协议。
            if (type == "attachmentChunk") {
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
                    std::cout << "[attachment] " << transfer << " seq=" << seq << " bytes=" << data.size() << std::endl;
                return;
            }

            if (type == "txData") {
                std::vector<uint8_t> payload;
                const std::string base64 = JsonGetString(line, "payload");
                const std::string text = JsonGetString(line, "text");
                if (!base64.empty()) {
                    payload = Base64Decode(base64);
                } else if (!text.empty()) {
                    payload.assign(text.begin(), text.end());
                } else {
                    throw std::runtime_error("txData requires payload(base64) or text");
                }

                std::cout << "[rx] 收到前台数据 txData bytes=" << payload.size();
                if (!base64.empty()) {
                    const size_t preview = std::min<size_t>(payload.size(), 64);
                    std::cout << " payload(base64) hex=" << HexDump(payload.data(), preview);
                    if (payload.size() > preview) std::cout << " ...";
                } else {
                    std::cout << " text=\"" << JsonEscape(text) << "\"";
                }
                std::cout << std::endl;

                // 回环：把刚收到的数据原样回传给后台，由后台广播到前台界面显示
                const std::string echoText = base64.empty()
                    ? text
                    : ("HEX: " + HexDump(payload.data(), payload.size()));
                if (SendRxDataToFrontend(echoText)) {
                    std::cout << "[tx] 已将收到的数据回传到前台 -> " << echoText << std::endl;
                } else {
                    std::cout << "[tx] 回传数据失败：后台连接不可用" << std::endl;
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
                && JsonGetString(line, "relay") == "group") {
                Relay(conn, line, type, id);
                return;
            }
            if (type == "voiceStart") {
                const std::string callId = JsonGetString(line, "callId");
                const long long sampleRate = JsonGetInt(line, "sampleRate", 8000);
                std::cout << "[rx] 收到话音开始 voiceStart callId="
                          << (callId.empty() ? "default" : callId)
                          << " sampleRate=" << sampleRate << std::endl;
                if (sampleRate != 8000) throw std::runtime_error("only sampleRate=8000 is supported");
                if (m_voiceActive) throw std::runtime_error("voice session already active");
                m_voiceCallId = callId.empty() ? "default" : callId;
                // 先完成 FPGA 初始化再置会话状态，避免 BeginVoice 失败后残留 active 标记
                m_tx.BeginVoice(m_voiceCallId);
                m_voiceActive = true;

                std::ostringstream out;
                out << "{\"type\":\"voiceStarted\",\"id\":" << id
                    << ",\"callId\":\"" << JsonEscape(m_voiceCallId) << "\""
                    << ",\"sampleRate\":8000,\"codec\":\"alaw\"}";
                SendLine(conn, out.str());
                return;
            }

            if (type == "voiceFrame") {
                const std::string callId = JsonGetString(line, "callId");
                const long long seq = JsonGetInt(line, "seq", 0);
                const std::string frame = JsonGetString(line, "frame");
                if (frame.empty()) throw std::runtime_error("voiceFrame missing frame");
                const std::vector<uint8_t> alaw = Base64Decode(frame);
                std::cout << "[rx] 收到话音帧 voiceFrame callId="
                          << (callId.empty() ? m_voiceCallId : callId)
                          << " seq=" << seq << " bytes=" << alaw.size()
                          << " alaw=" << HexDump(alaw.data(), std::min<size_t>(alaw.size(), 8))
                          << (alaw.size() > 8 ? " ..." : "") << std::endl;
                if (!m_voiceActive) throw std::runtime_error("voice session is not active");
                if (!callId.empty() && callId != m_voiceCallId) {
                    throw std::runtime_error("callId mismatch");
                }
                if (static_cast<int>(alaw.size()) != ALAW_FRAME_BYTES) {
                    throw std::runtime_error("voice frame must be 160 bytes (20ms A-law)");
                }
                m_tx.PushAlawFrame(alaw);
                return;
            }

            if (type == "voiceEnd") {
                const std::string callId = JsonGetString(line, "callId");
                std::cout << "[rx] 收到话音结束 voiceEnd callId="
                          << (callId.empty() ? m_voiceCallId : callId) << std::endl;
                if (!m_voiceActive) throw std::runtime_error("voice session is not active");
                if (!callId.empty() && callId != m_voiceCallId) {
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

            if (type == "voiceFile") {
                const std::string rawName = JsonGetString(line, "fileName");
                const std::string payload = JsonGetString(line, "payload");
                const std::string fileName = SanitizeFileName(
                    rawName.empty() ? "voice_download.wav" : rawName);
                if (payload.empty()) {
                    ReplyError(conn, id, "voiceFile payload 为空或不是合法的 Base64 字符串");
                    return;
                }
                std::vector<uint8_t> bytes;
                try {
                    bytes = Base64Decode(payload);
                } catch (const std::exception&) {
                    ReplyError(conn, id, "voiceFile payload 为空或不是合法的 Base64 字符串");
                    return;
                }
                if (bytes.empty()) {
                    ReplyError(conn, id, "voiceFile payload 解码后为空");
                    return;
                }

                const size_t previewLength = std::min<size_t>(100, bytes.size());
                const std::string first100Hex = HexDump(bytes.data(), previewLength);
                const std::string first100Ascii = ToAsciiPreview(bytes.data(), previewLength);

                std::cout << "[file] 收到前台话音文件 name=" << fileName
                          << " bytes=" << bytes.size() << std::endl;
                std::cout << "[file] 前 " << previewLength << " 字节(HEX): "
                          << first100Hex << std::endl;
                std::cout << "[file] 前 " << previewLength << " 字节(ASCII): "
                          << first100Ascii << std::endl;

                std::error_code dirError;
                const std::filesystem::path dir = std::filesystem::u8path(m_voiceDir);
                std::filesystem::create_directories(dir, dirError);
                if (dirError) {
                    const std::string message = "创建话音保存目录失败: " + dirError.message();
                    std::cout << "[file] " << message << std::endl;
                    ReplyError(conn, id, message);
                    return;
                }
                const std::filesystem::path target = dir / std::filesystem::u8path(fileName);
                std::ofstream output(target, std::ios::binary | std::ios::trunc);
                if (!output) {
                    const std::string message = "无法写入话音文件: " + target.u8string();
                    std::cout << "[file] " << message << std::endl;
                    ReplyError(conn, id, message);
                    return;
                }
                output.write(reinterpret_cast<const char*>(bytes.data()),
                             static_cast<std::streamsize>(bytes.size()));
                output.close();
                if (!output) {
                    const std::string message = "保存话音文件失败: " + target.u8string();
                    std::cout << "[file] " << message << std::endl;
                    ReplyError(conn, id, message);
                    return;
                }

                std::error_code absoluteError;
                const std::filesystem::path absolutePath =
                    std::filesystem::absolute(target, absoluteError);
                const std::string savedPath =
                    absoluteError ? target.u8string() : absolutePath.u8string();
                std::cout << "[file] 已保存话音文件 -> " << savedPath << std::endl;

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
        } catch (const std::exception& error) {
            if (type == "voiceEnd" && JsonGetString(line, "relay") != "group") m_voiceActive = false;
            ReplyError(conn, id, error.what());
        }
    }

    std::string m_listenHost;
    uint16_t m_listenPort;
    RadioTx& m_tx;
    std::string m_voiceDir = "voice_downloads";
    bool m_voiceActive = false;
    std::string m_voiceCallId;
    std::string m_relayId;
    int m_relaySeq = 0;
    std::mutex m_clientMutex;
    std::mutex m_sendMutex;
    SocketHandle m_clientConn = kInvalidSocket;
    uint64_t m_voiceCallSeq = 0;
};

// ============================================================
// 入口
// ============================================================

// 打印命令行用法与协议示例。
static void PrintUsage(const char* program) {
    std::cout
        << "Usage: " << program
        << " [--listen-host 0.0.0.0] [--listen-port 9100] [--voice-dir voice_downloads]"
        << " [--fpga-ip 127.0.0.1] [--fpga-port 5002] [--no-fpga]\n"
        << "  --listen-host: 桥接监听地址，默认 0.0.0.0（允许其他 IP 的 Spring Boot 连接；仅本机可用 127.0.0.1）\n"
        << "  --voice-dir:   前台话音文件保存目录，默认 voice_downloads（相对当前工作目录）\n"
        << "  --no-fpga: 跳过 FPGA 下发，公共对讲仍会回传\n"
        << "  Backend -> bridge: TCP NDJSON, e.g.\n"
        << "    {\"type\":\"status\",\"id\":1}\n"
        << "    {\"type\":\"txData\",\"id\":2,\"text\":\"hello\"}\n"
        << "    {\"type\":\"voiceStart\",\"callId\":\"c1\",\"sampleRate\":8000}\n"
        << "    {\"type\":\"voiceFrame\",\"callId\":\"c1\",\"seq\":0,\"frame\":\"<base64 A-law 160B>\"}\n"
        << "    {\"type\":\"voiceEnd\",\"callId\":\"c1\"}\n";
}

// 程序入口：初始化网络环境，解析命令行参数并启动桥接服务主循环。
int main(int argc, char* argv[]) {
#ifdef _WIN32
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed" << std::endl;
        return 1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    std::string listenHost = "0.0.0.0";
    uint16_t listenPort = 9100;
    std::string voiceDir = "voice_downloads";
    std::string fpgaIp = "127.0.0.1";
    uint16_t fpgaPort = 5002;
    bool noFpga = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if ((arg == "--listen-host" || arg == "--listen-ip") && i + 1 < argc) {
            listenHost = argv[++i];
        } else if (arg == "--listen-port" && i + 1 < argc) {
            listenPort = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (arg == "--voice-dir" && i + 1 < argc) {
            voiceDir = argv[++i];
        } else if (arg == "--fpga-ip" && i + 1 < argc) {
            fpgaIp = argv[++i];
        } else if (arg == "--fpga-port" && i + 1 < argc) {
            fpgaPort = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (arg == "--no-fpga") {
            noFpga = true;
        } else if (arg == "--help" || arg == "-h") {
            PrintUsage(argv[0]);
#ifdef _WIN32
            WSACleanup();
#endif
            return 0;
        } else {
            std::cerr << "unknown argument: " << arg << std::endl;
            PrintUsage(argv[0]);
#ifdef _WIN32
            WSACleanup();
#endif
            return 1;
        }
    }

    int exitCode = 0;
    try {
        RadioTx tx(fpgaIp, fpgaPort, noFpga);
        try {
            tx.Connect();
        } catch (const std::exception& error) {
            std::cerr << "[bridge] FPGA not connected yet: " << error.what()
                      << "（无硬件时可用 --no-fpga 保留公共对讲）" << std::endl;
        }
        BridgeServer server(listenHost, listenPort, tx, voiceDir);
        server.Run();
    } catch (const std::exception& error) {
        std::cerr << "[bridge] fatal: " << error.what() << std::endl;
        exitCode = 1;
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return exitCode;
}

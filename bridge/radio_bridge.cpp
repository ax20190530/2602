// SINCGARS Radio Bridge（纯通讯桥接版）
// ----------------------------------------------------------------------------
// 作用：与 Spring Boot 后台通过 TCP + NDJSON（每行一条 JSON）双向通讯，
//       不连接 FPGA，不做任何硬件/协议模拟。
//
// 后台 -> 桥接（请求，带 id 需回执）：
//   {"type":"ping","id":1}
//   {"type":"status","id":2}
//   {"type":"txData","id":3,"text":"hello"}  或  "payload":"<base64>"
//   {"type":"voiceStart","id":4,"callId":"c1","sampleRate":8000}
//   {"type":"voiceFrame","callId":"c1","seq":0,"frame":"<base64 A-law 160B>"}（无回执）
//   {"type":"voiceEnd","id":5,"callId":"c1"}
//   {"type":"voiceFile","id":6,"fileName":"xxx.wav","payload":"<base64 文件内容>"}
//       桥接端打印文件前 100 字节，并把原始字节按原文件名保存到 --voice-dir 目录
//
// 桥接 -> 后台（主动上报，供前端展示）：
//   {"type":"rxData","text":"...","radioCode":"02","radioName":"电台2"}
//   {"type":"rxVoiceStart","callId":"...","radioCode":"02","radioName":"电台2"}
//   {"type":"rxVoiceFrame","callId":"...","seq":0,"frame":"<base64>"}
//   {"type":"rxVoiceEnd","callId":"...","durationMs":1500}
//   {"type":"rxVoiceFile","fileName":"xxx.wav","mime":"audio/wav","durationMs":7432,
//    "radioCode":"02","radioName":"电台2","payload":"<base64 PCM16 WAV>"}
//       控制台上传本地 .wav 后推送给后台，前台生成话音记录并可播放
//
// 控制台命令：data <文本>（向前台发文本） / voice [毫秒]（向前台发模拟话音）
//             wav <路径>（上传本地 .wav 发到前台播放） / help

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
#endif

static constexpr const char* RADIO_CODE = "02";
static constexpr const char* RADIO_NAME = "电台2";
static constexpr int ALAW_FRAME_BYTES = 160;   // 20ms @ 8kHz/8bit A-law（与前端一致）
static constexpr int ALAW_FRAME_MS = 20;

// ============================================================
// 基础工具
// ============================================================

// 跨平台关闭 socket。
static void CloseSocket(SocketHandle handle) {
#ifdef _WIN32
    closesocket(handle);
#else
    close(handle);
#endif
}

// 线程安全发送：把 data 全部写入连接。
static bool SendAll(SocketHandle conn, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        const int ret = send(conn, data.data() + sent,
                             static_cast<int>(data.size() - sent), 0);
#else
        const ssize_t ret = send(conn, data.data() + sent, data.size() - sent, 0);
#endif
        if (ret <= 0) return false;
        sent += static_cast<size_t>(ret);
    }
    return true;
}

// 标准 Base64 编码（用于话音帧传输）。
static std::string Base64Encode(const uint8_t* data, size_t length) {
    static const char* kChars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((length + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < length) {
        const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8) |
                           static_cast<uint32_t>(data[i + 2]);
        out.push_back(kChars[(v >> 18) & 0x3F]);
        out.push_back(kChars[(v >> 12) & 0x3F]);
        out.push_back(kChars[(v >> 6) & 0x3F]);
        out.push_back(kChars[v & 0x3F]);
        i += 3;
    }
    if (i < length) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < length) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(kChars[(v >> 18) & 0x3F]);
        out.push_back(kChars[(v >> 12) & 0x3F]);
        out.push_back(i + 1 < length ? kChars[(v >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

// 估算 Base64 字符串解码后的字节数（只做统计，不解析内容）。
static size_t Base64DecodedSize(const std::string& text) {
    size_t count = 0;
    for (char c : text) {
        if (c != '=' && c != ' ' && c != '\r' && c != '\n') ++count;
    }
    return count * 3 / 4;
}

// 单个 Base64 字符转 6bit 数值，非法字符返回 -1。
static int Base64Digit(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

// 解码标准 Base64（忽略空白与换行），遇到非法字符返回 false。
static bool Base64Decode(const std::string& text, std::string& out) {
    out.clear();
    out.reserve(text.size() * 3 / 4);
    uint32_t value = 0;
    int bits = -8;
    for (unsigned char c : text) {
        if (c == '=' || c == ' ' || c == '\r' || c == '\n' || c == '\t') continue;
        const int digit = Base64Digit(c);
        if (digit < 0) return false;
        value = (value << 6) | static_cast<uint32_t>(digit);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<char>((value >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return true;
}

// 字节序列转空格分隔的十六进制文本（如 "52 49 46 46"）。
static std::string ToHexBytes(const uint8_t* data, size_t length) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(length * 3);
    for (size_t i = 0; i < length; ++i) {
        if (i > 0) out.push_back(' ');
        out.push_back(kHex[(data[i] >> 4) & 0x0F]);
        out.push_back(kHex[data[i] & 0x0F]);
    }
    return out;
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

// 16 位 PCM -> G.711 A-law（仅用于控制台生成模拟话音）。
static uint8_t AlawEncodeSample(int16_t pcm) {
    int value = pcm;
    const int sign = (value >> 8) & 0x80;
    if (sign != 0) value = -value;
    if (value > 32635) value = 32635;
    value += (sign != 0) ? -8 : 8;

    int exponent = 7;
    for (int mask = 0x4000; (value & mask) == 0 && exponent > 0; exponent -= 1, mask >>= 1) {
    }
    const int mantissa = (value >> (exponent + 3)) & 0x0F;
    return static_cast<uint8_t>(((sign | (exponent << 4) | mantissa) ^ 0x55) & 0xFF);
}

// G.711 A-law -> 16 位 PCM（用于把 A-law WAV 转成浏览器可播放的 PCM16 WAV）。
static int16_t AlawDecodeSample(uint8_t alaw) {
    const int value = (alaw ^ 0x55) & 0xFF;
    const int sign = value & 0x80;
    const int exponent = (value >> 4) & 0x07;
    int sample = ((value & 0x0F) << 4) + 8;
    if (exponent != 0) {
        sample = (sample + 0x100) << (exponent - 1);
    } else {
        sample <<= 1;
    }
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
            // WAVE_FORMAT_EXTENSIBLE：真实编码格式在 SubFormat GUID 前 2 字节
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

// ============================================================
// JSON 极简读取/转义（只覆盖本协议用到的字段）
// ============================================================

// 从一行 JSON 中读取字符串字段，支持常见转义；未找到返回空串。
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
        const char c = line[pos++];
        if (c == '\\' && pos < line.size()) {
            const char next = line[pos++];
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

// 从一行 JSON 中读取整数字段，缺失或解析失败时返回 fallback。
static long long JsonGetInt(const std::string& line, const std::string& key,
                            long long fallback = 0) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = line.find(pattern);
    if (pos == std::string::npos) return fallback;
    pos = line.find(':', pos + pattern.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    try {
        return std::stoll(line.substr(pos));
    } catch (...) {
        return fallback;
    }
}

// 转义 JSON 字符串中的特殊字符。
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
// 桥接服务：监听 TCP，接受后台连接并按 NDJSON 双向通讯
// ============================================================
class BridgeServer {
public:
    BridgeServer(const std::string& listenIp, uint16_t listenPort,
                 const std::string& voiceDir)
        : m_listenIp(listenIp), m_port(listenPort), m_voiceDir(voiceDir) {}

    // 启动监听并接受后台连接（单后台连接，断开后继续等待重连）。
    void Run() {
        in_addr bindAddress{};
        if (m_listenIp == "0.0.0.0" || m_listenIp.empty()) {
            bindAddress.s_addr = htonl(INADDR_ANY);
        } else if (inet_pton(AF_INET, m_listenIp.c_str(), &bindAddress) != 1) {
            throw std::runtime_error("invalid --listen-ip: " + m_listenIp);
        }

        SocketHandle server = socket(AF_INET, SOCK_STREAM, 0);
        if (server == kInvalidSocket) throw std::runtime_error("socket() failed");

        int reuse = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr = bindAddress;
        address.sin_port = htons(m_port);

        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            CloseSocket(server);
            throw std::runtime_error("bind failed on " + m_listenIp + ":" +
                                     std::to_string(m_port));
        }
        if (listen(server, 4) != 0) {
            CloseSocket(server);
            throw std::runtime_error("listen failed");
        }

        std::cout << "[bridge] listening on " << m_listenIp << ":" << m_port
                  << " (TCP NDJSON, waiting for backend)" << std::endl;

        std::thread([this]() { ConsoleLoop(); }).detach();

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
                std::lock_guard<std::mutex> lock(m_mutex);
                m_client = conn;
            }
            std::cout << "[bridge] backend connected" << std::endl;

            ServeClient(conn);

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (m_client == conn) m_client = kInvalidSocket;
            }
            CloseSocket(conn);
            std::cout << "[bridge] backend disconnected" << std::endl;
        }
    }

private:
    // 向指定连接发送一行 NDJSON。
    bool SendLine(SocketHandle conn, const std::string& line) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return SendAll(conn, line + "\n");
    }

    // 向当前后台连接发送一行 NDJSON；未连接时返回 false。
    bool SendToBackend(const std::string& line) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_client == kInvalidSocket) return false;
        return SendAll(m_client, line + "\n");
    }

    // 回复带 id 的 error 消息。
    void ReplyError(SocketHandle conn, long long id, const std::string& message) {
        std::ostringstream out;
        out << "{\"type\":\"error\",\"id\":" << id
            << ",\"message\":\"" << JsonEscape(message) << "\"}";
        SendLine(conn, out.str());
    }

    // 逐行读取后台请求并处理，直到连接断开。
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
                if (!line.empty()) HandleLine(conn, line);
            }
        }
    }

    // 分发后台请求：ping / status / txData / voiceStart / voiceFrame / voiceEnd。
    void HandleLine(SocketHandle conn, const std::string& line) {
        const std::string type = JsonGetString(line, "type");
        const long long id = JsonGetInt(line, "id", 0);

        if (type == "ping") {
            std::ostringstream out;
            out << "{\"type\":\"pong\",\"id\":" << id << "}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "status") {
            std::ostringstream out;
            out << "{\"type\":\"status\",\"id\":" << id
                << ",\"payload\":{\"mode\":\"bridge\",\"radioCode\":\"" << RADIO_CODE
                << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME)
                << "\",\"voiceActive\":" << (m_voiceActive ? "true" : "false")
                << ",\"voiceCallId\":\"" << JsonEscape(m_voiceCallId) << "\"}}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "txData") {
            const std::string text = JsonGetString(line, "text");
            const std::string payload = JsonGetString(line, "payload");
            if (text.empty() && payload.empty()) {
                ReplyError(conn, id, "txData requires text or payload");
                return;
            }
            const size_t bytes = !payload.empty() ? Base64DecodedSize(payload) : text.size();
            std::cout << "[rx] 收到前台数据 bytes=" << bytes;
            if (!text.empty()) std::cout << " text=\"" << text << "\"";
            std::cout << std::endl;

            std::ostringstream out;
            out << "{\"type\":\"txDataResult\",\"id\":" << id
                << ",\"ok\":true,\"bytes\":" << bytes << ",\"frames\":0}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "voiceStart") {
            const std::string callId = JsonGetString(line, "callId");
            m_voiceCallId = callId.empty() ? "default" : callId;
            m_voiceActive = true;
            m_voiceFrames = 0;
            std::cout << "[rx] 收到话音开始 callId=" << m_voiceCallId << std::endl;

            // 回环转发：通知后台向除 A 外的在线会话广播话音开始
            std::ostringstream rx;
            rx << "{\"type\":\"rxVoiceStart\",\"callId\":\"" << JsonEscape(m_voiceCallId)
               << "\",\"radioCode\":\"" << RADIO_CODE
               << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME) << "\"}";
            SendLine(conn, rx.str());

            std::ostringstream out;
            out << "{\"type\":\"voiceStarted\",\"id\":" << id
                << ",\"callId\":\"" << JsonEscape(m_voiceCallId)
                << "\",\"sampleRate\":8000,\"codec\":\"alaw\"}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "voiceFrame") {
            const std::string frame = JsonGetString(line, "frame");
            if (frame.empty()) return;
            ++m_voiceFrames;
            const std::string callId = JsonGetString(line, "callId");
            const std::string activeCallId = callId.empty() ? m_voiceCallId : callId;
            const int seq = JsonGetInt(line, "seq", m_voiceFrames - 1);

            // 原样透传 A-law 帧：C++ → 后台 → 除 A 外的在线会话
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceFrame\",\"callId\":\"" << JsonEscape(activeCallId)
                << "\",\"seq\":" << seq
                << ",\"frame\":\"" << JsonEscape(frame)
                << "\",\"radioCode\":\"" << RADIO_CODE
                << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME) << "\"}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "voiceEnd") {
            const std::string callId = JsonGetString(line, "callId");
            const std::string finalCallId = callId.empty() ? m_voiceCallId : callId;
            const int frames = m_voiceFrames;
            const int durationMs = frames * ALAW_FRAME_MS;
            m_voiceActive = false;
            m_voiceFrames = 0;
            m_voiceCallId.clear();
            std::cout << "[rx] 收到话音结束 callId=" << finalCallId
                      << " frames=" << frames << " durationMs=" << durationMs << std::endl;

            // 回环转发：通知后台广播话音结束并生成接收话音记录
            std::ostringstream rx;
            rx << "{\"type\":\"rxVoiceEnd\",\"callId\":\"" << JsonEscape(finalCallId)
               << "\",\"durationMs\":" << durationMs
               << ",\"radioCode\":\"" << RADIO_CODE
               << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME) << "\"}";
            SendLine(conn, rx.str());

            std::ostringstream out;
            out << "{\"type\":\"voiceResult\",\"id\":" << id
                << ",\"ok\":true,\"callId\":\"" << JsonEscape(finalCallId)
                << "\",\"frames\":" << frames
                << ",\"alawBytes\":" << (frames * ALAW_FRAME_BYTES)
                << ",\"durationMs\":" << durationMs << "}";
            SendLine(conn, out.str());
            return;
        }

        if (type == "voiceFile") {
            const std::string rawName = JsonGetString(line, "fileName");
            const std::string payload = JsonGetString(line, "payload");
            const std::string fileName = SanitizeFileName(
                rawName.empty() ? "voice_download.wav" : rawName);
            std::string decoded;
            if (payload.empty() || !Base64Decode(payload, decoded)) {
                ReplyError(conn, id, "voiceFile payload 为空或不是合法的 Base64 字符串");
                return;
            }

            const size_t previewLength = std::min<size_t>(100, decoded.size());
            const uint8_t* bytes = reinterpret_cast<const uint8_t*>(decoded.data());
            const std::string first100Hex = ToHexBytes(bytes, previewLength);
            const std::string first100Ascii = ToAsciiPreview(bytes, previewLength);

            std::cout << "[file] 收到前台话音文件 name=" << fileName
                      << " bytes=" << decoded.size() << std::endl;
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
            output.write(decoded.data(), static_cast<std::streamsize>(decoded.size()));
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
                << "\",\"bytes\":" << decoded.size()
                << ",\"first100Hex\":\"" << first100Hex
                << "\",\"first100Ascii\":\"" << JsonEscape(first100Ascii)
                << "\",\"savedPath\":\"" << JsonEscape(savedPath) << "\"}";
            SendLine(conn, out.str());
            return;
        }

        ReplyError(conn, id, "unknown message type: " + type);
    }

    // ==================== 控制台：桥接 -> 后台 -> 前台 ====================

    void ConsoleLoop() {
        std::cout << "[console] 可用命令：data <文本> 发送到前台 | voice [毫秒] 发送模拟话音 | wav <路径> 发送本地 wav 文件 | help"
                  << std::endl;
        std::string line;
        while (std::getline(std::cin, line)) {
            HandleConsoleLine(line);
        }
    }

    void PrintConsoleHelp() {
        std::cout << "[console] data <文本>    向后台发送一条文本数据，前台通讯列表显示为电台消息\n"
                  << "[console] voice [毫秒]   向后台发送一段模拟话音（默认 1500ms），前台实时播放并生成话音记录\n"
                  << "[console] wav <路径>     读取本地 .wav 文件发送到前台，前台生成话音记录并可播放\n"
                  << std::endl;
    }

    void HandleConsoleLine(const std::string& raw) {
        const std::string line = Trim(raw);
        if (line.empty()) return;

        if (line == "help") {
            PrintConsoleHelp();
            return;
        }

        if (line == "data" || line.compare(0, 5, "data ") == 0) {
            const std::string text = line.size() > 4 ? Trim(line.substr(4)) : "";
            if (text.empty()) {
                std::cout << "[console] 用法：data <文本>" << std::endl;
                return;
            }
            if (SendRxData(text)) {
                std::cout << "[tx] 已向后台发送数据 -> " << text << std::endl;
            } else {
                std::cout << "[tx] 发送失败：后台未连接（请先启动 Spring Boot 后端）" << std::endl;
            }
            return;
        }

        if (line == "voice" || line.compare(0, 6, "voice ") == 0) {
            int durationMs = 1500;
            if (line.size() > 6) {
                try {
                    durationMs = std::stoi(Trim(line.substr(6)));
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
            << ",\"radioCode\":\"" << RADIO_CODE
            << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME)
            << "\",\"payload\":\"" << payload << "\"}";
        if (!SendToBackend(out.str())) {
            std::cout << "[tx] 发送失败：后台未连接（请先启动 Spring Boot 后端）" << std::endl;
            return;
        }
        std::cout << "[tx] 本地话音已发送到前台 fileName=" << fileName
                  << " durationMs=" << converted.durationMs << std::endl;
    }

    // 主动向后台推送一条 rxData（后端广播到前端通讯列表）。
    bool SendRxData(const std::string& text) {
        std::ostringstream out;
        out << "{\"type\":\"rxData\",\"text\":\"" << JsonEscape(text)
            << "\",\"radioCode\":\"" << RADIO_CODE
            << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME) << "\"}";
        return SendToBackend(out.str());
    }

    // 合成一段指定时长的测试话音，按 20ms/160B A-law 帧通过 rxVoice* 推送给后台。
    void SendSimulatedVoice(int durationMs) {
        const int frameCount = std::max(1, durationMs / ALAW_FRAME_MS);
        const std::string callId = "cpp-voice-" + std::to_string(++m_voiceCallSeq);

        {
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceStart\",\"callId\":\"" << callId
                << "\",\"radioCode\":\"" << RADIO_CODE
                << "\",\"radioName\":\"" << JsonEscape(RADIO_NAME) << "\"}";
            if (!SendToBackend(out.str())) {
                std::cout << "[tx] 发送话音失败：后台未连接（请先启动 Spring Boot 后端）" << std::endl;
                return;
            }
        }
        std::cout << "[tx] 开始向后台发送模拟话音 callId=" << callId
                  << " durationMs=" << (frameCount * ALAW_FRAME_MS) << std::endl;

        const double twoPi = 6.28318530717958647692;
        int sampleIndex = 0;
        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            uint8_t alaw[ALAW_FRAME_BYTES];
            for (int i = 0; i < ALAW_FRAME_BYTES; ++i) {
                const double t = static_cast<double>(sampleIndex++) / 8000.0;
                // 520Hz 载波 + 4Hz 幅度起伏，听感像测试话音
                const double envelope = 0.55 + 0.45 * std::sin(twoPi * 4.0 * t);
                const double sample = 7000.0 * envelope * std::sin(twoPi * 520.0 * t);
                alaw[i] = AlawEncodeSample(static_cast<int16_t>(sample));
            }
            const std::string frameBase64 = Base64Encode(alaw, ALAW_FRAME_BYTES);
            std::ostringstream out;
            out << "{\"type\":\"rxVoiceFrame\",\"callId\":\"" << callId
                << "\",\"seq\":" << frameIndex
                << ",\"frame\":\"" << frameBase64 << "\"}";
            if (!SendToBackend(out.str())) {
                std::cout << "[tx] 话音帧发送中断：后台连接已断开" << std::endl;
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(ALAW_FRAME_MS));
        }

        std::ostringstream out;
        out << "{\"type\":\"rxVoiceEnd\",\"callId\":\"" << callId
            << "\",\"durationMs\":" << (frameCount * ALAW_FRAME_MS) << "}";
        SendToBackend(out.str());
        std::cout << "[tx] 模拟话音发送完成 callId=" << callId << std::endl;
    }

    std::string m_listenIp;
    uint16_t m_port;
    std::string m_voiceDir;
    std::mutex m_mutex;
    SocketHandle m_client = kInvalidSocket;

    bool m_voiceActive = false;
    std::string m_voiceCallId;
    int m_voiceFrames = 0;
    uint64_t m_voiceCallSeq = 0;
};

// ============================================================
// 入口
// ============================================================

static void PrintUsage(const char* program) {
    std::cout
        << "Usage: " << program
        << " [--listen-ip 0.0.0.0] [--listen-port 9100] [--voice-dir voice_downloads]\n"
        << "  --listen-ip:   监听地址，默认 0.0.0.0（允许后端跨机器连接）；仅本机可用 127.0.0.1\n"
        << "  --listen-port: 监听端口，默认 9100（需与后端 radio.bridge.port 一致）\n"
        << "  --voice-dir:   前台话音文件保存目录，默认 voice_downloads（相对当前工作目录）\n"
        << "  控制台命令: data <文本> | voice [毫秒] | wav <本地.wav路径> | help\n";
}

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

    std::string listenIp = "0.0.0.0";
    uint16_t listenPort = 9100;
    std::string voiceDir = "voice_downloads";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--listen-ip" && i + 1 < argc) {
            listenIp = argv[++i];
        } else if (arg == "--listen-port" && i + 1 < argc) {
            listenPort = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (arg == "--voice-dir" && i + 1 < argc) {
            voiceDir = argv[++i];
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
        BridgeServer server(listenIp, listenPort, voiceDir);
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

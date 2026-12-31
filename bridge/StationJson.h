#ifndef SINCGARS_STATION_JSON_H
#define SINCGARS_STATION_JSON_H
#include <string>
#include "config.h"
#include "DataTran.h"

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
        size_t end = 0;
        const long long value = std::stoll(line.substr(pos), &end);
        end = line.find_first_not_of(" \t\r\n", pos + end);
        if (end == std::string::npos || (line[end] != ',' && line[end] != '}')) return fallback;
        return value;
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
#endif

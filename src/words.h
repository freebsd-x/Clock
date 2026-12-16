#pragma once

// Times as they're typed and shown.

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace words {

// "7:30", "730", "7" and "19:05" → minutes of the day.
inline std::optional<int> timeOfDay(const std::string& s) {
    std::string d;
    int h = -1;
    for (const char c : s) {
        if (c >= '0' && c <= '9') d += c;
        else if ((c == ':' || c == '.') && h < 0 && !d.empty() && d.size() <= 2) { h = std::stoi(d); d.clear(); }
        else if (c != ' ') return std::nullopt;
    }
    int m = 0;
    if (h >= 0) { if (d.size() != 2) return std::nullopt; m = std::stoi(d); }
    else if (d.empty() || d.size() > 4) return std::nullopt;
    else if (d.size() <= 2) h = std::stoi(d);
    else { h = std::stoi(d.substr(0, d.size() - 2)); m = std::stoi(d.substr(d.size() - 2)); }
    return h > 23 || m > 59 ? std::nullopt : std::optional(h * 60 + m);
}

// "5" is minutes, "1:30" minutes and seconds, "1:00:00" with hours → seconds.
inline std::optional<int> span(const std::string& s) {
    std::vector<int> n;
    std::string d;
    for (const char c : s + ":") {
        if (c >= '0' && c <= '9') { d += c; if (d.size() > 4) return std::nullopt; }
        else if (c == ':') { if (d.empty() || n.size() == 3) return std::nullopt; n.push_back(std::stoi(d)); d.clear(); }
        else if (c != ' ') return std::nullopt;
    }
    for (size_t i = 1; i < n.size(); ++i) if (n[i] > 59) return std::nullopt;
    const int t = n.size() == 1 ? n[0] * 60 : n.size() == 2 ? n[0] * 60 + n[1] : n[0] * 3600 + n[1] * 60 + n[2];
    return t < 1 || t > 100 * 3600 - 1 ? std::nullopt : std::optional(t);
}

inline std::string clock(int minute) {
    char s[8];
    std::snprintf(s, sizeof(s), "%02d:%02d", minute / 60 % 24, minute % 60);
    return s;
}
inline std::string left(int64_t seconds) {               // "4:05", "1:00:00"
    char s[32];
    if (seconds < 0) seconds = 0;
    if (seconds >= 3600) std::snprintf(s, sizeof(s), "%lld:%02d:%02d", static_cast<long long>(seconds / 3600), static_cast<int>(seconds / 60 % 60), static_cast<int>(seconds % 60));
    else std::snprintf(s, sizeof(s), "%d:%02d", static_cast<int>(seconds / 60), static_cast<int>(seconds % 60));
    return s;
}
inline std::string lap(int64_t ms) { return left(ms / 1000) + "." + static_cast<char>('0' + ms / 100 % 10); }

inline std::string days(uint8_t d) {
    static const char* kNames[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    if (!d) return "Once";
    if (d == 0x7f) return "Every day";
    if (d == 0x1f) return "Weekdays";
    if (d == 0x60) return "Weekends";
    std::string s;
    for (int i = 0; i < 7; ++i) if (d >> i & 1) s += (s.empty() ? "" : ", ") + std::string(kNames[i]);
    return s;
}
inline std::string until(int64_t seconds) {              // "in 7 h 20 min"
    const int64_t m = (seconds + 59) / 60;
    if (m <= 1) return "in a minute";
    if (m >= 48 * 60) return "in " + std::to_string(m / 1440) + " days";
    return "in " + (m >= 60 ? std::to_string(m / 60) + " h" : "") + (m >= 60 && m % 60 ? " " : "") + (m % 60 ? std::to_string(m % 60) + " min" : "");
}

}  // namespace words

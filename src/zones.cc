#include "zones.h"
#include "korean_cities.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <sstream>

namespace zones {

namespace {

int64_t daysTo(int y, int m, int d) {                    // since 1970-01-01
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = static_cast<int>(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
int yearOf(int64_t at) {
    int y = 1970 + static_cast<int>(at / 31556952);
    while (daysTo(y, 1, 1) * 86400 > at) --y;
    while (daysTo(y + 1, 1, 1) * 86400 <= at) ++y;
    return y;
}

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}

class Bytes {
public:
    Bytes(const std::string& s, size_t at) : s_(s), at_(at) {}
    bool has(size_t n) const { return at_ <= s_.size() && n <= s_.size() - at_; }
    int64_t number(int n) {
        uint64_t v = 0;
        for (int i = 0; i < n; ++i) v = v << 8 | static_cast<unsigned char>(s_[at_++]);
        return n == 4 ? static_cast<int32_t>(static_cast<uint32_t>(v)) : n == 1 ? static_cast<int64_t>(v) : static_cast<int64_t>(v);
    }
    size_t at() const { return at_; }
    void skip(size_t n) { at_ += n; }
private:
    const std::string& s_;
    size_t at_;
};

}  // namespace

std::optional<Zone> Zone::read(const std::string& b) {
    if (b.size() > 1u << 20) return std::nullopt;
    size_t at = 0;
    for (const int wide : {4, 8}) {
        Bytes in(b, at);
        if (!in.has(44) || b.compare(at, 4, "TZif") != 0) return std::nullopt;
        const char version = b[at + 4];
        in.skip(20);
        uint32_t n[6];                                   // isut, isstd, leap, time, type, char
        for (auto& x : n) { x = static_cast<uint32_t>(in.number(4)); if (x > 100000) return std::nullopt; }
        const size_t size = n[3] * static_cast<size_t>(wide) + n[3] + n[4] * 6ul + n[5] + n[2] * static_cast<size_t>(wide + 4) + n[1] + n[0];
        if (!in.has(size)) return std::nullopt;
        if (wide == 4 && version >= '2') { at = in.at() + size; continue; }   // (the first part is for old programs)
        Zone z;
        for (uint32_t i = 0; i < n[3]; ++i) z.times_.push_back(in.number(wide));
        std::vector<size_t> types;
        for (uint32_t i = 0; i < n[3]; ++i) types.push_back(static_cast<size_t>(in.number(1)));
        std::vector<int> offsets;
        for (uint32_t i = 0; i < n[4]; ++i) {
            const int64_t o = in.number(4);
            in.skip(2);
            if (o < -26 * 3600 || o > 26 * 3600) return std::nullopt;
            offsets.push_back(static_cast<int>(o));
        }
        if (offsets.empty() || !std::is_sorted(z.times_.begin(), z.times_.end())) return std::nullopt;
        z.first_ = offsets[0];
        for (const size_t t : types) { if (t >= offsets.size()) return std::nullopt; z.offsets_.push_back(offsets[t]); }
        if (wide == 8) {
            const size_t from = at + 44 + size;
            if (from < b.size() && b[from] == '\n')
                if (const size_t end = b.find('\n', from + 1); end != std::string::npos) z.after_ = rule(b.substr(from + 1, end - from - 1));
        }
        return z;
    }
    return std::nullopt;
}

// "KST-9", "EST5EDT,M3.2.0,M11.1.0", "<-03>3<-02>,M3.5.0/-2,M10.5.0/-1"
std::optional<Zone::Rule> Zone::rule(const std::string& s) {
    size_t i = 0;
    auto name = [&] {
        const size_t from = i;
        if (i < s.size() && s[i] == '<') { i = s.find('>', i); if (i == std::string::npos) { i = s.size(); return false; } ++i; return true; }
        while (i < s.size() && ((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= 'a' && s[i] <= 'z'))) ++i;
        return i > from;
    };
    auto number = [&](int& v) {
        const size_t from = i;
        v = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9' && i - from < 4) v = v * 10 + (s[i++] - '0');
        return i > from;
    };
    auto time = [&](int& seconds) {
        int sign = 1, v = 0;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) sign = s[i++] == '-' ? -1 : 1;
        if (!number(v)) return false;
        seconds = v * 3600;
        for (const int unit : {60, 1}) {
            if (i >= s.size() || s[i] != ':') break;
            ++i;
            if (!number(v)) return false;
            seconds += v * unit;
        }
        seconds *= sign;
        return true;
    };
    auto change = [&](Change& c) {
        if (s.compare(i, 2, ",M") != 0) return false;
        i += 2;
        if (!number(c.month) || s.compare(i, 1, ".") != 0 || !number((++i, c.week)) || s.compare(i, 1, ".") != 0 || !number((++i, c.day))) return false;
        c.seconds = 7200;
        if (i < s.size() && s[i] == '/' && !time((++i, c.seconds))) return false;
        return c.month >= 1 && c.month <= 12 && c.week >= 1 && c.week <= 5 && c.day <= 6;
    };
    Rule r;
    int v = 0;
    if (!name() || !time(v)) return std::nullopt;
    r.standard = -v;
    if (i == s.size()) return r;
    if (!name()) return std::nullopt;
    r.summer = r.standard + 3600;
    if (i < s.size() && s[i] != ',') { if (!time(v)) return std::nullopt; r.summer = -v; }
    r.twice = change(r.begins) && change(r.ends) && i == s.size();
    return r.twice ? std::optional(r) : std::nullopt;
}

int Zone::offset(int64_t at) const {
    if (!times_.empty() && at < times_.front()) return first_;
    if (!times_.empty() && (at < times_.back() || !after_)) return offsets_[static_cast<size_t>(std::upper_bound(times_.begin(), times_.end(), at) - times_.begin()) - 1];
    if (!after_) return first_;
    const Rule& r = *after_;
    if (!r.twice) return r.standard;
    const int year = yearOf(at + r.standard);
    auto when = [year](const Change& c, int offset) {    // the week-th such day of the month; 5: the last
        const int64_t first = daysTo(year, c.month, 1), next = c.month == 12 ? daysTo(year + 1, 1, 1) : daysTo(year, c.month + 1, 1);
        int64_t day = first + (c.day - static_cast<int>((first + 4) % 7) + 7) % 7 + (c.week - 1) * 7;
        while (day >= next) day -= 7;
        return day * 86400 + c.seconds - offset;
    };
    const int64_t begins = when(r.begins, r.standard), ends = when(r.ends, r.summer);
    const bool summer = begins < ends ? at >= begins && at < ends : at >= begins || at < ends;
    return summer ? r.summer : r.standard;
}

std::vector<City> cities(const std::string& tab, const std::string& countries) {
    std::map<std::string, std::string> names;
    std::istringstream c(countries);
    for (std::string line; std::getline(c, line);) {     // KR	KOR	410	Korea, Republic of
        if (line.size() < 4 || line[0] == '#') continue;
        names[line.substr(0, 2)] = line.substr(line.rfind('\t') + 1);
    }
    std::vector<City> out;
    std::istringstream in(tab);
    for (std::string line; std::getline(in, line);) {    // KR	+3733+12658	Asia/Seoul	(a remark)
        if (line.size() < 4 || line[0] == '#') continue;
        const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos) continue;
        City x;
        x.zone = line.substr(b + 1, line.find('\t', b + 1) - b - 1);
        x.name = x.zone.substr(x.zone.rfind('/') + 1);
        std::replace(x.name.begin(), x.name.end(), '_', ' ');
        const auto n = names.find(line.substr(0, 2));
        x.country = n == names.end() ? line.substr(0, 2) : n->second;
        if (const size_t comma = x.country.find(','); comma != std::string::npos) x.country = x.country.substr(0, comma);
        if (x.country.starts_with("United Kingdom")) x.country = "United Kingdom";
        if (const auto* k = std::find_if(std::begin(kKoreanCities), std::end(kKoreanCities), [&](const KoreanCity& c) { return c.zone == x.zone; }); k != std::end(kKoreanCities)) {
            x.korean = k->name;
            x.korean_country = k->country;
            x.also = k->also;
        }
        out.push_back(std::move(x));
    }
    std::sort(out.begin(), out.end(), [](const City& p, const City& q) { return p.name < q.name; });
    return out;
}

std::vector<City> search(const std::vector<City>& all, const std::string& words, size_t most) {
    const std::string w = lower(words);
    std::vector<City> out;
    if (w.find_first_not_of(' ') == std::string::npos) return out;
    for (const bool starts : {true, false})
        for (const auto& c : all) {
            if (out.size() >= most) return out;
            const bool begins = lower(c.name).starts_with(w) || c.korean.starts_with(w);
            if (begins == starts && (begins || lower(c.name + " " + c.country + " " + c.korean + " " + c.korean_country + " " + c.also).find(w) != std::string::npos)) out.push_back(c);
        }
    return out;
}

std::string ahead(int s) {
    if (s == 0) return "same time";
    const int m = std::abs(s) / 60;
    std::string t = s > 0 ? "+" : "−";
    if (m / 60) t += std::to_string(m / 60) + " h";
    if (m % 60) t += (m / 60 ? " " : "") + std::to_string(m % 60) + " min";
    return t;
}

}  // namespace zones

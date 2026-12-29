#pragma once

// What time it is elsewhere, from the system's time zone files. The C library can only be
// in one zone at a time, and can't open files in the sandbox: so they're read here.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zones {

class Zone {
public:
    // What's in such a file (/usr/share/zoneinfo/Asia/Seoul).
    static std::optional<Zone> read(const std::string& bytes);
    // Seconds ahead of UTC, at that time.
    [[nodiscard]] int offset(int64_t at) const;

private:
    struct Change { int month = 0, week = 0, day = 0, seconds = 0; };   // "M3.2.0/2"
    struct Rule { int standard = 0, summer = 0; bool twice = false; Change begins, ends; };
    static std::optional<Rule> rule(const std::string& s);

    std::vector<int64_t> times_;
    std::vector<int>     offsets_;      // from each of those times on
    int                  first_ = 0;    // before them
    std::optional<Rule>  after_;        // after them
};

struct City {
    std::string zone, name, country;
    std::string korean, korean_country;     // "": as in English
    std::string also;                       // others it's found by: "Beijing" for Shanghai
    [[nodiscard]] const std::string& shown(bool in_korean) const { return in_korean && !korean.empty() ? korean : name; }
    [[nodiscard]] const std::string& shownCountry(bool in_korean) const { return in_korean && !korean_country.empty() ? korean_country : country; }
};
// From zone.tab, and iso3166 for the countries' names; by name.
std::vector<City> cities(const std::string& zone_tab, const std::string& countries);
// Those whose name or country has the words in it, in either language, the ones starting so first.
std::vector<City> search(const std::vector<City>& all, const std::string& words, size_t most);

// "+3 h", "−8 h 30 min", "same time"
std::string ahead(int seconds);

}  // namespace zones

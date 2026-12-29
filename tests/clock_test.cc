#include "../src/korean_cities.h"
#include "../src/words.h"
#include "../src/zones.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

using namespace zones;

namespace {
std::string file(const std::string& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}
const std::string kDir = "/usr/share/zoneinfo/";
}  // namespace

// The C library says the same, for every zone there is, from 1960 to 2070.
TEST(Zones, AsTheSystemSaysIt) {
    const auto all = cities(file(kDir + "zone.tab"), file("/usr/share/misc/iso3166"));
    if (all.empty()) GTEST_SKIP() << "no time zones here";
    size_t compared = 0;
    for (const auto& c : all) {
        const auto z = Zone::read(file(kDir + c.zone));
        ASSERT_TRUE(z) << c.zone;
        ::setenv("TZ", c.zone.c_str(), 1);
        ::tzset();
        for (int64_t t = -315619200; t < 3187296000; t += 1234567 * 4) {
            const std::time_t at = t;
            std::tm tm{};
            ::localtime_r(&at, &tm);
            ASSERT_EQ(tm.tm_gmtoff, z->offset(t)) << c.zone << " at " << t;
            ++compared;
        }
    }
    EXPECT_GT(compared, 100000u);
    ::unsetenv("TZ");
}

TEST(Zones, TheHourItChanges) {
    const auto z = Zone::read(file(kDir + "Europe/London"));
    if (!z) GTEST_SKIP();
    EXPECT_EQ(0, z->offset(1774745999));                    // 2026-03-29 00:59:59
    EXPECT_EQ(3600, z->offset(1774746000));
    EXPECT_EQ(3600, z->offset(2571872399));                 // 2051-07-…: by the rule, summer
    EXPECT_EQ(0, z->offset(2556144000));                    // 2051-01-01: and winter
}

TEST(Zones, NotSuchAFile) {
    EXPECT_FALSE(Zone::read(""));
    EXPECT_FALSE(Zone::read("TZif2"));
    const std::string good = file(kDir + "America/New_York");
    for (size_t n = 0; n < good.size(); n += 3) (void)Zone::read(good.substr(0, n));
    for (size_t i = 0; i < good.size(); i += 5) {
        std::string bad = good;
        bad[i] = static_cast<char>(bad[i] ^ 0xff);
        if (const auto z = Zone::read(bad)) (void)z->offset(1800000000);
    }
}

TEST(Cities, FoundByNameOrCountry) {
    const auto all = cities("# x\nKR\t+3733+12658\tAsia/Seoul\nUS\t+404251-0740023\tAmerica/New_York\tEastern\nKP\t+1\tAsia/Pyongyang\n", "KR\tKOR\t410\tKorea, Republic of\nUS\tUSA\t840\tUnited States of America\n");
    ASSERT_EQ(3u, all.size());
    EXPECT_EQ("New York", all[0].name);
    EXPECT_EQ("Korea", search(all, "seo", 5).at(0).country);
    EXPECT_EQ("America/New_York", search(all, "united", 5).at(0).zone);
    EXPECT_TRUE(search(all, "  ", 5).empty());
    EXPECT_EQ("KP", search(all, "pyong", 5).at(0).country);
}

TEST(Cities, ByTheirKoreanNames) {
    const auto all = cities(file(kDir + "zone.tab"), file("/usr/share/misc/iso3166"));
    if (all.empty()) GTEST_SKIP() << "no time zones here";
    const auto first = [&](const std::string& w) { const auto f = search(all, w, 6); return f.empty() ? std::string{} : f[0].zone; };
    EXPECT_EQ("Asia/Tokyo", first("도쿄"));
    EXPECT_EQ("Asia/Tokyo", first("도"));
    EXPECT_EQ("Asia/Shanghai", first("베이징"));
    EXPECT_EQ("Asia/Shanghai", first("beijing"));
    EXPECT_EQ("Europe/Paris", first("프랑스"));
    EXPECT_EQ("America/New_York", first("워싱턴"));
    EXPECT_EQ("Asia/Kabul", first("kabul"));
    EXPECT_EQ("", first("없는도시"));
    const auto tokyo = search(all, "tokyo", 1).at(0);
    EXPECT_EQ("도쿄", tokyo.shown(true));
    EXPECT_EQ("도쿄", koreanName("Asia/Tokyo"));
    EXPECT_EQ("", koreanName("America/Nuuk"));
    EXPECT_EQ("일본", tokyo.shownCountry(true));
    EXPECT_EQ("Tokyo", tokyo.shown(false));
    EXPECT_EQ("Japan", tokyo.shownCountry(false));
    const auto nuuk = search(all, "nuuk", 1).at(0);      // (has none)
    EXPECT_EQ("Nuuk", nuuk.shown(true));
    EXPECT_EQ("Greenland", nuuk.shownCountry(true));
    // Each of the list is a zone there is, once.
    for (const auto& k : kKoreanCities) {
        EXPECT_EQ(1, std::count_if(all.begin(), all.end(), [&](const City& c) { return c.zone == k.zone; })) << k.zone;
        EXPECT_EQ(1, std::count_if(std::begin(kKoreanCities), std::end(kKoreanCities), [&](const KoreanCity& o) { return o.zone == k.zone; })) << k.zone;
    }
}

TEST(Words, Typed) {
    EXPECT_EQ(450, words::timeOfDay("7:30"));
    EXPECT_EQ(450, words::timeOfDay(" 0730 "));
    EXPECT_EQ(420, words::timeOfDay("7"));
    EXPECT_EQ(1145, words::timeOfDay("19:05"));
    for (const char* s : {"", "24:00", "7:5", "7:60", "x", "12345", ":30", "1:2:3"}) EXPECT_FALSE(words::timeOfDay(s)) << s;
    EXPECT_EQ(300, words::span("5"));
    EXPECT_EQ(90, words::span("1:30"));
    EXPECT_EQ(3600, words::span("1:00:00"));
    EXPECT_EQ(5400, words::span("90"));
    for (const char* s : {"", "0", "1:", "1:75", "a", "99999", "1:1:1:1"}) EXPECT_FALSE(words::span(s)) << s;
}

TEST(Words, Shown) {
    EXPECT_EQ("4:05", words::left(245));
    EXPECT_EQ("1:00:00", words::left(3600));
    EXPECT_EQ("1:01.2", words::lap(61299));
    EXPECT_EQ("Weekdays", words::days(0x1f));
    EXPECT_EQ("Mon, Sun", words::days(0x41));
    EXPECT_EQ("in 7 h 20 min", words::until(7 * 3600 + 20 * 60));
    EXPECT_EQ("in 2 h", words::until(7200));
    EXPECT_EQ("in a minute", words::until(5));
    EXPECT_EQ("+5 h 30 min", ahead(19800));
    EXPECT_EQ("−9 h", ahead(-32400));
}

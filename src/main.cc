// Clock — the time in other cities, alarms, timers, and a stopwatch.
//
// Alarms and timers are the desktop's (com.freebsdx.Clock): they ring with this closed, and
// are put off or ended in its window or on the lock screen. The rest is this app's own.

#include "words.h"
#include "zones.h"
#include "shared/protocol.h"
#include "xkit/app_settings.h"
#include "xkit/clock_text.h"
#include "xkit/application.h"
#include "xkit/translator.h"
#include "xkit/local_time.h"
#include "xkit/overlay.h"
#include "xkit/element.h"
#include "xkit/theme.h"
#include "xkit/widget.h"
#include "xkit/xbus_client.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <sys/capsicum.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace fbx::xkit;
using namespace fbx::shared;

namespace {

using Widgets = std::vector<std::shared_ptr<Widget>>;
constexpr ThemeRole kText = ThemeRole::Text, kDim = ThemeRole::TextSecondary, kCard = ThemeRole::Surface, kField = ThemeRole::Background,
                    kBlue = ThemeRole::AccentFill, kOff = ThemeRole::SurfaceRaised;
constexpr size_t kMostSaved = 215, kMostLaps = 99;

std::string readAll(int fd) {
    std::string s;
    struct stat st{};
    if (fd < 0 || ::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > (4 << 20)) return s;
    s.resize(static_cast<size_t>(st.st_size));
    const ssize_t n = ::pread(fd, s.data(), s.size(), 0);
    s.resize(n > 0 ? static_cast<size_t>(n) : 0);
    return s;
}
int64_t milliseconds() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

class Clock {
public:
    // Before the sandbox: the zones' folder, to read in it afterwards.
    Clock() {
        ::tzset();
        zones_ = fbx::xserver::UniqueFd(::open("/usr/share/zoneinfo", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
        cap_rights_t r;
        cap_rights_init(&r, CAP_LOOKUP, CAP_READ, CAP_SEEK, CAP_FSTAT);
        if (zones_.isValid()) (void)::cap_rights_limit(zones_.get(), &r);
        const fbx::xserver::UniqueFd names(::open("/usr/share/misc/iso3166", O_RDONLY | O_CLOEXEC));
        all_ = zones::cities(zoneFile("zone.tab"), readAll(names.get()));
    }

    std::shared_ptr<Widget> build() {
        auto tabs = std::make_shared<SegmentedControlWidget>(std::vector<std::string>{fbx::xkit::tr("Cities"), fbx::xkit::tr("Alarms"), fbx::xkit::tr("Timers"), fbx::xkit::tr("Stopwatch")}, 0, [this](int i) {
            tab_ = i;
            AppSettings::save("tab", std::to_string(i));
            show();
        }, 110.0f);
        tabs_ = tabs;
        status_ = label("", textSize(TextRole::Body), kDim);
        auto top = std::make_shared<FlexRow>(Widgets{tabs, std::make_shared<Spacer>(1, 1, true), status_});
        top->setPadding(12);
        top->setGap(12);
        top->setCrossAxisAlignment(CrossAxisAlignment::Center);
        top->setBackgroundColor(ThemeRole::Surface);
        page_ = std::make_shared<FlexColumn>();
        page_->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        page_->setPadding(16);
        page_->setGap(10);
        auto scroll = std::make_shared<ScrollViewWidget>(page_);
        scroll->setFlexGrow(1.0f);
        // Asked from another app (the Assistant): what it would set, and Allow / Don't
        // Allow. Any app may ask, so nothing is set until Allow here.
        asking_ = label("", textSize(TextRole::Subtitle), kText);
        asking_->setFlexGrow(1.0f);
        ask_row_ = std::make_shared<FlexRow>(Widgets{asking_, button("Allow", [this] { answer(true); }, kBlue),
                                                     button("Don't Allow", [this] { answer(false); })});
        ask_row_->setPadding(0);   // 14 while shown: hidden, padding still takes room
        ask_row_->setGap(8);
        ask_row_->setCrossAxisAlignment(CrossAxisAlignment::Center);
        ask_row_->setBackgroundColor(kCard);
        ask_row_->setVisibility(false);
        auto root = std::make_shared<FlexColumn>(Widgets{top, ask_row_, scroll});
        root->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        root->setBackgroundColor(ThemeRole::Background);

        find_ = field("Add a city", 260);
        find_->setOnChanged([this](const std::string&) { XApplication::post([this] { fillFound(); }); });
        find_->setOnSubmit([this](const std::string& s) {
            const auto f = zones::search(all_, s, 1);
            if (!f.empty()) XApplication::post([this, z = f[0].zone] { addCity(z); });
        });
        found_ = std::make_shared<FlexColumn>();
        found_->setCrossAxisAlignment(CrossAxisAlignment::Start);
        found_->setGap(4);
        length_ = field("Minutes, or 1:30", 150);
        name_ = field("What for (if you like)", 220);
        auto go = [this](const std::string&) { XApplication::post([this] { newTimer(); }); };
        length_->setOnSubmit(go);
        name_->setOnSubmit(go);
        show();
        return root;
    }

    void start(XBusClient& bus, const std::string& what) {
        XApplication::setTitle(fbx::xkit::tr("Clock"));
        const auto open = [this](const std::string& w) {
            if (w.starts_with("ask:")) { asked(w); return true; }
            if (w != "alarms" && w != "timers") return false;
            tab_ = w == "alarms" ? 1 : 2;
            tabs_->setSelected(tab_);
            show();
            return true;
        };
        XApplication::setOnOpen([open](const std::string& w) { (void)open(w); });
        const bool asked = open(what);
        bus.OnBroadcast([this](const XBusMessage& m) {
            if (std::strncmp(m.service_name_, "com.freebsdx.Clock", sizeof(m.service_name_)) == 0) list();
        });
        AppSettings::load("tab", [this, asked](const std::string& v) {
            const int t = std::atoi(v.c_str());
            if (asked || t < 0 || t > 3) return;
            tab_ = t;
            tabs_->setSelected(t);
            show();
        });
        AppSettings::load("cities", [this](const std::string& v) {
            for (size_t i = 0; i < v.size();) {
                const size_t end = std::min(v.find('|', i), v.size());
                (void)keepCity(v.substr(i, end - i));
                i = end + 1;
            }
            show();
        });
        // "started (0: not running) | ms before that"; then the laps, 20 in each.
        AppSettings::load("stopwatch", [this](const std::string& v) {
            long long a = 0, b = 0;
            if (std::sscanf(v.c_str(), "%lld|%lld", &a, &b) != 2 || a < 0 || b < 0 || a > milliseconds()) return;
            began_ = a;
            before_ = b;
            show();
        });
        for (int part = 0; part < 5; ++part)
            AppSettings::load("laps" + std::to_string(part), [this, part](const std::string& v) {
                size_t at = static_cast<size_t>(part) * 20;
                for (size_t i = 0; i < v.size() && at < kMostLaps; ++at) {
                    const size_t end = std::min(v.find(' ', i), v.size());
                    if (laps_.size() <= at) laps_.resize(at + 1);
                    laps_[at] = std::strtoll(v.substr(i, end - i).c_str(), nullptr, 36);
                    i = end + 1;
                }
                show();
            });
        XApplication::setOnFrame([this] { tickTock(); });
        list();
    }

    // Esc: the card goes.
    bool key(const InputMessage& e) {
        if (e.type_ != InputEventType::KeyPress || e.value_b_ == 0 || e.value_a_ != 1 || !card_) return false;
        dropCard();
        return true;
    }

private:
    static std::shared_ptr<TextWidget> label(const std::string& s, float size, ThemeRole c, uint32_t weight = 400) {
        auto t = std::make_shared<TextWidget>(fbx::xkit::tr(s), size);   // (in the desktop's language)
        t->setColor(c);
        t->setFontWeight(weight);
        return t;
    }
    static std::shared_ptr<ButtonWidget> button(const std::string& s, std::function<void()> f, ThemeRole back = kOff) {
        auto b = std::make_shared<ButtonWidget>(std::make_shared<TextWidget>(fbx::xkit::tr(s), textSize(TextRole::Body)), std::move(f));
        b->setPadding(9);
        b->setBackgroundColor(back);
        b->setBorderRadius(radius::control);
        return b;
    }
    static std::shared_ptr<Widget> gap() { return std::make_shared<Spacer>(1, 1, true); }
    static std::shared_ptr<TextInputWidget> field(const std::string& hint, float w, const std::string& text = {}) {
        auto f = std::make_shared<TextInputWidget>(text);
        f->setPlaceholder(fbx::xkit::tr(hint));
        f->setAccessibilityLabel(fbx::xkit::tr(hint));
        f->setFontSize(textSize(TextRole::Body));
        f->setFixedSize(w * textScale(), 36.0f * textScale());
        f->setPadding(8);
        f->setCrossAxisAlignment(CrossAxisAlignment::Center);
        f->setBackgroundColor(kField);
        f->setBorderRadius(radius::control);
        return f;
    }
    static std::shared_ptr<FlexRow> row(Widgets in, ThemeRole back = kCard) {
        auto r = std::make_shared<FlexRow>(std::move(in));
        r->setPadding(14);
        r->setGap(10);
        r->setCrossAxisAlignment(CrossAxisAlignment::Center);
        r->setBackgroundColor(back);
        r->setBorderRadius(radius::card);
        return r;
    }
    static std::shared_ptr<FlexColumn> column(Widgets in, float space = 3) {
        auto c = std::make_shared<FlexColumn>(std::move(in));
        c->setGap(space);
        return c;
    }
    static std::shared_ptr<FlexRow> line(Widgets in) { auto r = row(std::move(in)); r->setBackgroundColor(kTransparent); r->setPadding(0); return r; }
    void say(const std::string& s) { status_->setText(fbx::xkit::tr(s)); XApplication::requestFrame(); }

    // ── What's on the page ───────────────────────────────────────────────────

    void show() {
        live_.clear();
        page_->clearChildren();
        if (tab_ == 0) showCities();
        else if (tab_ == 1) showAlarms();
        else if (tab_ == 2) showTimers();
        else showStopwatch();
        XApplication::requestFrame();
    }
    // A text that goes with the time, each frame.
    std::shared_ptr<TextWidget> live(float size, ThemeRole c, uint32_t weight, std::function<std::string()> says) {
        auto t = label(says(), size, c, weight);
        live_.emplace_back(t, std::move(says));
        return t;
    }
    void tickTock() {
        bool any = false;
        for (const auto& [t, says] : live_) if (const std::string s = says(); s != t->text()) { t->setText(s); any = true; }
        if (any) XApplication::requestFrame();
    }

    // ── Cities ───────────────────────────────────────────────────────────────

    [[nodiscard]] std::string zoneFile(const std::string& name) const {
        if (name.empty() || name.size() > 80 || name[0] == '/' || name.find("..") != std::string::npos) return {};
        const fbx::xserver::UniqueFd fd(::openat(zones_.get(), name.c_str(), O_RDONLY | O_CLOEXEC));
        return readAll(fd.get());
    }
    struct City { zones::City is; zones::Zone zone; };
    bool keepCity(const std::string& zone) {
        if (std::any_of(cities_.begin(), cities_.end(), [&](const City& c) { return c.is.zone == zone; })) return true;
        const auto is = std::find_if(all_.begin(), all_.end(), [&](const zones::City& c) { return c.zone == zone; });
        if (is == all_.end() || savedCities().size() + zone.size() + 1 > kMostSaved) return false;
        const auto z = zones::Zone::read(zoneFile(zone));
        if (z) cities_.push_back({*is, *z});
        return z.has_value();
    }
    [[nodiscard]] std::string savedCities() const {
        std::string s;
        for (const auto& c : cities_) s += (s.empty() ? "" : "|") + c.is.zone;
        return s;
    }
    void addCity(const std::string& zone) {
        if (!keepCity(zone)) { say("There's no room for more cities. Remove one first."); return; }
        AppSettings::save("cities", savedCities());
        find_->setText("");
        say("");
        show();
    }
    static int here(int64_t at) {
        const std::time_t t = at;
        std::tm tm{};
        return ::localtime_r(&t, &tm) ? static_cast<int>(tm.tm_gmtoff) : 0;
    }
    static std::string day(int64_t at, int offset) {        // "Thursday, 17 December"
        const std::time_t t = at + offset;
        std::tm tm{};
        char s[48] = "";
        if (::gmtime_r(&t, &tm) && fbx::xkit::korean()) return fbx::xkit::localTime(tm, "", fbx::xkit::kMonthDay | fbx::xkit::kWeekday, false);
        if (::gmtime_r(&t, &tm)) std::strftime(s, sizeof(s), "%A, %e %B", &tm);
        return s;
    }
    static std::string shownClock(int minute) { return fbx::xkit::clockText(minute, XApplication::hour12()); }   // (as the user chose: 12 or 24 hours)
    // words.h's, in the desktop's language.
    static std::string daysShown(uint8_t d) {
        if (!fbx::xkit::korean()) return words::days(d);
        static const char* kNames[] = {"월", "화", "수", "목", "금", "토", "일"};
        if (!d) return "한 번";
        if (d == 0x7f) return "매일";
        if (d == 0x1f) return "평일";
        if (d == 0x60) return "주말";
        std::string s;
        for (int i = 0; i < 7; ++i) if (d >> i & 1) s += (s.empty() ? "" : ", ") + std::string(kNames[i]);
        return s;
    }
    static std::string untilShown(int64_t seconds) {      // "7시간 20분 후"
        if (!fbx::xkit::korean()) return words::until(seconds);
        const int64_t m = (seconds + 59) / 60;
        if (m <= 1) return "1분 후";
        if (m >= 48 * 60) return std::to_string(m / 1440) + "일 후";
        return (m >= 60 ? std::to_string(m / 60) + "시간" : "") + (m >= 60 && m % 60 ? " " : "") + (m % 60 ? std::to_string(m % 60) + "분" : "") + " 후";
    }
    static std::string aheadShown(int s) {
        if (!fbx::xkit::korean()) return zones::ahead(s);
        if (s == 0) return "같은 시간";
        const int m = std::abs(s) / 60;
        std::string t = s > 0 ? "+" : "−";
        if (m / 60) t += std::to_string(m / 60) + "시간";
        if (m % 60) t += (m / 60 ? " " : "") + std::to_string(m % 60) + "분";
        return t;
    }
    static std::string hour(int64_t at, int offset, bool seconds) {
        const int64_t t = ((at + offset) % 86400 + 86400) % 86400;
        std::string s = shownClock(static_cast<int>(t / 60));       // "8:42 PM", "오후 8:42", "20:42"
        if (seconds) s.insert(s.find(':') + 3, std::string(t % 60 < 10 ? ":0" : ":") + std::to_string(t % 60));
        return s;
    }
    void fillFound() {
        found_->clearChildren();
        for (const auto& c : zones::search(all_, find_->text(), 6)) {
            auto b = std::make_shared<ButtonWidget>(label(c.shown(fbx::xkit::korean()) + ", " + c.shownCountry(fbx::xkit::korean()), textSize(TextRole::Body), kText), [this, z = c.zone] { XApplication::post([this, z] { addCity(z); }); });
            b->setPadding(8);
            b->setBackgroundColor(kField);
            b->setBorderRadius(radius::control);
            found_->addChild(b);
        }
        XApplication::requestFrame();
    }
    void showCities() {
        auto now = [] { return static_cast<int64_t>(std::time(nullptr)); };
        auto big = column({label("Here", textSize(TextRole::Body), kDim), live(46.0f, kText, 300, [now] { const auto t = now(); return hour(t, here(t), true); }),
                           live(textSize(TextRole::Body), kDim, 400, [now] { const auto t = now(); return day(t, here(t)); })}, 4);
        page_->addChild(row({big}));
        for (size_t i = 0; i < cities_.size(); ++i) {
            const City& c = cities_[i];
            auto off = [z = c.zone](int64_t t) { return z.offset(t); };
            auto left = column({label(c.is.shown(fbx::xkit::korean()), textSize(TextRole::Subtitle), kText, 600),
                                live(textSize(TextRole::Body), kDim, 400, [now, off, country = c.is.shownCountry(fbx::xkit::korean())] { const auto t = now(); return country + "  ·  " + day(t, off(t)) + "  ·  " + aheadShown(off(t) - here(t)); })});
            auto remove = button("Remove", [this, z = c.is.zone] {
                XApplication::post([this, z] {
                    std::erase_if(cities_, [&](const City& x) { return x.is.zone == z; });
                    AppSettings::save("cities", savedCities());
                    show();
                });
            });
            remove->setAccessibilityLabel(fbx::xkit::trf("Remove {0}", {c.is.shown(fbx::xkit::korean())}));
            page_->addChild(row({left, gap(), live(28.0f, kText, 300, [now, off] { const auto t = now(); return hour(t, off(t), false); }), remove}));
        }
        page_->addChild(line({find_}));
        fillFound();
        page_->addChild(found_);
    }

    // ── Alarms and timers ────────────────────────────────────────────────────

    void list(std::function<void()> then = {}) {
        XApplication::getBus()->Call("com.freebsdx.Clock", static_cast<uint32_t>(ClockOpcode::List), {}, [this, then = std::move(then)](const XBusMessage& m) {
            ClockReply r{};
            std::memcpy(&r, m.payload_, sizeof(r));
            const auto fd = XApplication::getBus()->takeIncomingFd();
            const std::string all = readAll(fd.get());
            if (!r.ok_ || all.size() != r.count_ * sizeof(ClockItem)) return;
            items_.resize(r.count_);
            if (!items_.empty()) std::memcpy(items_.data(), all.data(), all.size());
            for (auto& i : items_) i.label_[sizeof(i.label_) - 1] = '\0';
            std::stable_sort(items_.begin(), items_.end(), [](const ClockItem& a, const ClockItem& b) { return a.minute_ < b.minute_; });
            if (tab_ == 1 || tab_ == 2) show();
            if (then) then();
        });
    }
    template <typename T>
    void ask(ClockOpcode op, const T& what, std::function<void(const ClockReply&)> then = {}) {
        XApplication::getBus()->Call("com.freebsdx.Clock", static_cast<uint32_t>(op), {reinterpret_cast<const uint8_t*>(&what), sizeof(what)}, [this, then = std::move(then)](const XBusMessage& m) {
            ClockReply r{};
            std::memcpy(&r, m.payload_, sizeof(r));
            r.text_[sizeof(r.text_) - 1] = '\0';
            say(r.ok_ ? "" : r.text_);
            if (r.ok_ && then) then(r);
            list();
        });
    }
    void act(uint32_t id, ClockAction a) { ask(ClockOpcode::Act, ClockAct{id, a}); }
    static void put(ClockItem& i, const std::string& label) {
        size_t n = std::min(label.size(), sizeof(i.label_) - 1);
        while (n < label.size() && n && (static_cast<unsigned char>(label[n]) & 0xC0) == 0x80) --n;
        std::memset(i.label_, 0, sizeof(i.label_));
        std::memcpy(i.label_, label.data(), n);
    }

    void showAlarms() {
        bool none = true;
        for (const auto& i : items_) {
            if (i.kind_ != ClockKind::Alarm) continue;
            none = false;
            const bool on = i.on_ || i.snoozed_ || i.ringing_;
            auto says = [i] {
                const std::string what = daysShown(i.days_) + (i.label_[0] ? std::string("  ·  ") + i.label_ : "");
                if (i.ringing_) return what + "  ·  " + fbx::xkit::tr("ringing");
                if (i.snoozed_) return what + "  ·  " + fbx::xkit::trf("snoozed, rings again {0}", {untilShown(i.next_ - std::time(nullptr))});
                return i.on_ && i.next_ ? what + "  ·  " + untilShown(i.next_ - std::time(nullptr)) : what;
            };
            auto left = column({label(shownClock(i.minute_), textSize(TextRole::Display), on ? kText : kDim, 300), live(textSize(TextRole::Body), kDim, 400, says)});
            auto sw = std::make_shared<SwitchWidget>(i.on_ != 0, [this, i](bool b) { ClockItem n = i; n.on_ = b ? 1 : 0; ask(ClockOpcode::Set, n); });
            sw->setAccessibilityLabel(fbx::xkit::trf("{0} alarm", {shownClock(i.minute_)}));
            Widgets w{left, gap()};
            if (i.ringing_ || i.snoozed_) w.push_back(button(i.ringing_ ? "Stop" : "Don't ring again", [this, id = i.id_] { act(id, ClockAction::Stop); }, kBlue));
            w.push_back(button("Edit", [this, i] { edit(i); }));
            w.push_back(sw);
            page_->addChild(row(std::move(w)));
        }
        if (none) page_->addChild(label("There are no alarms. They ring also with this window closed and the screen locked, but not while the computer sleeps or is off.", textSize(TextRole::Body), kDim));
        page_->addChild(line({button("New Alarm", [this] {
            ClockItem i{};
            const std::time_t t = std::time(nullptr);
            std::tm tm{};
            ::localtime_r(&t, &tm);
            i.minute_ = (tm.tm_hour * 60 + 60) % 1440;
            i.on_ = 1;
            edit(i);
        }, kBlue)}));
    }

    void edit(const ClockItem& was) {
        auto i = std::make_shared<ClockItem>(was);
        auto time = field("Time", 132, shownClock(i->minute_));
        time->setFontSize(textSize(TextRole::Title));
        time->setAutofocus(true);
        auto label_field = field("What for (if you like)", 360, was.label_);
        auto note = label("", textSize(TextRole::Body), ThemeRole::Danger);
        auto add = [time](int minutes) {
            return [time, minutes] { time->setText(shownClock((fbx::xkit::clockFrom(time->text()).value_or(420) + minutes + 1440) % 1440)); XApplication::requestFrame(); };
        };
        auto when = line({button("−1 h", add(-60)), button("−5 min", add(-5)), time, button("+5 min", add(5)), button("+1 h", add(60))});
        static const char* kDays[] = {"M", "T", "W", "T", "F", "S", "S"};
        static const char* kKoDays[] = {"월", "화", "수", "목", "금", "토", "일"};
        static const char* kNames[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
        auto days = line({});
        days->setGap(6);
        auto said = label(daysShown(i->days_), textSize(TextRole::Body), kDim);
        for (int d = 0; d < 7; ++d) {
            auto b = button(fbx::xkit::korean() ? kKoDays[d] : kDays[d], {});
            b->setFixedSize(36.0f * textScale(), 36.0f * textScale());
            auto paint = [b = b.get(), i, d] {
                const bool on = i->days_ >> d & 1;
                b->setBackgroundColor(on ? kBlue : kOff);
                b->setAccessibilityLabel(fbx::xkit::trf(on ? "{0}, on" : "{0}, off", {fbx::xkit::tr(kNames[d])}));
            };
            paint();
            b->setOnPressed([i, d, paint, said] { i->days_ ^= static_cast<uint8_t>(1 << d); paint(); said->setText(daysShown(i->days_)); XApplication::requestFrame(); });
            days->addChild(b);
        }
        days->addChild(std::make_shared<Spacer>(6, 1));
        days->addChild(said);
        auto save = [this, i, time, label_field, note] {
            const auto m = fbx::xkit::clockFrom(time->text());
            if (!m) { note->setText(fbx::xkit::tr("That isn't a time. It's written like 07:30.")); XApplication::requestFrame(); return; }
            i->minute_ = *m;
            i->on_ = 1;
            put(*i, label_field->text());
            dropCard();
            ask(ClockOpcode::Set, *i);
        };
        const auto go = [save](const std::string&) { XApplication::post(save); };
        time->setOnSubmit(go);
        label_field->setOnSubmit(go);
        Widgets foot;
        if (was.id_) foot.push_back(button("Delete", [this, id = was.id_] { dropCard(); ask(ClockOpcode::Remove, ClockAct{id, {}}); }));
        foot.push_back(gap());
        foot.push_back(button("Cancel", [this] { dropCard(); }));
        foot.push_back(button("Save", save, kBlue));
        card({label(was.id_ ? "Alarm" : "New Alarm", textSize(TextRole::Title), kText, 600), when, days, label_field, note, line(std::move(foot))});
    }

    void showTimers() {
        for (const auto& i : items_) {
            if (i.kind_ != ClockKind::Timer) continue;
            auto left = [i] { return words::left(i.ringing_ ? 0 : i.next_ ? i.next_ - std::time(nullptr) : i.left_); };
            const bool part = !i.on_ && i.left_ < i.length_;
            // (A name the user gave stays as it is: "Home" isn't the program's word.)
            auto called = label("Timer", textSize(TextRole::Subtitle), kText, 600);
            if (i.label_[0]) called->setText(i.label_);
            auto name = column({called,
                                label(words::left(i.length_) + (i.ringing_ ? "  ·  " + fbx::xkit::tr("ringing") : i.snoozed_ ? "  ·  " + fbx::xkit::tr("snoozed") : part ? "  ·  " + fbx::xkit::tr("paused") : ""), textSize(TextRole::Body), kDim)});
            Widgets w{name, gap(), live(30.0f, i.on_ || i.ringing_ || i.snoozed_ ? kText : kDim, 300, left)};
            if (i.ringing_ || i.snoozed_) w.push_back(button("Stop", [this, id = i.id_] { act(id, ClockAction::Stop); }, kBlue));
            else if (i.on_) w.push_back(button("Pause", [this, id = i.id_] { act(id, ClockAction::Pause); }));
            else w.push_back(button(part ? "Go On" : "Start", [this, id = i.id_] { act(id, ClockAction::Start); }, kBlue));
            if (i.on_ || part) w.push_back(button("Reset", [this, id = i.id_] { act(id, ClockAction::Reset); }));
            if (!i.on_) w.push_back(button("Remove", [this, id = i.id_] { ask(ClockOpcode::Remove, ClockAct{id, {}}); }));
            page_->addChild(row(std::move(w)));
        }
        auto quick = line({label("Start one:", textSize(TextRole::Body), kDim)});
        for (const int m : {1, 3, 5, 10, 15, 30, 60}) quick->addChild(button(m == 60 ? fbx::xkit::tr("1 h") : fbx::xkit::trf("{0} min", {std::to_string(m)}), [this, m] { newTimer(m * 60); }));
        page_->addChild(quick);
        page_->addChild(line({length_, name_, button("Start", [this] { newTimer(); }, kBlue)}));
    }
    void newTimer(int seconds = 0) {
        if (!seconds) {
            const auto s = words::span(length_->text());
            if (!s) { say("How long: 5 is five minutes, 1:30 a minute and a half."); return; }
            seconds = *s;
        }
        ClockItem i{};
        i.kind_ = ClockKind::Timer;
        i.length_ = seconds;
        put(i, name_->text());
        ask(ClockOpcode::Set, i, [this](const ClockReply& r) { act(r.id_, ClockAction::Start); });
        length_->setText("");
        name_->setText("");
    }

    // ── Asked from another app ───────────────────────────────────────────────
    // "ask:timer=600;label=Tea;reply=7", "ask:alarm=07:30;days=31;label=Gym;reply=8",
    // "ask:list;reply=9". The answer goes back to the Assistant only (and only if
    // it gave a number): "ask:answer=7:yes|no", "ask:list=9:<what's set>".

    static void tell(const std::string& what) {
        ShellLaunchRequest req{};
        std::strncpy(req.app_id_, "com.freebsdx.assistant", sizeof(req.app_id_) - 1);
        std::strncpy(req.file_path_, what.c_str(), sizeof(req.file_path_) - 1);
        XApplication::getBus()->Call("com.freebsdx.Shell", static_cast<uint32_t>(ShellOpcode::LaunchWithFile),
                                     {reinterpret_cast<const uint8_t*>(&req), sizeof(req)}, nullptr);
    }
    static bool number(const std::string& s) {
        return !s.empty() && s.size() <= 9 && s.find_first_not_of("0123456789") == std::string::npos;
    }
    void answer(bool yes) {
        ask_row_->setVisibility(false);
        ask_row_->setPadding(0);
        if (!pending_) return;
        if (yes) pending_();
        if (number(asker_)) tell("ask:answer=" + asker_ + (yes ? ":yes" : ":no"));
        pending_ = nullptr;
        asker_.clear();
        XApplication::requestFrame();
    }
    // What's set, short enough to go back in one message (under 140 bytes).
    std::string summary() const {
        std::vector<std::string> parts;
        for (const auto& i : items_) {
            std::string p;
            if (i.kind_ == ClockKind::Alarm) {
                if (!i.on_ && !i.snoozed_ && !i.ringing_) continue;
                p = "alarm " + words::clock(i.minute_) + " " + words::days(i.days_);
            } else {
                const int64_t left = i.ringing_ ? 0 : i.next_ ? i.next_ - std::time(nullptr) : i.left_;
                if (!i.on_ && !i.ringing_ && left >= i.length_) continue;   // set up, not started
                p = "timer " + words::left(left) + (i.ringing_ ? " ringing" : i.on_ ? " left" : " paused");
            }
            if (i.label_[0]) {
                std::string l = i.label_;
                size_t cut = std::min<size_t>(l.size(), 30);
                while (cut < l.size() && cut && (static_cast<unsigned char>(l[cut]) & 0xC0) == 0x80) --cut;
                p += " (" + l.substr(0, cut) + ")";
            }
            parts.push_back(p);
        }
        if (parts.empty()) return "nothing";
        std::string out;
        size_t shown = 0;
        for (const auto& p : parts) {
            if (out.size() + p.size() + 2 > 120) break;
            out += (out.empty() ? "" : "; ") + p;
            ++shown;
        }
        if (shown < parts.size()) out += "; +" + std::to_string(parts.size() - shown) + " more";
        return out;
    }
    void asked(const std::string& what) {
        std::map<std::string, std::string> f;                // what=..;key=value;...
        std::string head;
        for (size_t i = 4; i <= what.size();) {
            const size_t end = std::min(what.find(';', i), what.size());
            const std::string part = what.substr(i, end - i);
            const size_t eq = part.find('=');
            const std::string k = part.substr(0, eq), v = eq == std::string::npos ? "" : part.substr(eq + 1);
            if (head.empty()) head = k;
            f[k] = v;
            i = end + 1;
        }
        const std::string reply = f["reply"];
        if (head == "list") {                                // told, not changed: no asking
            if (number(reply)) list([this, reply] { tell("ask:list=" + reply + ":" + summary()); });
            return;
        }
        std::string doing;
        std::function<void()> act_on;
        ClockItem i{};
        put(i, f["label"]);
        const std::string named = i.label_[0] ? std::string(" (\u201c") + i.label_ + "\u201d)" : "";
        if (head == "timer") {
            const int seconds = std::atoi(f["timer"].c_str());
            if (seconds < 1 || seconds > 100 * 3600 - 1 || !number(f["timer"])) return;
            i.kind_ = ClockKind::Timer;
            i.length_ = seconds;
            doing = fbx::xkit::korean() ? (seconds % 60 ? words::left(seconds) : std::to_string(seconds / 60) + "분") + " 타이머" + named + " 시작"
                                        : "start a " + (seconds % 60 ? words::left(seconds) : std::to_string(seconds / 60) + "-minute") + " timer" + named;
            act_on = [this, i] { ask(ClockOpcode::Set, i, [this](const ClockReply& r) { act(r.id_, ClockAction::Start); }); };
        } else if (head == "alarm") {
            const auto minute = fbx::xkit::clockFrom(f["alarm"]);
            const int days = std::atoi(f["days"].c_str());
            if (!minute || days < 0 || days > 127 || (!f["days"].empty() && !number(f["days"]))) return;
            i.kind_ = ClockKind::Alarm;
            i.on_ = 1;
            i.minute_ = *minute;
            i.days_ = static_cast<uint8_t>(days);
            const std::string when = days ? words::days(i.days_) : std::string("once");
            doing = fbx::xkit::korean() ? (days ? daysShown(i.days_) : std::string("한 번")) + " " + shownClock(*minute) + " 알람" + named + " 맞추기"
                                        : "set an alarm for " + shownClock(*minute) + ", " + when + named;
            act_on = [this, i] { ask(ClockOpcode::Set, i); };
        } else {
            return;
        }
        if (pending_ && number(asker_)) tell("ask:answer=" + asker_ + ":no");   // a new question: the one before is a no
        pending_ = std::move(act_on);
        asker_ = reply;
        tab_ = head == "alarm" ? 1 : 2;
        tabs_->setSelected(tab_);
        show();
        asking_->setText(fbx::xkit::trf("Another app asks Clock to {0}.", {doing}));
        ask_row_->setPadding(14);
        ask_row_->setVisibility(true);
        XApplication::announce(fbx::xkit::trf("Another app asks Clock to {0}.", {doing}));
        XApplication::requestFrame();
    }

    // ── Stopwatch ────────────────────────────────────────────────────────────

    [[nodiscard]] int64_t ran() const { return before_ + (began_ ? std::max<int64_t>(0, milliseconds() - began_) : 0); }
    void saveWatch(bool laps) {
        AppSettings::save("stopwatch", std::to_string(began_) + "|" + std::to_string(before_));
        if (!laps) return;
        for (size_t part = 0; part < 5; ++part) {            // (in base 36, they're short)
            std::string s;
            for (size_t i = part * 20; i < std::min(laps_.size(), part * 20 + 20); ++i) {
                std::string n;
                for (auto v = static_cast<uint64_t>(std::max<int64_t>(0, laps_[i])); v || n.empty(); v /= 36) n.insert(n.begin(), "0123456789abcdefghijklmnopqrstuvwxyz"[v % 36]);
                s += (s.empty() ? "" : " ") + n;
            }
            AppSettings::save("laps" + std::to_string(part), s);
        }
    }
    void showStopwatch() {
        auto middle = std::make_shared<FlexColumn>(Widgets{live(60.0f, kText, 300, [this] { return words::lap(ran()); })});
        middle->setCrossAxisAlignment(CrossAxisAlignment::Center);
        middle->setPadding(18);
        page_->addChild(middle);
        const bool zero = !began_ && !before_;
        Widgets w{gap(), button(began_ ? "Stop" : zero ? "Start" : "Go On", [this] {
                      if (began_) { before_ = ran(); began_ = 0; } else began_ = milliseconds();
                      saveWatch(false);
                      show();
                  }, kBlue)};
        if (began_ && laps_.size() < kMostLaps) w.push_back(button("Lap", [this] { laps_.push_back(ran()); saveWatch(true); show(); }));
        if (!began_ && !zero) w.push_back(button("Reset", [this] { before_ = 0; laps_.clear(); saveWatch(true); show(); }));
        w.push_back(gap());
        page_->addChild(line(std::move(w)));
        if (laps_.empty()) return;
        int64_t best = INT64_MAX;
        for (size_t i = 0; i < laps_.size(); ++i) best = std::min(best, laps_[i] - (i ? laps_[i - 1] : 0));
        for (size_t i = laps_.size(); i-- > 0;) {
            const int64_t took = laps_[i] - (i ? laps_[i - 1] : 0);
            page_->addChild(row({label(fbx::xkit::trf("Lap {0}", {std::to_string(i + 1)}), textSize(TextRole::Body), kDim), gap(), label(took == best && laps_.size() > 1 ? "fastest" : "", textSize(TextRole::Body), ThemeRole::Success),
                                 label(words::lap(took), textSize(TextRole::Subtitle), kText, 600), label(words::lap(laps_[i]), textSize(TextRole::Body), kDim)}));
        }
    }

    // ── A card over the window ───────────────────────────────────────────────

    void card(Widgets in) {
        dropCard();
        auto c = std::make_shared<FlexColumn>(std::move(in));
        c->setGap(14);
        c->setPadding(20);
        c->setBackgroundColor(ThemeRole::SurfaceRaised);
        c->setRaised(true);
        c->setBorderRadius(radius::card);
        c->setFixedSize(460.0f * textScale(), 0);
        c->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        OverlaySpec spec;
        spec.content = c;
        spec.centered = true;
        spec.modal = true;
        card_ = OverlayManager::instance().show(std::move(spec));
        XApplication::requestFrame();
    }
    void dropCard() {
        if (card_) OverlayManager::instance().dismiss(std::exchange(card_, 0));
        XApplication::requestFrame();
    }

    fbx::xserver::UniqueFd zones_;
    std::vector<zones::City> all_;
    std::vector<City> cities_;
    std::vector<ClockItem> items_;
    std::vector<int64_t> laps_;                             // each: what the watch said then
    int64_t began_ = 0, before_ = 0;                        // ms: since when it runs (0: it doesn't), and before that
    int tab_ = 0;
    uint64_t card_ = 0;
    std::vector<std::pair<std::shared_ptr<TextWidget>, std::function<std::string()>>> live_;
    std::shared_ptr<FlexColumn> page_, found_;
    std::shared_ptr<TextWidget> status_, asking_;
    std::shared_ptr<FlexRow> ask_row_;
    std::function<void()> pending_;                         // what Allow sets
    std::string asker_;                                     // its reply number
    std::shared_ptr<TextInputWidget> find_, length_, name_;
    std::shared_ptr<SegmentedControlWidget> tabs_;
};

}  // namespace

int main(int argc, char** argv) {
    std::string open;                                   // --open <what>: from a notification or the search
    for (int i = 1; i + 1 < argc; ++i) if (std::strcmp(argv[i], "--open") == 0) open = argv[i + 1];
    Clock app;
    const auto root = app.build();
    return XApplication::Run(root, "/tmp/freebsdx.sock", false, false, [&app, open](XBusClient& bus) {
        XApplication::setOnShortcut([&app](const InputMessage& e) { return app.key(e); });
        app.start(bus, open);
    });
}

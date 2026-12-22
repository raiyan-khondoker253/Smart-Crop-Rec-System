#include "Core.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <random>
#include <sstream>
#include <stdexcept>

#include <sys/stat.h>

namespace fs = std::filesystem;

namespace scrs {

// ====================================================================== text
namespace text {

std::string lower(const std::string& value) {
    std::string r = value;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::string trim(const std::string& value) {
    const auto start = value.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(start, end - start + 1);
}

bool containsCI(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return lower(haystack).find(lower(needle)) != std::string::npos;
}

bool equalsCI(const std::string& a, const std::string& b) { return lower(a) == lower(b); }

bool isSafeLine(const std::string& value, std::size_t maxLength) {
    if (value.size() > maxLength) return false;
    for (unsigned char c : value) {
        if (c < 32 || c == 127) return false;  // UTF-8 bytes (>=128) are allowed
    }
    return true;
}

std::string generateId(const std::string& prefix) {
    static std::mt19937_64 rng(std::random_device{}() ^
        static_cast<unsigned long long>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count()));
    static const char* hex = "0123456789abcdef";
    std::string id = prefix + "-";
    for (int i = 0; i < 12; ++i) id += hex[rng() & 0xF];
    return id;
}

std::string fmtNumber(double value, int decimals) {
    std::ostringstream o;
    o << std::fixed << std::setprecision(decimals) << value;
    return o.str();
}

std::string fmtMoney(double value) {
    std::string base = fmtNumber(std::fabs(value), 2);
    std::string intPart = base.substr(0, base.find('.'));
    std::string frac = base.substr(base.find('.'));
    std::string out;
    int count = 0;
    for (int i = static_cast<int>(intPart.size()) - 1; i >= 0; --i) {
        out.insert(out.begin(), intPart[static_cast<std::size_t>(i)]);
        if (++count % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    return (value < 0 ? "-" : "") + out + frac;
}

std::string repeat(const std::string& s, int count) {
    std::string r;
    for (int i = 0; i < count; ++i) r += s;
    return r;
}

} // namespace text

// ====================================================================== dates
// Civil-from-days algorithms (Howard Hinnant, public domain).
long long Date::toDays() const {
    int y = year - (month <= 2 ? 1 : 0);
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp = static_cast<unsigned>(month + (month > 2 ? -3 : 9));
    const unsigned doy = (153 * mp + 2) / 5 + static_cast<unsigned>(day) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

Date Date::fromDays(long long z) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long y = static_cast<long long>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp < 10 ? mp + 3 : mp - 9;
    Date r;
    r.year = static_cast<int>(y + (m <= 2 ? 1 : 0));
    r.month = static_cast<int>(m);
    r.day = static_cast<int>(d);
    return r;
}

bool isValidDate(int y, int m, int d) {
    if (y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1) return false;
    static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int max = dim[m - 1];
    const bool leap = (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    if (m == 2 && leap) max = 29;
    return d <= max;
}

std::optional<Date> Date::parse(const std::string& isoText) {
    const std::string t = text::trim(isoText);
    if (t.size() != 10 || t[4] != '-' || t[7] != '-') return std::nullopt;
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(t[i]))) return std::nullopt;
    }
    Date d;
    d.year = std::stoi(t.substr(0, 4));
    d.month = std::stoi(t.substr(5, 2));
    d.day = std::stoi(t.substr(8, 2));
    if (!isValidDate(d.year, d.month, d.day)) return std::nullopt;
    return d;
}

Date Date::today() {
    // Test hook: SCRS_TODAY=YYYY-MM-DD fixes "today" for reproducible tests.
    if (const char* fixed = std::getenv("SCRS_TODAY")) {
        if (auto d = parse(fixed)) return *d;
    }
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    Date d;
    d.year = local.tm_year + 1900;
    d.month = local.tm_mon + 1;
    d.day = local.tm_mday;
    return d;
}

Date Date::addDays(long long n) const { return fromDays(toDays() + n); }

std::string Date::iso() const {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return buf;
}

std::string Date::pretty() const {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d %s %04d", day, monthName(month).substr(0, 3).c_str(), year);
    return buf;
}

int Date::weekday() const {
    const long long z = toDays();
    return static_cast<int>(z >= -4 ? (z + 4) % 7 : (z + 5) % 7 + 6);
}

std::string monthName(int month) {
    static const char* names[] = {"January", "February", "March", "April", "May", "June", "July",
                                  "August", "September", "October", "November", "December"};
    return (month >= 1 && month <= 12) ? names[month - 1] : "?";
}

std::string monthNameBn(int month) {
    static const char* names[] = {"জানুয়ারি", "ফেব্রুয়ারি", "মার্চ", "এপ্রিল", "মে", "জুন", "জুলাই",
                                  "আগস্ট", "সেপ্টেম্বর", "অক্টোবর", "নভেম্বর", "ডিসেম্বর"};
    return (month >= 1 && month <= 12) ? names[month - 1] : "?";
}

std::string seasonForDate(const Date& d) {
    const int key = d.month * 100 + d.day;  // MMDD
    if (key >= 1016 || key < 316) return "Rabi";
    if (key < 716) return "Kharif-I";
    return "Kharif-II";
}

long long daysBetween(const Date& from, const Date& to) { return to.toDays() - from.toDays(); }

// ====================================================================== units
std::optional<AreaUnit> parseAreaUnit(const std::string& name) {
    const std::string n = text::lower(text::trim(name));
    if (n == "m2" || n == "sqm" || n == "square metre" || n == "square meter") return AreaUnit::SquareMetre;
    if (n == "decimal" || n == "decimals" || n == "shotok" || n == "satak") return AreaUnit::Decimal;
    if (n == "katha" || n == "kattha") return AreaUnit::Katha;
    if (n == "bigha") return AreaUnit::Bigha;
    if (n == "acre" || n == "acres") return AreaUnit::Acre;
    if (n == "hectare" || n == "hectares" || n == "ha") return AreaUnit::Hectare;
    return std::nullopt;
}

std::string areaUnitName(AreaUnit unit) {
    switch (unit) {
        case AreaUnit::SquareMetre: return "m2";
        case AreaUnit::Decimal: return "decimal";
        case AreaUnit::Katha: return "katha";
        case AreaUnit::Bigha: return "bigha";
        case AreaUnit::Acre: return "acre";
        case AreaUnit::Hectare: return "hectare";
    }
    return "?";
}

namespace {
constexpr double M2_PER_ACRE = 4046.8564224;           // international acre
constexpr double M2_PER_DECIMAL = M2_PER_ACRE / 100.0;  // 1 decimal = 1/100 acre
constexpr double M2_PER_HECTARE = 10000.0;

double m2PerUnit(AreaUnit unit, const AreaSettings& s) {
    switch (unit) {
        case AreaUnit::SquareMetre: return 1.0;
        case AreaUnit::Decimal: return M2_PER_DECIMAL;
        case AreaUnit::Bigha: return M2_PER_DECIMAL * s.decimalsPerBigha;
        case AreaUnit::Katha: return M2_PER_DECIMAL * s.decimalsPerBigha / 20.0;  // 20 katha = 1 bigha
        case AreaUnit::Acre: return M2_PER_ACRE;
        case AreaUnit::Hectare: return M2_PER_HECTARE;
    }
    return 1.0;
}
} // namespace

double toSquareMetres(double value, AreaUnit unit, const AreaSettings& s) { return value * m2PerUnit(unit, s); }
double fromSquareMetres(double sq, AreaUnit unit, const AreaSettings& s) { return sq / m2PerUnit(unit, s); }
double convertArea(double value, AreaUnit from, AreaUnit to, const AreaSettings& s) {
    return fromSquareMetres(toSquareMetres(value, from, s), to, s);
}

std::optional<double> unitToKg(const std::string& unit) {
    const std::string u = text::lower(text::trim(unit));
    if (u == "kg") return 1.0;
    if (u == "g" || u == "gram") return 0.001;
    if (u == "maund" || u == "mon" || u == "mound") return KG_PER_MAUND;
    if (u == "quintal") return 100.0;
    if (u == "tonne" || u == "ton" || u == "t") return 1000.0;
    return std::nullopt;
}

// ====================================================================== storage
json JsonStore::load(const std::string& path, const json& fallback) {
    std::ifstream in(path);
    if (!in) return fallback;
    try {
        json doc;
        in >> doc;
        return doc;
    } catch (const std::exception& e) {
        throw std::runtime_error("Data file is damaged and was not loaded: " + path +
                                 " (" + e.what() + "). Restore it from backups/ or its .bak copy.");
    }
}

void JsonStore::save(const std::string& path, const json& doc, bool privateFile) {
    const fs::path target(path);
    if (target.has_parent_path()) fs::create_directories(target.parent_path());

    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write " + tmp);
        out << doc.dump(2) << "\n";
        out.flush();
        if (!out) throw std::runtime_error("Write failed for " + tmp);
    }
    if (privateFile) ::chmod(tmp.c_str(), S_IRUSR | S_IWUSR);

    std::error_code ec;
    if (fs::exists(target)) fs::copy_file(target, path + ".bak", fs::copy_options::overwrite_existing, ec);
    fs::rename(tmp, target, ec);
    if (ec) {
        fs::remove(tmp);
        throw std::runtime_error("Could not replace " + path + ": " + ec.message());
    }
}

// ====================================================================== logging
namespace {
std::string& logPath() {
    static std::string p = "logs/platform.log";
    return p;
}
std::mutex& logMutex() {
    static std::mutex m;
    return m;
}
} // namespace

void Log::setPath(const std::string& path) { logPath() = path; }
void Log::error(const std::string& where, const std::string& m) { write("ERROR", where, m); }
void Log::info(const std::string& where, const std::string& m) { write("INFO", where, m); }

void Log::write(const std::string& level, const std::string& where, const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex());
    std::error_code ec;
    const fs::path p(logPath());
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream out(logPath(), std::ios::app);
    if (!out) return;  // logging must never crash the app
    ::chmod(logPath().c_str(), S_IRUSR | S_IWUSR);  // logs may contain usernames
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
    std::string clean = message;
    std::replace(clean.begin(), clean.end(), '\n', ' ');
    out << stamp << " [" << level << "] " << where << ": " << clean << "\n";
}

// ====================================================================== quality
Quality parseQuality(const std::string& s) {
    const std::string v = text::lower(s);
    if (v == "verified") return Quality::Verified;
    if (v == "published_reference") return Quality::PublishedReference;
    if (v == "conflicting") return Quality::Conflicting;
    if (v == "compiled_reference") return Quality::CompiledReference;
    if (v == "estimate") return Quality::Estimate;
    if (v == "measured") return Quality::Measured;
    return Quality::Unavailable;
}

std::string qualityBadge(Quality q) {
    switch (q) {
        case Quality::Verified: return "[VERIFIED]";
        case Quality::PublishedReference: return "[PUBLISHED REFERENCE]";
        case Quality::Conflicting: return "[SOURCES CONFLICT]";
        case Quality::CompiledReference: return "[GENERAL GUIDANCE - NOT VERIFIED]";
        case Quality::Estimate: return "[ESTIMATE]";
        case Quality::Measured: return "[MEASURED]";
        case Quality::Unavailable: return "[NOT AVAILABLE]";
    }
    return "[?]";
}

std::string qualityExplanation(Quality q) {
    switch (q) {
        case Quality::Verified:
            return "Checked against the cited official source.";
        case Quality::PublishedReference:
            return "Figure quoted from the cited publication. It is not the official BARC "
                   "Fertilizer Recommendation Guide table; confirm with your Upazila Agriculture Office.";
        case Quality::Conflicting:
            return "Published sources disagree, so no single value is presented as fact.";
        case Quality::CompiledReference:
            return "General Bangladesh guidance compiled for this app; not individually verified. "
                   "Confirm with BARI/BRRI publications or your local DAE office.";
        case Quality::Estimate:
            return "Calculated by this software from reference values; real results vary.";
        case Quality::Measured:
            return "Based on a measurement you entered.";
        case Quality::Unavailable:
            return "This information is not in the offline database.";
    }
    return "";
}

} // namespace scrs

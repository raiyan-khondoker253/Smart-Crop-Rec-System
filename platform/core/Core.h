// Smart Agriculture Platform - shared core utilities.
// Text helpers, calendar dates, land units, safe JSON storage and logging.
#ifndef SCRS_PLATFORM_CORE_H
#define SCRS_PLATFORM_CORE_H

#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace scrs {

using json = nlohmann::json;

// ---------------------------------------------------------------- text
namespace text {
std::string lower(const std::string& value);
std::string trim(const std::string& value);
bool containsCI(const std::string& haystack, const std::string& needle);
bool equalsCI(const std::string& a, const std::string& b);
// Single-line, length-limited, no control characters. Used for every
// free-text field that is stored.
bool isSafeLine(const std::string& value, std::size_t maxLength);
std::string generateId(const std::string& prefix);
std::string fmtMoney(double value);          // "12,345.50"
std::string fmtNumber(double value, int decimals = 2);
std::string repeat(const std::string& s, int count);
} // namespace text

// ---------------------------------------------------------------- dates
struct Date {
    int year = 1970;
    int month = 1;
    int day = 1;

    long long toDays() const;                 // days since 1970-01-01
    static Date fromDays(long long days);
    static std::optional<Date> parse(const std::string& isoText);  // YYYY-MM-DD
    static Date today();
    Date addDays(long long n) const;
    std::string iso() const;
    std::string pretty() const;               // "02 Dec 2026"
    int weekday() const;                      // 0 = Sunday
    bool operator<(const Date& o) const { return toDays() < o.toDays(); }
    bool operator==(const Date& o) const { return toDays() == o.toDays(); }
};

bool isValidDate(int y, int m, int d);
std::string monthName(int month);            // 1-12 -> "January"
std::string monthNameBn(int month);          // Bengali Gregorian month name
// Bangladesh cropping season for a Gregorian month (1-12).
// Rabi: mid-Oct..mid-Mar, Kharif-I: mid-Mar..mid-Jul, Kharif-II: mid-Jul..mid-Oct.
std::string seasonForDate(const Date& d);
long long daysBetween(const Date& from, const Date& to);

// ---------------------------------------------------------------- units
enum class AreaUnit { SquareMetre, Decimal, Katha, Bigha, Acre, Hectare };

struct AreaSettings {
    // Standard Bangladesh bigha = 33 decimals (14,400 sq ft). Some districts
    // use other local bigha sizes, so the value is user-configurable.
    double decimalsPerBigha = 33.0;
};

std::optional<AreaUnit> parseAreaUnit(const std::string& name);
std::string areaUnitName(AreaUnit unit);
double toSquareMetres(double value, AreaUnit unit, const AreaSettings& s = {});
double fromSquareMetres(double squareMetres, AreaUnit unit, const AreaSettings& s = {});
double convertArea(double value, AreaUnit from, AreaUnit to, const AreaSettings& s = {});

// Weight: 1 maund (mon) = 40 seer; Bangladesh standard 37.3242 kg.
constexpr double KG_PER_MAUND = 37.3242;
std::optional<double> unitToKg(const std::string& unit);  // kg, maund, quintal, tonne, g

// ---------------------------------------------------------------- storage
class JsonStore {
public:
    // Reads a JSON document. Returns fallback if the file does not exist.
    // Throws std::runtime_error if it exists but cannot be parsed, so a
    // damaged file is never silently overwritten.
    static json load(const std::string& path, const json& fallback);

    // Atomic write: write temp file, keep previous version as .bak, rename.
    // privateFile = true restricts permissions to the owner (0600).
    static void save(const std::string& path, const json& doc, bool privateFile = true);
};

// ---------------------------------------------------------------- logging
class Log {
public:
    static void setPath(const std::string& path);
    static void error(const std::string& where, const std::string& message);
    static void info(const std::string& where, const std::string& message);
private:
    static void write(const std::string& level, const std::string& where,
                      const std::string& message);
};

// ---------------------------------------------------------------- data quality
// Every piece of agronomic information carries one of these labels so the
// user can always tell verified facts from estimates.
enum class Quality {
    Verified,          // checked against a cited official/peer-reviewed source
    PublishedReference,// figure cited from a named publication, not the official FRG table
    Conflicting,       // published sources disagree; no single value is shown as fact
    CompiledReference, // compiled general guidance, not individually verified
    Estimate,          // calculated by this software from reference values
    Measured,          // entered by the user from a measurement
    Unavailable
};
Quality parseQuality(const std::string& s);
std::string qualityBadge(Quality q);
std::string qualityExplanation(Quality q);

} // namespace scrs

#endif

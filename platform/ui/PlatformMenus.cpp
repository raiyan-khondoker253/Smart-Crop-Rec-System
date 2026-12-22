#include "PlatformMenus.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace scrs {

// ====================================================================== platform
Platform::Platform(const std::vector<Crop>* crops) : kb("data/agriculture") { kb.attachCropDatabase(crops); }

void Platform::load() {
    warnings.clear();
    kb.load();
    for (const auto& w : kb.warnings()) warnings.push_back("Knowledge base: " + w);
    auto guarded = [&](const char* name, auto fn) {
        try { fn(); } catch (const std::exception& e) {
            warnings.push_back(std::string(name) + ": " + e.what());
            Log::error(name, e.what());
        }
    };
    guarded("Market prices", [&] { prices.load(); });
    guarded("Marketplace", [&] { market.load(); });
    guarded("Reminders", [&] { reminders.load(); });
}

std::string Platform::aiContext(const std::string& userId, const std::string& question) const {
    try {
        return PlatformAIContext(kb, prices, market, reminders).build(userId, question);
    } catch (const std::exception& e) {
        Log::error("Platform::aiContext", e.what());
        return "";
    }
}

namespace {

// ====================================================================== console helpers
const std::string LINE = "========================================";
const std::string THIN = "----------------------------------------";

std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string v;
    if (!std::getline(std::cin, v)) throw std::runtime_error("Input stream closed.");
    return text::trim(v);
}

void pause() { ask("\nPress Enter to continue..."); }

void header(const std::string& title, const std::string& bn = "") {
    std::cout << "\n" << LINE << "\n  " << title;
    if (!bn.empty()) std::cout << "  |  " << bn;
    std::cout << "\n" << LINE << "\n";
}

int menuChoice() {
    const std::string s = ask("\nEnter choice: ");
    try {
        std::size_t pos = 0;
        int v = std::stoi(s, &pos);
        return pos == s.size() ? v : -999;
    } catch (...) { return -999; }
}

std::optional<double> askOptDouble(const std::string& prompt, double lo, double hi) {
    while (true) {
        const std::string s = ask(prompt);
        if (s.empty()) return std::nullopt;
        try {
            std::size_t pos = 0;
            double v = std::stod(s, &pos);
            if (pos == s.size() && std::isfinite(v) && v >= lo && v <= hi) return v;
        } catch (...) {}
        std::cout << "  Enter a number from " << lo << " to " << hi << " (or press Enter to skip).\n";
    }
}

double askDouble(const std::string& prompt, double lo, double hi) {
    while (true) {
        if (auto v = askOptDouble(prompt, lo, hi)) return *v;
        std::cout << "  A value is required.\n";
    }
}

int askInt(const std::string& prompt, int lo, int hi) {
    while (true) {
        const std::string s = ask(prompt);
        try {
            std::size_t pos = 0;
            int v = std::stoi(s, &pos);
            if (pos == s.size() && v >= lo && v <= hi) return v;
        } catch (...) {}
        std::cout << "  Enter a whole number from " << lo << " to " << hi << ".\n";
    }
}

std::optional<Date> askDate(const std::string& prompt, bool allowBlank) {
    while (true) {
        const std::string s = ask(prompt);
        if (s.empty() && allowBlank) return std::nullopt;
        if (text::lower(s) == "today") return Date::today();
        if (auto d = Date::parse(s)) return d;
        std::cout << "  Use the format YYYY-MM-DD (e.g. " << Date::today().iso() << ") or 'today'.\n";
    }
}

bool confirm(const std::string& prompt) {
    const std::string s = text::lower(ask(prompt + " (y/n): "));
    return s == "y" || s == "yes";
}

std::string askLine(const std::string& prompt, std::size_t maxLen, bool required) {
    while (true) {
        std::string s = ask(prompt);
        if (s.empty() && !required) return s;
        if (!s.empty() && text::isSafeLine(s, maxLen)) return s;
        std::cout << "  " << (s.empty() ? "This field is required." : "Too long (max " + std::to_string(maxLen) + " characters).") << "\n";
    }
}

std::string pickOption(const std::vector<std::string>& options, const std::string& prompt) {
    for (std::size_t i = 0; i < options.size(); ++i) std::cout << "  " << i + 1 << ". " << options[i] << "\n";
    int c = askInt(prompt, 1, static_cast<int>(options.size()));
    return options[static_cast<std::size_t>(c - 1)];
}

std::string rangeText(double a, double b, int dec) {
    return std::fabs(a - b) < 1e-9 ? text::fmtNumber(a, dec) : text::fmtNumber(a, dec) + "-" + text::fmtNumber(b, dec);
}

std::string doseUnit(const std::string& product) { return product.find("tonnes") != std::string::npos ? " t" : " kg"; }

void showQuality(Quality q) { std::cout << qualityBadge(q) << " " << qualityExplanation(q) << "\n"; }

std::string seasonsText(const CropProfile& p) {
    std::string s;
    for (const auto& x : p.seasons) s += (s.empty() ? "" : ", ") + x;
    return s;
}

std::string windowText(const Window& w) {
    return std::to_string(w.start.day) + " " + monthName(w.start.month).substr(0, 3) + " - " +
           std::to_string(w.end.day) + " " + monthName(w.end.month).substr(0, 3);
}

const CropProfile* pickCrop(const KnowledgeBase& kb, const std::string& purpose = "") {
    if (kb.profiles().empty()) {
        std::cout << "No crop profiles are loaded (data/agriculture/crop_profiles.json).\n";
        return nullptr;
    }
    std::cout << "\nSelect a crop" << (purpose.empty() ? "" : " for " + purpose)
              << " (number, or type a name in English/Bengali to search):\n";
    const auto& all = kb.profiles();
    for (std::size_t i = 0; i < all.size(); ++i) {
        std::cout << "  " << std::setw(2) << i + 1 << ". " << all[i].nameEn << " (" << all[i].nameBn << ")";
        std::cout << ((i % 2 == 1) ? "\n" : "\t");
    }
    std::cout << "\n";
    while (true) {
        const std::string s = ask("Crop: ");
        if (s.empty()) return nullptr;
        try {
            std::size_t pos = 0;
            int n = std::stoi(s, &pos);
            if (pos == s.size() && n >= 1 && n <= static_cast<int>(all.size())) return &all[static_cast<std::size_t>(n - 1)];
        } catch (...) {}
        if (const CropProfile* p = kb.findProfile(s)) return p;
        auto found = kb.search(s);
        if (found.size() == 1) return found[0];
        if (found.size() > 1) {
            std::cout << "  Several matches:";
            for (auto* f : found) std::cout << " " << f->nameEn << ";";
            std::cout << " - please be more specific.\n";
            continue;
        }
        std::cout << "  Not found. Enter a number from the list (or press Enter to cancel).\n";
    }
}

AreaUnit askUnit(AreaSettings& settings) {
    std::cout << "Area unit: 1. Decimal (shotok)  2. Katha  3. Bigha  4. Acre  5. Hectare  6. Square metre\n";
    const int c = askInt("Unit: ", 1, 6);
    static const AreaUnit units[] = {AreaUnit::Decimal, AreaUnit::Katha, AreaUnit::Bigha, AreaUnit::Acre,
                                     AreaUnit::Hectare, AreaUnit::SquareMetre};
    const AreaUnit u = units[c - 1];
    if (u == AreaUnit::Bigha || u == AreaUnit::Katha) {
        std::cout << "Bigha size differs by region. Standard Bangladesh bigha = 33 decimals (14,400 sq ft).\n";
        if (auto d = askOptDouble("Decimals per bigha in your area [33]: ", 1, 200)) settings.decimalsPerBigha = *d;
    }
    return u;
}

// ====================================================================== saved plans
const std::string SAVED_PLANS = "data/app/saved_plans.json";

void savePlanSnapshot(const Session& s, const std::string& type, const std::string& summary) {
    try {
        json doc = JsonStore::load(SAVED_PLANS, json::array());
        if (!doc.is_array()) doc = json::array();
        doc.push_back({{"id", text::generateId("SVP")}, {"user_id", s.userId}, {"type", type},
                       {"created_at", nowStamp()}, {"summary", summary}});
        JsonStore::save(SAVED_PLANS, doc, true);
        std::cout << "Plan saved.\n";
    } catch (const std::exception& e) {
        Log::error("savePlanSnapshot", e.what());
        std::cout << "Could not save the plan: " << e.what() << "\n";
    }
}

void viewSavedPlans(const Session& s, const std::string& type) {
    try {
        json doc = JsonStore::load(SAVED_PLANS, json::array());
        int n = 0;
        for (const auto& p : doc) {
            if (p.value("user_id", "") != s.userId || p.value("type", "") != type) continue;
            std::cout << "\n" << THIN << "\nSaved " << p.value("created_at", "") << "\n" << p.value("summary", "") << "\n";
            ++n;
        }
        if (n == 0) std::cout << "No saved plans yet.\n";
    } catch (const std::exception& e) {
        std::cout << "Could not read saved plans: " << e.what() << "\n";
    }
}

// ====================================================================== 1. calendar
void showCropSchedule(const CropProfile& p, const std::optional<Date>& actual) {
    const Date anchor = actual ? *actual : FarmingCalendar::suggestedAnchorDate(p, Date::today());
    std::cout << "\n" << p.nameEn << " (" << p.nameBn << ") - " << p.category << "\n";
    showQuality(p.quality);
    std::cout << "Seasons: " << seasonsText(p) << "\n";
    std::cout << (p.transplantWindow ? "Seedbed sowing: " : "Sowing / planting: ") << windowText(p.sowingWindow) << "\n";
    if (p.transplantWindow) std::cout << "Transplanting: " << windowText(*p.transplantWindow) << "\n";
    std::cout << "Duration: " << p.durationDays.first << "-" << p.durationDays.second << " days from " << p.anchor << "\n";
    if (!p.durationNote.empty()) std::cout << "Note: " << p.durationNote << "\n";
    std::cout << "\nGrowth stages (days after " << p.anchor << "):\n";
    for (const auto& s : p.stages)
        std::cout << "  " << std::setw(4) << s.startDay << "-" << std::setw(4) << std::left << s.endDay << std::right
                  << " " << s.name << " (" << s.nameBn << ")\n";
    std::cout << "\nSchedule " << (actual ? "from your date " : "using suggested date ") << anchor.pretty() << " "
              << qualityBadge(Quality::Estimate) << ":\n";
    for (const auto& e : FarmingCalendar::schedule(p, anchor))
        std::cout << "  " << e.date.pretty() << "  (day " << std::setw(4) << e.dayOffset << ")  [" << e.type << "] " << e.title << "\n";
    std::cout << "\nDates are estimated from a general schedule; adjust for your variety, weather and field conditions.\n";
}

void calendarMenu(Platform& pf, const Session& s) {
    FarmingCalendar cal(pf.kb);
    while (true) {
        header("SMART FARMING CALENDAR", "স্মার্ট কৃষি ক্যালেন্ডার");
        const Date today = Date::today();
        std::cout << "Today: " << today.pretty() << "  |  Season: " << seasonForDate(today) << "\n\n";
        std::cout << "1. This month's farming activities\n2. Activities for another month\n"
                     "3. Complete schedule for a crop\n4. My upcoming activities (next 30 days)\n"
                     "5. Season overview (Rabi / Kharif-I / Kharif-II)\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 1 || c == 2) {
            const int m = (c == 1) ? today.month : askInt("Month (1-12): ", 1, 12);
            std::cout << "\n" << monthName(m) << " (" << monthNameBn(m) << ") " << qualityBadge(Quality::CompiledReference) << "\n" << THIN << "\n";
            auto acts = cal.activitiesForMonth(m);
            if (acts.empty()) std::cout << "No activities in the database for this month.\n";
            for (const auto& a : acts) std::cout << "  " << std::left << std::setw(26) << a.activity << std::right << a.crop->nameEn << " (" << a.crop->nameBn << ")\n";
            pause();
        } else if (c == 3) {
            if (const CropProfile* p = pickCrop(pf.kb, "its schedule")) {
                auto d = askDate("Your planting/transplanting date (YYYY-MM-DD, Enter = suggested): ", true);
                showCropSchedule(*p, d);
                pause();
            }
        } else if (c == 4) {
            auto due = pf.reminders.due(s.userId, today, 30);
            if (due.empty()) std::cout << "\nNo upcoming activities. Register a crop under 'Farming Reminders' to get a personal schedule.\n";
            for (const auto& r : due) std::cout << "  " << r.date.pretty() << "  " << r.title << (r.estimated ? "  [estimated]" : "") << "\n";
            pause();
        } else if (c == 5) {
            std::cout << "\nRabi (রবি): mid-Oct to mid-Mar - dry, cool; irrigated Boro, wheat, potato, mustard, vegetables.\n"
                         "Kharif-I (খরিফ-১): mid-Mar to mid-Jul - hot, pre-monsoon; Aus, jute, mung, summer vegetables.\n"
                         "Kharif-II (খরিফ-২): mid-Jul to mid-Oct - monsoon; T. Aman rice.\n";
            for (const std::string season : {"Rabi", "Kharif-I", "Kharif-II"}) {
                std::cout << "\n" << season << ": ";
                for (auto* p : pf.kb.filter("", season, "")) std::cout << p->nameEn << "; ";
                std::cout << "\n";
            }
            pause();
        } else std::cout << "Invalid choice.\n";
    }
}

// ====================================================================== 2. fertilizer
void printFertilizerAdvice(const FertilizerAdvice& a) {
    std::cout << "\n" << a.crop->nameEn << " - area " << text::fmtNumber(a.areaHa, 4) << " ha\n";
    showQuality(a.quality);
    if (a.ph) {
        std::cout << "Soil pH: " << a.ph->category << ". " << a.ph->advice << "\n";
    }
    if (a.quality == Quality::Unavailable) { std::cout << a.note << "\n"; return; }
    if (a.quality == Quality::Conflicting) {
        std::cout << "Published values that disagree:\n";
        for (const auto& v : a.conflictingValues) std::cout << "  - " << v << "\n";
        std::cout << a.note << "\n";
        return;
    }
    std::cout << "\n" << std::left << std::setw(40) << "Product" << std::setw(18) << "Per hectare" << "For your area" << std::right << "\n" << THIN << THIN << "\n";
    for (const auto& l : a.lines) {
        const std::string u = doseUnit(l.product);
        std::cout << std::left << std::setw(40) << l.product
                  << std::setw(18) << (rangeText(l.minPerHa, l.maxPerHa, 1) + u)
                  << rangeText(l.minKg, l.maxKg, 2) << u << std::right << "\n";
    }
    std::cout << "\nApplication schedule:\n";
    for (const auto& st : a.schedule) {
        std::cout << "  - " << st.timing << ": ";
        for (const auto& p : st.products) std::cout << p << " ";
        std::cout << "(" << st.share << ")\n";
    }
    std::cout << "\nSource: " << a.source << "\n";
    if (!a.sourceUrl.empty()) std::cout << "URL: " << a.sourceUrl << "\n";
    if (!a.note.empty()) std::cout << "Note: " << a.note << "\n";
    for (const auto& w : a.warnings) std::cout << "! " << w << "\n";
}

void fertilizerMenu(Platform& pf, const Session&) {
    FertilizerAdvisor adv(pf.kb);
    while (true) {
        header("FERTILIZER RECOMMENDATIONS", "সার সুপারিশ");
        std::cout << "1. Fertilizer recommendation for a crop\n2. Soil-test based conversion (nutrients -> products)\n"
                     "3. Soil pH check\n4. Fertilizer guide (purpose and nutrient content)\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 1) {
            const CropProfile* p = pickCrop(pf.kb, "fertilizer advice");
            if (!p) continue;
            AreaSettings st;
            const double val = askDouble("Land area: ", 0.0001, 100000);
            const AreaUnit u = askUnit(st);
            auto ph = askOptDouble("Soil pH (Enter to skip): ", 0, 14);
            std::string soil = ask("Soil type (e.g. Loam, Clay, Sandy Loam; Enter to skip): ");
            printFertilizerAdvice(adv.advise(*p, toSquareMetres(val, u, st), ph, soil));
            pause();
        } else if (c == 2) {
            std::cout << "\nEnter the nutrient recommendation from your soil-test report (kg of nutrient per hectare).\n"
                         "Press Enter to skip a nutrient.\n";
            NutrientTarget t;
            for (const char* n : {"N", "P", "K", "S", "Zn", "B"})
                if (auto v = askOptDouble(std::string("  ") + n + " (kg/ha): ", 0, 1000)) t.kgPerHa[n] = *v;
            if (t.kgPerHa.empty()) { std::cout << "Nothing entered.\n"; continue; }
            AreaSettings st;
            const double val = askDouble("Land area: ", 0.0001, 100000);
            const AreaUnit u = askUnit(st);
            std::vector<std::string> notes;
            auto lines = adv.nutrientsToProducts(t, toSquareMetres(val, u, st), notes);
            std::cout << "\nBased on YOUR soil-test values " << qualityBadge(Quality::Measured) << ":\n";
            for (const auto& l : lines)
                std::cout << "  " << std::left << std::setw(28) << l.product << std::right << text::fmtNumber(l.minPerHa, 1)
                          << " kg/ha  ->  " << text::fmtNumber(l.minKg, 2) << " kg for your land\n";
            for (const auto& n : notes) std::cout << "Note: " << n << "\n";
            pause();
        } else if (c == 3) {
            const CropProfile* p = pickCrop(pf.kb, "pH comparison");
            if (!p) continue;
            const double ph = askDouble("Soil pH: ", 0, 14);
            auto a = FertilizerAdvisor::assessPh(ph, pf.kb.cropRecord(*p));
            std::cout << "\n" << a.category << ". " << a.advice << "\n";
            pause();
        } else if (c == 4) {
            std::cout << "\n";
            for (const auto& fp : pf.kb.products()) {
                std::cout << fp.name << " (" << fp.nameBn << ") " << qualityBadge(fp.quality) << "\n   " << fp.purpose << "\n   Nutrients: ";
                for (const auto& [k, v] : fp.nutrientPercent) std::cout << k << " " << v << "%  ";
                std::cout << "\n   Grade: " << fp.source << "\n";
            }
            pause();
        } else std::cout << "Invalid choice.\n";
    }
}

// ====================================================================== 3. irrigation
void irrigationMenu(Platform& pf, const Session& s) {
    IrrigationAdvisor adv(pf.kb);
    while (true) {
        header("SMART IRRIGATION ASSISTANT", "স্মার্ট সেচ সহায়ক");
        std::cout << "1. Irrigation advice for my crop now\n2. Crop water requirements & critical stages\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 2) {
            const CropProfile* p = pickCrop(pf.kb);
            if (!p) continue;
            std::cout << "\n" << p->nameEn << " - water demand: " << p->waterDemand << " " << qualityBadge(p->quality) << "\n"
                      << p->waterRequirement << "\n\nIrrigation guidance: " << p->irrigation << "\n\nCritical stages:\n";
            for (const auto& cp : p->criticalIrrigation) std::cout << "  day " << cp.day << ": " << cp.label << "\n";
            if (p->criticalIrrigation.empty()) std::cout << "  none listed\n";
            pause();
            continue;
        }
        if (c != 1) { std::cout << "Invalid choice.\n"; continue; }

        const CropProfile* p = nullptr;
        IrrigationInput in;
        auto plans = pf.reminders.plans(s.userId);
        if (!plans.empty() && confirm("Use one of your registered crops?")) {
            for (std::size_t i = 0; i < plans.size(); ++i)
                std::cout << "  " << i + 1 << ". " << plans[i].cropName << " (planted " << plans[i].anchorDate.iso() << ")\n";
            const auto& pl = plans[static_cast<std::size_t>(askInt("Plan: ", 1, static_cast<int>(plans.size())) - 1)];
            p = pf.kb.findProfile(pl.profileId);
            in.daysAfterAnchor = static_cast<int>(daysBetween(pl.anchorDate, Date::today()));
        } else {
            p = pickCrop(pf.kb);
            if (!p) continue;
            auto d = askDate("Planting/transplanting date (YYYY-MM-DD): ", false);
            in.daysAfterAnchor = static_cast<int>(daysBetween(*d, Date::today()));
        }
        if (!p) { std::cout << "Crop profile not found.\n"; continue; }
        if (in.daysAfterAnchor < 0) { std::cout << "That date is in the future - nothing to irrigate yet.\n"; continue; }
        in.soilType = ask("Soil type (Enter to skip): ");
        in.measuredMoisturePercent = askOptDouble("MEASURED soil moisture % from a meter (Enter if not measured): ", 0, 100);
        in.rainfallLast7DaysMm = askOptDouble("Rainfall in the last 7 days, mm (Enter if unknown): ", 0, 2000);
        in.maxTemperatureC = askOptDouble("Today's max temperature C (Enter if unknown): ", -10, 55);

        auto a = adv.advise(*p, in);
        std::cout << "\n" << THIN << "\n" << p->nameEn << " - day " << in.daysAfterAnchor << (a.stage.empty() ? "" : " - " + a.stage) << "\n";
        std::cout << ">>> " << a.actionText << " " << qualityBadge(a.basis) << "\n" << THIN << "\n";
        for (const auto& r : a.reasons) std::cout << "- " << r << "\n";
        for (const auto& w : a.warnings) std::cout << "! " << w << "\n";
        std::cout << "\nWater-saving tips:\n";
        for (const auto& t : a.conservationTips) std::cout << "  * " << t << "\n";
        pause();
    }
}

// ====================================================================== 4. market prices
void printPrices(const std::vector<PriceRecord>& rows) {
    const Date today = Date::today();
    if (rows.empty()) {
        std::cout << "No price records found. Prices appear only after an administrator imports dated prices "
                     "from a real source (e.g. DAM market reports). The app never invents prices.\n";
        return;
    }
    for (const auto& r : rows) {
        std::cout << "  " << std::left << std::setw(14) << r.crop << std::setw(18) << r.market.substr(0, 17)
                  << "BDT " << std::setw(16) << (text::fmtMoney(r.priceMin) + "-" + text::fmtMoney(r.priceMax))
                  << "/" << std::setw(8) << r.unit << std::setw(10) << r.priceType << r.date.iso() << " " << r.time
                  << std::right << "  [" << MarketPriceService::freshnessLabel(MarketPriceService::freshness(r, today)) << "]\n";
        std::cout << "      " << r.district << (r.district.empty() ? "" : " | ") << "Source: " << r.source << "\n";
    }
}

void priceChart(const std::vector<PriceRecord>& h) {
    if (h.empty()) { std::cout << "No history available.\n"; return; }
    double mx = 0;
    for (const auto& r : h) mx = std::max(mx, (r.priceMin + r.priceMax) / 2);
    for (const auto& r : h) {
        const double avg = (r.priceMin + r.priceMax) / 2;
        const int bars = mx > 0 ? static_cast<int>(std::round(avg / mx * 40)) : 0;
        std::cout << "  " << r.date.iso() << " | " << text::repeat("#", bars) << " " << text::fmtMoney(avg) << " BDT/" << r.unit
                  << " (" << r.market << ")\n";
    }
}

void priceAdmin(Platform& pf, const Session& s) {
    while (true) {
        header("MARKET PRICE ADMINISTRATION");
        std::cout << "1. Add a price manually\n2. Import CSV\n3. Import JSON\n4. Export all prices to CSV\n"
                     "5. Sync from live API\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 1) {
            PriceRecord r;
            r.crop = askLine("Crop: ", 60, true);
            r.market = askLine("Market name: ", 80, true);
            r.district = askLine("District: ", 60, false);
            r.priceMin = askDouble("Minimum price (BDT): ", 0.01, 1000000);
            r.priceMax = askDouble("Maximum price (BDT): ", 0.01, 1000000);
            r.unit = pickOption({"kg", "maund", "quintal", "tonne", "piece", "hali", "dozen"}, "Unit: ");
            r.priceType = pickOption({"retail", "wholesale", "farmgate"}, "Price type: ");
            r.date = *askDate("Price date (YYYY-MM-DD or today): ", false);
            r.time = askLine("Time (HH:MM, optional): ", 8, false);
            r.source = askLine("Source (required, e.g. 'DAM daily report, Kawran Bazar'): ", 200, true);
            r.entryType = "manual";
            r.enteredBy = s.username;
            std::string err;
            std::cout << (pf.prices.add(r, err) ? "Price saved." : "Not saved: " + err) << "\n";
        } else if (c == 2 || c == 3) {
            std::cout << "CSV columns: crop,market,district,price_min,price_max,unit,price_type,date,time,source\n"
                         "(template: data/templates/market_prices_template.csv)\n";
            const std::string path = ask("File path: ");
            auto rep = (c == 2) ? pf.prices.importCsv(path, s.username) : pf.prices.importJson(path, s.username);
            std::cout << "Accepted: " << rep.accepted << ", rejected: " << rep.rejected << ", duplicates skipped: " << rep.duplicates << "\n";
            for (std::size_t i = 0; i < rep.errors.size() && i < 20; ++i) std::cout << "  " << rep.errors[i] << "\n";
            Log::info("MarketPrices", "import by " + s.username + ": " + std::to_string(rep.accepted) + " accepted");
        } else if (c == 4) {
            const std::string path = ask("Export to file (e.g. prices_export.csv): ");
            std::string err;
            std::cout << (pf.prices.exportCsv(path, err) ? "Exported." : "Failed: " + err) << "\n";
        } else if (c == 5) {
            UnconfiguredApiProvider provider;
            auto rep = pf.prices.syncFrom(provider);
            for (const auto& e : rep.errors) std::cout << e << "\n";
        } else { std::cout << "Invalid choice.\n"; continue; }
        pause();
    }
}

void pricesMenu(Platform& pf, const Session& s) {
    while (true) {
        header("CROP MARKET PRICES", "বাজার দর");
        std::cout << "All prices in BDT. Labels: LIVE / RECENTLY UPDATED (<= " << MarketPriceService::RECENT_DAYS
                  << " days) / MANUALLY UPDATED / OUTDATED (> " << MarketPriceService::OUTDATED_DAYS << " days)\n\n";
        std::cout << "1. Search crop prices\n2. Latest price per market for a crop\n3. Compare crops (per kg)\n"
                     "4. Price history chart\n5. Crops with price data\n";
        if (s.admin) std::cout << "6. Manage prices (admin)\n";
        std::cout << "0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 1) printPrices(pf.prices.search(ask("Crop name: ")));
        else if (c == 2) printPrices(pf.prices.latestPerMarket(ask("Crop name: ")));
        else if (c == 3) {
            std::cout << "Enter crop names separated by commas: ";
            std::string line = ask("");
            std::stringstream ss(line);
            std::string crop;
            const Date today = Date::today();
            while (std::getline(ss, crop, ',')) {
                crop = text::trim(crop);
                if (crop.empty()) continue;
                auto latest = pf.prices.latestPerMarket(crop);
                std::cout << "\n" << crop << ":\n";
                if (latest.empty()) std::cout << "  no data\n";
                for (const auto& r : latest) {
                    double kg = r.avgPerKg();
                    std::cout << "  " << std::left << std::setw(20) << r.market << std::right
                              << (kg > 0 ? text::fmtMoney(kg) + " BDT/kg" : "unit has no kg equivalent") << "  (" << r.priceType
                              << ", " << r.date.iso() << ", " << MarketPriceService::freshnessLabel(MarketPriceService::freshness(r, today)) << ")\n";
                }
            }
        } else if (c == 4) {
            const std::string crop = ask("Crop name: ");
            priceChart(pf.prices.history(crop, ask("Market (Enter for all markets): ")));
        } else if (c == 5) {
            auto crops = pf.prices.crops();
            if (crops.empty()) std::cout << "No price data imported yet.\n";
            for (const auto& cr : crops) std::cout << "  - " << cr << "\n";
        } else if (c == 6 && s.admin) { priceAdmin(pf, s); continue; }
        else { std::cout << "Invalid choice.\n"; continue; }
        pause();
    }
}

// ====================================================================== 5. marketplace
void printListing(const Listing& l, std::size_t index) {
    std::cout << "  " << index << ". " << l.title << "  [" << l.category << "]  BDT " << text::fmtMoney(l.priceBdt) << "/" << l.unit
              << "  qty " << text::fmtNumber(l.quantity, 2) << " " << l.unit << "  " << l.district << "  (" << l.status << ")\n";
}

void printListingDetail(const Marketplace& m, const Listing& l, const Session& s) {
    std::cout << "\n" << l.title << "\n" << THIN << "\nCategory: " << l.category << "\nPrice: BDT " << text::fmtMoney(l.priceBdt)
              << " per " << l.unit;
    if (auto kg = unitToKg(l.unit); kg && l.unit != "kg") std::cout << " (1 " << l.unit << " = " << *kg << " kg)";
    std::cout << "\nAvailable: " << l.quantity << " " << l.unit << "  |  Status: " << l.status << "\nLocation: " << l.district << "\n";
    if (!l.description.empty()) std::cout << "Description: " << l.description << "\n";
    if (!l.harvestInfo.empty()) std::cout << "Harvest/production info: " << l.harvestInfo << "\n";
    for (const auto& img : l.images) std::cout << "Image: " << img << "\n";
    const SellerProfile seller = m.profile(l.sellerId);
    std::cout << "Seller: " << (seller.displayName.empty() ? "(unnamed)" : seller.displayName) << ", " << seller.district << "\n";
    if (auto contact = m.sellerContactFor(s.userId, l.id))
        std::cout << "Seller phone: " << contact->phone << "\n";
    else
        std::cout << "Seller phone is shared after you place an order (privacy protection).\n";
}

void editProfile(Platform& pf, const Session& s) {
    SellerProfile p = pf.market.profile(s.userId);
    std::cout << "\nCurrent: name='" << p.displayName << "', district='" << p.district << "', phone='" << p.phone
              << "', age confirmed=" << (p.ageConfirmed ? "yes" : "no") << "\n";
    p.userId = s.userId;
    std::string v = askLine("Display name [" + (p.displayName.empty() ? s.username : p.displayName) + "]: ", 60, false);
    p.displayName = v.empty() ? (p.displayName.empty() ? s.username : p.displayName) : v;
    v = askLine("District [" + p.district + "]: ", 60, false);
    if (!v.empty()) p.district = v;
    v = askLine("Phone (shared only with your trading partners) [" + p.phone + "]: ", 20, false);
    if (!v.empty()) p.phone = v;
    std::cout << "Purchases require that you are 18 or older, or have a parent/guardian's consent and supervision.\n";
    p.ageConfirmed = confirm("Do you confirm this?");
    std::string err;
    std::cout << (pf.market.saveProfile(p, err) ? "Profile saved." : "Not saved: " + err) << "\n";
}

Listing askListing(const Listing* base) {
    Listing l = base ? *base : Listing{};
    auto keep = [&](const std::string& label, const std::string& cur, std::size_t max, bool required) {
        std::string v = askLine(label + (cur.empty() ? "" : " [" + cur + "]") + ": ", max, required && cur.empty());
        return v.empty() ? cur : v;
    };
    if (!base) {
        std::cout << "Category:\n";
        l.category = pickOption(Marketplace::categories(), "Category: ");
    }
    l.title = keep("Product name", l.title, 80, true);
    l.description = keep("Description", l.description, 500, false);
    if (!base) {
        std::cout << "Unit:\n";
        l.unit = pickOption(Marketplace::units(), "Unit: ");
    }
    auto price = askOptDouble("Price per " + l.unit + " in BDT" + (base ? " [" + text::fmtNumber(l.priceBdt, 2) + "]" : "") + ": ", 0.01, 10000000);
    if (price) l.priceBdt = *price;
    else if (!base) l.priceBdt = askDouble("Price is required: ", 0.01, 10000000);
    auto qty = askOptDouble("Available quantity (" + l.unit + ")" + (base ? " [" + text::fmtNumber(l.quantity, 2) + "]" : "") + ": ", 0, 1000000);
    if (qty) l.quantity = *qty;
    l.district = keep("Location / district", l.district, 60, false);
    if (l.category == "harvested_crop") l.harvestInfo = keep("Harvest date / production info", l.harvestInfo, 200, false);
    std::string img = askLine("Image file path or URL (optional, Enter to skip): ", 300, false);
    if (!img.empty()) l.images.push_back(img);
    if (l.category == "fertilizer" || l.category == "seeds")
        l.complianceConfirmed = confirm("Confirm this is a registered/certified product in original sealed packaging");
    return l;
}

void ordersView(Platform& pf, const Session& s, bool asSeller) {
    while (true) {
        auto orders = asSeller ? pf.market.ordersAsSeller(s.userId) : pf.market.ordersAsBuyer(s.userId);
        std::cout << "\n" << (asSeller ? "INCOMING ORDERS" : "MY ORDERS") << "\n" << THIN << "\n";
        if (orders.empty()) { std::cout << "No orders.\n"; return; }
        for (std::size_t i = 0; i < orders.size(); ++i) {
            const auto& o = orders[i];
            const Listing* l = pf.market.listing(o.listingId);
            std::cout << "  " << i + 1 << ". " << (l ? l->title : "(removed listing)") << "  qty " << o.quantity
                      << "  total BDT " << text::fmtMoney(o.total) << "  [" << o.status << "]  " << o.createdAt << "\n";
        }
        int n = askInt("Select order to manage (0 = back): ", 0, static_cast<int>(orders.size()));
        if (n == 0) return;
        const Order& o = orders[static_cast<std::size_t>(n - 1)];
        std::cout << "\nOrder " << o.id << "\nPayment: " << o.paymentMethod << "\nNote: " << o.note << "\nHistory:\n";
        for (const auto& h : o.history) std::cout << "  " << h.at << "  " << h.status << (h.note.empty() ? "" : " - " + h.note) << "\n";
        if (asSeller) {
            const SellerProfile buyer = pf.market.profile(o.buyerId);
            if (o.status != "rejected" && o.status != "cancelled")
                std::cout << "Buyer: " << buyer.displayName << ", " << buyer.district << ", phone " << buyer.phone << "\n";
        } else if (auto c = pf.market.sellerContactFor(s.userId, o.listingId)) {
            std::cout << "Seller: " << c->displayName << ", phone " << c->phone << "\n";
        }
        std::vector<std::string> actions = asSeller ? std::vector<std::string>{"accepted", "rejected", "ready", "completed", "cancelled"}
                                                    : std::vector<std::string>{"cancelled", "completed"};
        std::cout << "Change status to (0 = no change):\n";
        for (std::size_t i = 0; i < actions.size(); ++i) std::cout << "  " << i + 1 << ". " << actions[i] << "\n";
        int a = askInt("Action: ", 0, static_cast<int>(actions.size()));
        if (a == 0) continue;
        std::string err;
        std::cout << (pf.market.updateOrderStatus(s.userId, s.admin ? Role::Admin : Role::User, o.id,
                                                  actions[static_cast<std::size_t>(a - 1)], err) ? "Order updated." : "Not changed: " + err) << "\n";
    }
}

void marketplaceMenu(Platform& pf, const Session& s) {
    while (true) {
        header("AGRICULTURAL MARKETPLACE", "কৃষি বাজার (কেনা-বেচা)");
        std::cout << "Payments: cash on delivery / arranged with the seller. Online payment is NOT integrated.\n"
                     "Pesticides and hazardous chemicals cannot be listed.\n\n"
                     "BUY\n 1. Browse / search products\n 2. My orders\n"
                     "SELL\n 3. Create a listing\n 4. My listings (edit / pause / remove)\n 5. Incoming orders\n"
                     "ACCOUNT\n 6. My marketplace profile\n 7. Transaction history\n 0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        if (c == 1) {
            std::string kw = ask("Keyword (Enter for all): ");
            std::cout << "Category filter:\n  0. All\n";
            const auto& cats = Marketplace::categories();
            for (std::size_t i = 0; i < cats.size(); ++i) std::cout << "  " << i + 1 << ". " << cats[i] << "\n";
            int ci = askInt("Category: ", 0, static_cast<int>(cats.size()));
            std::string district = ask("District filter (Enter for all): ");
            auto maxPrice = askOptDouble("Maximum price BDT (Enter for any): ", 0, 10000000);
            auto list = pf.market.browse(kw, ci == 0 ? "" : cats[static_cast<std::size_t>(ci - 1)], district, maxPrice);
            if (list.empty()) { std::cout << "\nNo products match.\n"; pause(); continue; }
            std::cout << "\n";
            for (std::size_t i = 0; i < list.size(); ++i) printListing(list[i], i + 1);
            int n = askInt("\nView product (0 = back): ", 0, static_cast<int>(list.size()));
            if (n == 0) continue;
            const Listing& l = list[static_cast<std::size_t>(n - 1)];
            printListingDetail(pf.market, l, s);
            if (l.sellerId != s.userId && confirm("Place an order?")) {
                double qty = askDouble("Quantity (" + l.unit + "): ", 0.001, l.quantity);
                std::cout << "Total: BDT " << text::fmtMoney(qty * l.priceBdt) << " - payment: cash on delivery / arrange with seller.\n";
                std::string note = askLine("Note to seller (optional): ", 200, false);
                if (confirm("Confirm order")) {
                    std::string err;
                    std::cout << (pf.market.placeOrder(s.userId, l.id, qty, note, err) ? "Order placed. The seller will be notified in their dashboard."
                                                                                        : "Order failed: " + err) << "\n";
                }
            }
        } else if (c == 2) { ordersView(pf, s, false); continue; }
        else if (c == 3) {
            if (pf.market.profile(s.userId).phone.empty()) {
                std::cout << "Please complete your marketplace profile first.\n";
                editProfile(pf, s);
            }
            Listing l = askListing(nullptr);
            std::string err;
            std::cout << (pf.market.createListing(s.userId, l, err) ? "Listing published." : "Not published: " + err) << "\n";
        } else if (c == 4) {
            auto mine = pf.market.listingsOf(s.userId);
            if (mine.empty()) { std::cout << "You have no listings.\n"; pause(); continue; }
            for (std::size_t i = 0; i < mine.size(); ++i) printListing(mine[i], i + 1);
            int n = askInt("Select listing (0 = back): ", 0, static_cast<int>(mine.size()));
            if (n == 0) continue;
            Listing l = mine[static_cast<std::size_t>(n - 1)];
            std::cout << "1. Edit  2. Pause  3. Re-activate  4. Remove\n";
            int a = askInt("Action: ", 1, 4);
            std::string err;
            bool ok = false;
            if (a == 1) { Listing ch = askListing(&l); ch.status = l.status; ok = pf.market.updateListing(s.userId, Role::User, l.id, ch, err); }
            else if (a == 2 || a == 3) { l.status = (a == 2) ? "paused" : "active"; ok = pf.market.updateListing(s.userId, Role::User, l.id, l, err); }
            else if (confirm("Remove this listing permanently?")) ok = pf.market.removeListing(s.userId, Role::User, l.id, err);
            std::cout << (ok ? "Done." : "Not changed: " + err) << "\n";
        } else if (c == 5) { ordersView(pf, s, true); continue; }
        else if (c == 6) editProfile(pf, s);
        else if (c == 7) {
            double bought = 0, sold = 0;
            std::cout << "\nCompleted purchases:\n";
            for (const auto& o : pf.market.ordersAsBuyer(s.userId))
                if (o.status == "completed") { bought += o.total; std::cout << "  " << o.createdAt << "  BDT " << text::fmtMoney(o.total) << "\n"; }
            std::cout << "Completed sales:\n";
            for (const auto& o : pf.market.ordersAsSeller(s.userId))
                if (o.status == "completed") { sold += o.total; std::cout << "  " << o.createdAt << "  BDT " << text::fmtMoney(o.total) << "\n"; }
            std::cout << "Total bought: BDT " << text::fmtMoney(bought) << " | Total sold: BDT " << text::fmtMoney(sold)
                      << "\n(Records of orders arranged through the app; payments are made outside the app.)\n";
        } else { std::cout << "Invalid choice.\n"; continue; }
        pause();
    }
}

// ====================================================================== 6. encyclopedia
void printProfile(const KnowledgeBase& kb, const CropProfile& p) {
    auto row = [](int n, const std::string& label, const std::string& value) {
        std::cout << std::setw(2) << n << ". " << label << ": " << (value.empty() ? "[NOT AVAILABLE]" : value) << "\n";
    };
    std::cout << "\n" << LINE << "\n  " << p.nameEn << "  |  " << p.nameBn << "\n" << LINE << "\n";
    showQuality(p.quality);
    const Crop* c = kb.cropRecord(p);
    std::string soils;
    for (const auto& s : p.soilTypes) soils += (soils.empty() ? "" : ", ") + s;
    row(1, "Name (English / Bengali)", p.nameEn + " / " + p.nameBn);
    row(2, "Category", p.category);
    row(3, "Suitable seasons", seasonsText(p));
    row(4, "Suitable soils", soils);
    row(5, "Soil pH", c ? text::fmtNumber(c->minPH, 1) + " - " + text::fmtNumber(c->maxPH, 1) + " (from crop database)" : "");
    row(6, "Temperature", p.temperature + (c ? " | database range " + text::fmtNumber(c->minTemperature, 0) + "-" + text::fmtNumber(c->maxTemperature, 0) + " C" : ""));
    row(7, "Rainfall", p.rainfall);
    row(8, "Water requirement", p.waterRequirement + " (demand: " + p.waterDemand + ")");
    row(9, "Seed selection", p.seedSelection);
    row(10, "Land preparation", p.landPreparation);
    row(11, "Sowing / transplanting", p.sowingMethod + " Window: " + windowText(p.sowingWindow) +
            (p.transplantWindow ? "; transplant " + windowText(*p.transplantWindow) : "") +
            (p.seedRateKgPerHa ? "; seed rate " + text::fmtNumber(p.seedRateKgPerHa->first, 0) + "-" +
                                 text::fmtNumber(p.seedRateKgPerHa->second, 0) + " kg/ha" : ""));
    const FertilizerGuide* g = kb.guideFor(p);
    std::string fert = g ? qualityBadge(g->quality) + " see Fertilizer Recommendations menu; source: " + g->source
                         : qualityBadge(Quality::Unavailable) + " no verified dose stored - use DAE online fertilizer recommendation";
    row(12, "Fertilizer requirements", fert);
    row(13, "Irrigation", p.irrigation);
    std::string stages;
    for (const auto& s : p.stages) stages += "\n      day " + std::to_string(s.startDay) + "-" + std::to_string(s.endDay) + ": " + s.name + " (" + s.nameBn + ")";
    row(14, "Growth stages", stages);
    std::string pests;
    for (const auto& d : p.pests) pests += (pests.empty() ? "" : ", ") + d;
    row(15, "Common diseases and pests", pests);
    row(16, "Prevention and management", p.diseaseManagement);
    row(17, "Harvesting time", p.harvest + " (" + std::to_string(p.durationDays.first) + "-" + std::to_string(p.durationDays.second) + " days)");
    row(18, "Expected yield", text::fmtNumber(p.yieldTHa.first, 1) + "-" + text::fmtNumber(p.yieldTHa.second, 1) + " t/ha " +
            qualityBadge(Quality::CompiledReference) + (p.yieldNote.empty() ? "" : " " + p.yieldNote));
    row(19, "Storage", p.storage);
    row(20, "Estimated cultivation cost", "");
    std::cout << "    (No verified cost data is stored; costs vary by district and year.)\n";
    std::cout << "Sources to verify: ";
    for (const auto& s : p.sources) std::cout << "\n  - " << s;
    std::cout << "\nLast reviewed: " << p.lastReviewed << "\n";
}

void encyclopediaMenu(Platform& pf, const Session&) {
    while (true) {
        header("CROP ENCYCLOPEDIA", "ফসল বিশ্বকোষ");
        std::cout << pf.kb.profiles().size() << " detailed crop profiles; " << pf.kb.cropsWithoutProfile().size()
                  << " more crops have basic database ranges only.\n\n"
                     "1. View a crop profile\n2. Search by name\n3. Browse by category\n4. Filter by season\n"
                     "5. Filter by soil type\n6. Compare two crops\n7. Crops with basic data only\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        std::vector<const CropProfile*> list;
        if (c == 1) { if (auto p = pickCrop(pf.kb)) printProfile(pf.kb, *p); pause(); continue; }
        if (c == 2) list = pf.kb.search(ask("Name (English or Bengali): "));
        else if (c == 3) list = pf.kb.filter(pickOption(pf.kb.categories(), "Category: "), "", "");
        else if (c == 4) list = pf.kb.filter("", pickOption({"Rabi", "Kharif-I", "Kharif-II"}, "Season: "), "");
        else if (c == 5) list = pf.kb.filter("", "", pickOption({"Clay", "Clay Loam", "Loam", "Sandy Loam", "Silty Clay Loam"}, "Soil: "));
        else if (c == 6) {
            const CropProfile* a = pickCrop(pf.kb, "comparison (first)");
            const CropProfile* b = a ? pickCrop(pf.kb, "comparison (second)") : nullptr;
            if (!a || !b) continue;
            auto cmp = [&](const std::string& label, const std::string& x, const std::string& y) {
                std::cout << std::left << std::setw(18) << label << std::setw(32) << x.substr(0, 31) << y.substr(0, 31) << std::right << "\n";
            };
            std::cout << "\n";
            cmp("", a->nameEn, b->nameEn);
            cmp("Category", a->category, b->category);
            cmp("Seasons", seasonsText(*a), seasonsText(*b));
            cmp("Duration (days)", std::to_string(a->durationDays.first) + "-" + std::to_string(a->durationDays.second),
                std::to_string(b->durationDays.first) + "-" + std::to_string(b->durationDays.second));
            cmp("Water demand", a->waterDemand, b->waterDemand);
            cmp("Yield (t/ha)", text::fmtNumber(a->yieldTHa.first, 1) + "-" + text::fmtNumber(a->yieldTHa.second, 1),
                text::fmtNumber(b->yieldTHa.first, 1) + "-" + text::fmtNumber(b->yieldTHa.second, 1));
            const Crop* ca = pf.kb.cropRecord(*a);
            const Crop* cb = pf.kb.cropRecord(*b);
            cmp("pH range", ca ? text::fmtNumber(ca->minPH, 1) + "-" + text::fmtNumber(ca->maxPH, 1) : "n/a",
                cb ? text::fmtNumber(cb->minPH, 1) + "-" + text::fmtNumber(cb->maxPH, 1) : "n/a");
            cmp("Fertilizer data", pf.kb.guideFor(*a) ? qualityBadge(pf.kb.guideFor(*a)->quality) : "[NOT AVAILABLE]",
                pf.kb.guideFor(*b) ? qualityBadge(pf.kb.guideFor(*b)->quality) : "[NOT AVAILABLE]");
            cmp("Home garden", a->homeGarden ? "yes" : "no", b->homeGarden ? "yes" : "no");
            pause();
            continue;
        } else if (c == 7) {
            for (const auto& cr : pf.kb.cropsWithoutProfile())
                std::cout << "  " << cr.id << " " << cr.name << " | pH " << cr.minPH << "-" << cr.maxPH << " | "
                          << cr.minTemperature << "-" << cr.maxTemperature << " C | soil " << cr.soilType << "\n";
            std::cout << "Detailed cultivation information for these crops is [NOT AVAILABLE] offline yet.\n";
            pause();
            continue;
        } else { std::cout << "Invalid choice.\n"; continue; }

        if (list.empty()) { std::cout << "No crops found.\n"; pause(); continue; }
        for (std::size_t i = 0; i < list.size(); ++i)
            std::cout << "  " << i + 1 << ". " << list[i]->nameEn << " (" << list[i]->nameBn << ") - " << list[i]->category << " - " << seasonsText(*list[i]) << "\n";
        int n = askInt("View profile (0 = back): ", 0, static_cast<int>(list.size()));
        if (n > 0) { printProfile(pf.kb, *list[static_cast<std::size_t>(n - 1)]); pause(); }
    }
}

// ====================================================================== 7. family planner
std::string familyPlanText(const FamilyPlan& p) {
    std::ostringstream o;
    o << "Family of " << p.input.familySize << ", " << p.input.spaceType << " " << text::fmtNumber(p.input.areaM2, 1)
      << " m2 (plantable " << text::fmtNumber(p.plantableM2, 1) << " m2), season " << p.season << ", horizon "
      << p.input.horizonDays << " days\n";
    for (const auto& c : p.crops) {
        o << "\n* " << c.crop->nameEn << " (" << c.crop->nameBn << ")" << (c.sowNow ? "  - plant now" : "") << "\n";
        o << "   Area: " << text::fmtNumber(c.areaM2, 2) << " m2";
        if (c.plants) o << " | Plants: " << c.plants;
        if (c.containers) o << " | Containers: " << c.containers;
        o << "\n   Plant: " << c.plantDate.pretty() << " | Harvest: " << c.harvestFrom.pretty() << " - " << c.harvestTo.pretty() << "\n";
        o << "   Est. production: " << text::fmtNumber(c.minKg, 1) << "-" << text::fmtNumber(c.maxKg, 1) << " kg " << qualityBadge(Quality::Estimate) << "\n";
        o << "   Seeds: " << c.seedNote << "\n   Growing medium: " << c.mediumNote << "\n   Fertilizer: " << c.fertilizerNote
          << "\n   Water: " << c.waterNote << "\n";
    }
    o << "\nSUSTAINABILITY ANALYSIS " << qualityBadge(Quality::Estimate) << "\n";
    o << "Household need (" << p.input.gramsPerPersonPerDay << " g fruit+vegetables/person/day x " << p.input.horizonDays
      << " days): " << text::fmtNumber(p.requirementKg, 0) << " kg\n";
    o << "Garden production: " << text::fmtNumber(p.productionMinKg, 1) << "-" << text::fmtNumber(p.productionMaxKg, 1) << " kg\n";
    o << "Coverage of need: " << text::fmtNumber(p.coverageMinPct, 0) << "% - " << text::fmtNumber(p.coverageMaxPct, 0) << "%\n";
    o << "Setup cost: " << (p.setupCostBdt ? "about BDT " + text::fmtMoney(*p.setupCostBdt) + " " + qualityBadge(Quality::Estimate)
                                           : std::string("[NOT AVAILABLE] - enter local prices to calculate")) << "\n";
    o << "Year-round options: ";
    for (const auto& y : p.yearRoundCrops) o << y << "; ";
    o << "\nSeasonal rotation:\n";
    for (const auto& [season, crops] : p.rotation) {
        o << "  " << season << ": ";
        for (const auto& c : crops) o << c << "; ";
        o << "\n";
    }
    for (const auto& n : p.notes) o << "Note: " << n << "\n";
    return o.str();
}

void familyMenu(Platform& pf, const Session& s) {
    FamilyPlanner planner(pf.kb);
    header("FAMILY SUSTAINABILITY PLANNER", "পারিবারিক খাদ্য উৎপাদন পরিকল্পনা");
    std::cout << "1. Create a garden plan\n2. View my saved garden plans\n0. Back\n";
    const int top = menuChoice();
    if (top == 2) { viewSavedPlans(s, "family"); pause(); return; }
    if (top != 1) return;

    FamilyInput in;
    std::cout << "\nFamily size: 1. 1-2 members  2. 3-5 members  3. 6-10 members  4. Custom\n";
    int f = askInt("Choice: ", 1, 4);
    in.familySize = f == 1 ? 2 : f == 2 ? 4 : f == 3 ? 8 : askInt("Number of family members (1-50): ", 1, 50);
    std::cout << "Gardening space: 1. Rooftop  2. Backyard  3. Small home garden  4. Balcony / containers  5. Custom land\n";
    static const char* spaces[] = {"rooftop", "backyard", "small_garden", "balcony", "custom"};
    static const double defaults[] = {30, 50, 20, 4, 40};
    int sp = askInt("Choice: ", 1, 5);
    in.spaceType = spaces[sp - 1];
    auto area = askOptDouble("Available area in square metres [" + text::fmtNumber(defaults[sp - 1], 0) + "] (1 decimal = 40.47 m2): ", 0.5, 5000);
    in.areaM2 = area ? *area : defaults[sp - 1];
    if (confirm("Enter local prices for a setup-cost estimate?")) {
        in.costPerContainer = askOptDouble("  Price per container/grow bag (BDT): ", 0, 100000).value_or(0);
        in.costPerSeedPacket = askOptDouble("  Price per seed packet or seedling lot (BDT): ", 0, 100000).value_or(0);
        in.costPerKgCompost = askOptDouble("  Price per kg compost/vermicompost (BDT): ", 0, 10000).value_or(0);
    }
    while (true) {
        FamilyPlan plan = planner.plan(in);
        const std::string txt = familyPlanText(plan);
        std::cout << "\n" << LINE << "\n  YOUR GARDEN PLAN\n" << LINE << "\n" << txt;
        std::cout << "\n1. Change area  2. Change family size  3. Save plan  4. Register a crop for reminders  0. Done\n";
        int c = menuChoice();
        if (c == 1) in.areaM2 = askDouble("New area (m2): ", 0.5, 5000);
        else if (c == 2) in.familySize = askInt("Family members (1-50): ", 1, 50);
        else if (c == 3) savePlanSnapshot(s, "family", txt);
        else if (c == 4) {
            if (plan.crops.empty()) continue;
            for (std::size_t i = 0; i < plan.crops.size(); ++i) std::cout << "  " << i + 1 << ". " << plan.crops[i].crop->nameEn << "\n";
            const auto& gc = plan.crops[static_cast<std::size_t>(askInt("Crop: ", 1, static_cast<int>(plan.crops.size())) - 1)];
            std::string err;
            std::cout << (pf.reminders.createPlan(s.userId, *gc.crop, gc.plantDate, gc.areaM2, "m2", "home garden", "", err)
                              ? "Registered - see Farming Reminders." : "Not registered: " + err) << "\n";
        } else return;
    }
}

// ====================================================================== 8. land planner
std::string landPlanText(const LandPlan& p) {
    std::ostringstream o;
    const LandInput& in = p.input;
    o << "Land: " << in.area << " " << areaUnitName(in.unit) << " = " << text::fmtNumber(p.totalHa, 4) << " ha = "
      << text::fmtNumber(convertArea(p.totalHa, AreaUnit::Hectare, AreaUnit::Acre), 3) << " acre = "
      << text::fmtNumber(convertArea(p.totalHa, AreaUnit::Hectare, AreaUnit::Decimal), 1) << " decimal = "
      << text::fmtNumber(convertArea(p.totalHa, AreaUnit::Hectare, AreaUnit::Bigha, in.settings), 2) << " bigha (1 bigha = "
      << in.settings.decimalsPerBigha << " decimal)\n";
    o << "Season " << in.season << " | soil " << in.soilType << (in.soilPh ? " pH " + text::fmtNumber(*in.soilPh, 1) : "")
      << " | irrigation " << (in.irrigation == IrrigationAccess::Full ? "full" : in.irrigation == IrrigationAccess::Partial ? "partial" : "none")
      << (in.district.empty() ? "" : " | " + in.district) << "\n";
    o << "Allocated " << text::fmtNumber(p.allocatedHa, 4) << " of " << text::fmtNumber(p.totalHa, 4) << " ha\n";
    for (const auto& c : p.crops) {
        o << "\n* " << c.crop->nameEn << " (" << c.crop->nameBn << ")  suitability " << c.suitability << "/100";
        for (const auto& n : c.suitabilityNotes) o << " [" << n << "]";
        o << "\n   Area: " << text::fmtNumber(c.areaInUnit, 3) << " " << areaUnitName(in.unit) << " (" << text::fmtNumber(c.areaHa, 4) << " ha)\n";
        o << "   Seed: " << (c.seedKg ? rangeText(c.seedKg->first, c.seedKg->second, 1) + " kg " + qualityBadge(Quality::CompiledReference)
                                      : std::string("[NOT AVAILABLE]")) << "\n";
        o << "   Fertilizer " << qualityBadge(c.fertilizer.quality) << ": ";
        if (c.fertilizer.lines.empty()) o << (c.fertilizer.quality == Quality::Conflicting ? "sources conflict - see Fertilizer menu" : "no verified dose stored");
        for (const auto& l : c.fertilizer.lines) o << l.product << " " << rangeText(l.minKg, l.maxKg, 1) << doseUnit(l.product) << "; ";
        o << "\n   Irrigation: " << c.irrigationSummary << "\n";
        o << "   Duration: " << c.durationDays.first << "-" << c.durationDays.second << " days\n";
        o << "   Est. production: " << text::fmtNumber(c.productionMinKg, 0) << "-" << text::fmtNumber(c.productionMaxKg, 0) << " kg " << qualityBadge(Quality::Estimate) << "\n";
        o << "   Cost: " << (c.costBdt ? "BDT " + text::fmtMoney(*c.costBdt) + " (your figure)" : std::string("[NOT AVAILABLE] - enter your cost per hectare")) << "\n";
        if (c.valueBdt) {
            o << "   Selling value: BDT " << text::fmtMoney(c.valueBdt->first) << "-" << text::fmtMoney(c.valueBdt->second)
              << " at " << text::fmtMoney(*c.pricePerKg) << " BDT/kg (" << c.priceSource << ") " << qualityBadge(Quality::Estimate) << "\n";
            if (c.profitBdt) o << "   Profit/loss: BDT " << text::fmtMoney(c.profitBdt->first) << " to " << text::fmtMoney(c.profitBdt->second) << " " << qualityBadge(Quality::Estimate) << "\n";
        } else {
            o << "   Selling value: [NOT AVAILABLE] - no recent price data; enter an expected price\n";
        }
    }
    o << "\nRotation ideas for other seasons:\n";
    for (const auto& [season, crops] : p.rotation) {
        o << "  " << season << ": ";
        for (const auto& c : crops) o << c << "; ";
        o << "\n";
    }
    for (const auto& w : p.warnings) o << "! " << w << "\n";
    o << "Allocations are illustrative and depend on your soil, location, season and water; confirm with your local "
         "Sub-Assistant Agriculture Officer.\n";
    return o.str();
}

void landMenu(Platform& pf, const Session& s) {
    LandPlanner planner(pf.kb, &pf.prices);
    header("LAND-BASED CROP PLANNING", "জমি-ভিত্তিক ফসল পরিকল্পনা");
    std::cout << "1. Plan my land\n2. Unit converter\n3. View my saved land plans\n0. Back\n";
    const int top = menuChoice();
    if (top == 3) { viewSavedPlans(s, "land"); pause(); return; }
    if (top == 2) {
        AreaSettings st;
        const double v = askDouble("Area value: ", 0.000001, 1e9);
        const AreaUnit u = askUnit(st);
        for (AreaUnit t : {AreaUnit::Decimal, AreaUnit::Katha, AreaUnit::Bigha, AreaUnit::Acre, AreaUnit::Hectare, AreaUnit::SquareMetre})
            std::cout << "  = " << text::fmtNumber(convertArea(v, u, t, st), 4) << " " << areaUnitName(t) << "\n";
        std::cout << "(1 acre = 100 decimal = 0.4047 ha; 1 bigha = " << st.decimalsPerBigha << " decimal; 1 katha = 1/20 bigha)\n";
        pause();
        return;
    }
    if (top != 1) return;

    LandInput in;
    in.area = askDouble("Total land area: ", 0.0001, 100000);
    in.unit = askUnit(in.settings);
    in.soilType = pickOption({"Clay", "Clay Loam", "Loam", "Sandy Loam", "Silty Clay Loam"}, "Soil type: ");
    in.soilPh = askOptDouble("Soil pH (Enter to skip): ", 0, 14);
    std::cout << "Irrigation facility: 1. Full  2. Partial  3. None (rain-fed)\n";
    int ir = askInt("Choice: ", 1, 3);
    in.irrigation = ir == 1 ? IrrigationAccess::Full : ir == 2 ? IrrigationAccess::Partial : IrrigationAccess::None;
    in.district = askLine("District (optional): ", 60, false);
    std::cout << "Current season is " << seasonForDate(Date::today()) << ".\n";
    in.season = pickOption({"Rabi", "Kharif-I", "Kharif-II"}, "Season to plan: ");
    in.numberOfCrops = askInt("How many crops (1-4): ", 1, 4);

    auto cands = planner.candidates(in);
    std::cout << "\nSuitable crops (best first):\n";
    for (std::size_t i = 0; i < cands.size() && i < 10; ++i)
        std::cout << "  " << cands[i].first->nameEn << " - suitability " << cands[i].second << "/100\n";
    if (confirm("Choose the crops yourself (otherwise the best-ranked are used)?")) {
        for (int i = 0; i < in.numberOfCrops; ++i)
            if (auto p = pickCrop(pf.kb, "crop " + std::to_string(i + 1))) in.preferredCropIds.push_back(p->id);
    }

    while (true) {
        LandPlan plan;
        std::string err;
        if (!planner.plan(in, plan, err)) {
            std::cout << "Cannot create plan: " << err << "\n";
            in.sharesPercent.clear();
            if (!confirm("Try again with equal allocation?")) return;
            continue;
        }
        const std::string txt = landPlanText(plan);
        std::cout << "\n" << LINE << "\n  LAND PLAN\n" << LINE << "\n" << txt;
        std::cout << "\n1. Modify allocation (%)  2. Enter costs and expected prices  3. Save plan  "
                     "4. Register a crop for reminders  0. Done\n";
        int c = menuChoice();
        if (c == 1) {
            in.sharesPercent.clear();
            in.preferredCropIds.clear();
            for (const auto& cr : plan.crops) {
                in.preferredCropIds.push_back(cr.crop->id);
                in.sharesPercent.push_back(askDouble("  % of land for " + cr.crop->nameEn + ": ", 0, 100));
            }
            in.numberOfCrops = static_cast<int>(plan.crops.size());
        } else if (c == 2) {
            in.costPerHaBdt.clear();
            in.pricePerKgBdt.clear();
            in.preferredCropIds.clear();
            for (const auto& cr : plan.crops) {
                in.preferredCropIds.push_back(cr.crop->id);
                in.costPerHaBdt.push_back(askOptDouble("  Cultivation cost per hectare for " + cr.crop->nameEn + " (BDT, Enter = unknown): ", 0, 1e8).value_or(0));
                in.pricePerKgBdt.push_back(askOptDouble("  Expected selling price per kg (BDT, Enter = use price database): ", 0, 100000).value_or(0));
            }
        } else if (c == 3) savePlanSnapshot(s, "land", txt);
        else if (c == 4) {
            for (std::size_t i = 0; i < plan.crops.size(); ++i) std::cout << "  " << i + 1 << ". " << plan.crops[i].crop->nameEn << "\n";
            const auto& lc = plan.crops[static_cast<std::size_t>(askInt("Crop: ", 1, static_cast<int>(plan.crops.size())) - 1)];
            auto d = askDate("Planting/transplanting date (YYYY-MM-DD): ", false);
            std::string e;
            std::cout << (pf.reminders.createPlan(s.userId, *lc.crop, *d, lc.areaInUnit, areaUnitName(in.unit), "field", in.district, e)
                              ? "Registered - see Farming Reminders." : "Not registered: " + e) << "\n";
        } else return;
    }
}

// ====================================================================== 9. reminders
void printReminders(const std::vector<Reminder>& rs, bool numbered) {
    if (rs.empty()) { std::cout << "  (none)\n"; return; }
    for (std::size_t i = 0; i < rs.size(); ++i) {
        const auto& r = rs[i];
        std::cout << "  " << (numbered ? std::to_string(i + 1) + ". " : "") << r.date.pretty() << "  [" << r.type << "] " << r.title
                  << (r.estimated ? "  (estimated date)" : "") << (r.status != "pending" ? "  <" + r.status + ">" : "") << "\n";
    }
}

Reminder* selectReminder(std::vector<Reminder>& rs) {
    if (rs.empty()) return nullptr;
    printReminders(rs, true);
    int n = askInt("Select (0 = back): ", 0, static_cast<int>(rs.size()));
    return n == 0 ? nullptr : &rs[static_cast<std::size_t>(n - 1)];
}

void remindersMenu(Platform& pf, const Session& s) {
    while (true) {
        header("FARMING REMINDERS", "কৃষি কাজের রিমাইন্ডার");
        const Date today = Date::today();
        auto late = pf.reminders.overdue(s.userId, today);
        auto todayList = pf.reminders.due(s.userId, today, 1);
        std::cout << "Today " << today.pretty() << ": " << todayList.size() << " task(s) due, " << late.size() << " overdue.\n"
                  << "Desktop notifications: " << (Notifier::enabled() ? "ON" : "OFF (set SCRS_DESKTOP_NOTIFY=1 to enable)") << "\n\n"
                  << "1. Dashboard (overdue, today, next 7 days)\n2. Register a crop (start a cultivation plan)\n"
                     "3. My active crops and their schedules\n4. Daily schedule (pick a date)\n5. Weekly schedule\n"
                     "6. Mark a task done / cancel / reschedule\n7. Add a custom reminder\n"
                     "8. Shift a crop's whole schedule\n9. Finish / archive a crop plan\n10. Test desktop notification\n0. Back\n";
        const int c = menuChoice();
        if (c == 0) return;
        std::string err;
        if (c == 1) {
            std::cout << "\nOVERDUE:\n"; printReminders(late, false);
            std::cout << "TODAY:\n"; printReminders(todayList, false);
            std::cout << "NEXT 7 DAYS:\n"; printReminders(pf.reminders.due(s.userId, today.addDays(1), 7), false);
            std::cout << "\nEstimated dates come from general crop schedules - they are not soil-moisture measurements.\n";
        } else if (c == 2) {
            const CropProfile* p = pickCrop(pf.kb, "your cultivation plan");
            if (!p) continue;
            std::cout << "Suggested " << p->anchor << " window: " << windowText(p->anchorWindow()) << "\n";
            auto d = askDate("Actual " + p->anchor + " date (YYYY-MM-DD or today): ", false);
            AreaSettings st;
            double area = askDouble("Land area: ", 0.0001, 100000);
            AreaUnit u = askUnit(st);
            std::string method = askLine("Farming method (e.g. transplanted, line sowing, container): ", 60, false);
            std::string note = askLine("Variety / note (optional): ", 200, false);
            std::string id;
            if (pf.reminders.createPlan(s.userId, *p, *d, area, areaUnitName(u), method, note, err, &id)) {
                std::cout << "\nCrop registered. Schedule generated " << qualityBadge(Quality::Estimate) << ":\n";
                printReminders(pf.reminders.forPlan(s.userId, id), false);
            } else std::cout << "Not registered: " << err << "\n";
        } else if (c == 3) {
            auto plans = pf.reminders.plans(s.userId);
            if (plans.empty()) { std::cout << "No active crops.\n"; pause(); continue; }
            for (std::size_t i = 0; i < plans.size(); ++i) {
                const auto& p = plans[i];
                const CropProfile* prof = pf.kb.findProfile(p.profileId);
                const int day = static_cast<int>(daysBetween(p.anchorDate, today));
                const GrowthStage* st = prof ? FarmingCalendar::stageAt(*prof, day) : nullptr;
                std::cout << "  " << i + 1 << ". " << p.cropName << " - " << p.areaValue << " " << p.areaUnit << " - planted "
                          << p.anchorDate.pretty() << " (day " << day << (st ? ", " + st->name : "") << ")\n";
            }
            int n = askInt("Show schedule for (0 = back): ", 0, static_cast<int>(plans.size()));
            if (n > 0) printReminders(pf.reminders.forPlan(s.userId, plans[static_cast<std::size_t>(n - 1)].id), false);
        } else if (c == 4) {
            auto d = askDate("Date (YYYY-MM-DD or today): ", false);
            printReminders(pf.reminders.due(s.userId, *d, 1), false);
        } else if (c == 5) {
            Date start = today.addDays(-today.weekday());
            for (int i = 0; i < 7; ++i) {
                Date d = start.addDays(i);
                static const char* days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
                std::cout << days[i] << " " << d.pretty() << (d == today ? "  <- today" : "") << "\n";
                for (const auto& r : pf.reminders.due(s.userId, d, 1)) std::cout << "     - " << r.title << "\n";
            }
        } else if (c == 6) {
            auto list = pf.reminders.overdue(s.userId, today);
            auto next = pf.reminders.due(s.userId, today, 30);
            list.insert(list.end(), next.begin(), next.end());
            Reminder* r = selectReminder(list);
            if (!r) { std::cout << "No pending tasks.\n"; pause(); continue; }
            std::cout << "1. Mark done  2. Cancel  3. Reschedule\n";
            int a = askInt("Action: ", 1, 3);
            bool ok = a == 1 ? pf.reminders.setStatus(s.userId, r->id, "done", err)
                    : a == 2 ? pf.reminders.setStatus(s.userId, r->id, "cancelled", err)
                             : pf.reminders.reschedule(s.userId, r->id, *askDate("New date: ", false), err);
            std::cout << (ok ? "Updated." : "Not updated: " + err) << "\n";
        } else if (c == 7) {
            std::string title = askLine("Reminder text: ", 120, true);
            auto d = askDate("Date (YYYY-MM-DD or today): ", false);
            std::string planId;
            auto plans = pf.reminders.plans(s.userId);
            if (!plans.empty() && confirm("Attach to one of your crops?")) {
                for (std::size_t i = 0; i < plans.size(); ++i) std::cout << "  " << i + 1 << ". " << plans[i].cropName << "\n";
                planId = plans[static_cast<std::size_t>(askInt("Crop: ", 1, static_cast<int>(plans.size())) - 1)].id;
            }
            std::cout << (pf.reminders.addCustom(s.userId, planId, *d, title, err) ? "Reminder added." : "Not added: " + err) << "\n";
        } else if (c == 8 || c == 9) {
            auto plans = pf.reminders.plans(s.userId);
            if (plans.empty()) { std::cout << "No active crops.\n"; pause(); continue; }
            for (std::size_t i = 0; i < plans.size(); ++i) std::cout << "  " << i + 1 << ". " << plans[i].cropName << " (" << plans[i].anchorDate.iso() << ")\n";
            const auto& p = plans[static_cast<std::size_t>(askInt("Crop: ", 1, static_cast<int>(plans.size())) - 1)];
            bool ok = (c == 8) ? pf.reminders.shiftPlan(s.userId, p.id, askInt("Shift by days (-60 to 60, e.g. 7 or -5): ", -60, 60), err)
                               : (confirm("Archive this crop and cancel its pending reminders?") && pf.reminders.closePlan(s.userId, p.id, err));
            std::cout << (ok ? "Done." : "Not changed. " + err) << "\n";
        } else if (c == 10) {
            std::cout << (Notifier::desktop("Smart Crop", "Test notification from the farming reminder system")
                              ? "Notification sent." : "Desktop notification unavailable or disabled; in-app reminders still work.") << "\n";
        } else { std::cout << "Invalid choice.\n"; continue; }
        pause();
    }
}

// ====================================================================== admin
void adminMarketplace(Platform& pf, const Session& s) {
    auto all = pf.market.allListings();
    std::cout << "\nALL LISTINGS (" << all.size() << ")\n";
    for (std::size_t i = 0; i < all.size(); ++i) printListing(all[i], i + 1);
    auto orders = pf.market.allOrders();
    std::map<std::string, int> byStatus;
    for (const auto& o : orders) byStatus[o.status]++;
    std::cout << "\nOrders: " << orders.size() << " (";
    for (const auto& [k, v] : byStatus) std::cout << k << " " << v << "; ";
    std::cout << ")\n";
    if (all.empty()) return;
    int n = askInt("Remove a listing that breaks the rules (0 = none): ", 0, static_cast<int>(all.size()));
    if (n == 0) return;
    std::string err;
    std::cout << (pf.market.removeListing(s.userId, Role::Admin, all[static_cast<std::size_t>(n - 1)].id, err) ? "Listing removed." : "Not removed: " + err) << "\n";
    Log::info("Marketplace", "admin " + s.username + " moderated listing " + all[static_cast<std::size_t>(n - 1)].id);
}

void adminBackup(Platform& pf, const Session& s) {
    BackupService b;
    std::cout << "1. Create backup now\n2. List backups\n3. Restore a backup\n0. Back\n";
    int c = menuChoice();
    std::string err, name;
    if (c == 1) std::cout << (b.create(name, err) ? "Backup created: backups/" + name : "Backup failed: " + err) << "\n";
    else if (c == 2 || c == 3) {
        auto list = b.list();
        if (list.empty()) { std::cout << "No backups yet.\n"; return; }
        for (std::size_t i = 0; i < list.size(); ++i) std::cout << "  " << i + 1 << ". " << list[i] << "\n";
        if (c == 3) {
            int n = askInt("Restore which (0 = cancel): ", 0, static_cast<int>(list.size()));
            if (n == 0) return;
            std::cout << "A safety backup of the current data is taken first. Restart the application after restoring.\n";
            if (!confirm("Restore " + list[static_cast<std::size_t>(n - 1)] + "?")) return;
            if (b.restore(list[static_cast<std::size_t>(n - 1)], err)) {
                pf.load();
                std::cout << "Restored. Please log out and restart the application so all modules reload.\n";
                Log::info("Backup", "restore by " + s.username);
            } else std::cout << "Restore failed: " << err << "\n";
        }
    }
}

} // namespace

// ====================================================================== public
std::string reminderBanner(Platform& pf, const Session& s, bool notify) {
    const Date today = Date::today();
    const auto late = pf.reminders.overdue(s.userId, today);
    const auto due = pf.reminders.due(s.userId, today, 1);
    if (late.empty() && due.empty()) return "";
    std::ostringstream o;
    o << "Reminders: " << due.size() << " farming task(s) due today";
    if (!late.empty()) o << ", " << late.size() << " overdue";
    o << " - open Smart Agriculture Platform > Farming Reminders.\n";
    for (std::size_t i = 0; i < due.size() && i < 3; ++i) o << "  * " << due[i].title << "\n";
    if (notify && Notifier::enabled()) {
        std::string body = std::to_string(due.size()) + " task(s) today";
        if (!due.empty()) body += ": " + due.front().title;
        Notifier::desktop("Smart Crop - farming reminders", body);
    }
    return o.str();
}

void platformUserMenu(Platform& pf, const Session& s) {
    while (true) {
        header("SMART AGRICULTURE PLATFORM", "স্মার্ট কৃষি প্ল্যাটফর্ম");
        std::cout << " 1. Farming Calendar            (কৃষি ক্যালেন্ডার)\n"
                     " 2. Fertilizer Recommendations  (সার সুপারিশ)\n"
                     " 3. Smart Irrigation            (সেচ সহায়ক)\n"
                     " 4. Market Prices               (বাজার দর)\n"
                     " 5. Agricultural Marketplace    (কেনা-বেচা)\n"
                     " 6. Crop Encyclopedia           (ফসল বিশ্বকোষ)\n"
                     " 7. Family Sustainability Planner (পারিবারিক বাগান)\n"
                     " 8. Land-Based Crop Planning    (জমি পরিকল্পনা)\n"
                     " 9. Farming Reminders           (রিমাইন্ডার)\n"
                     " 0. Back to dashboard\n";
        if (!pf.warnings.empty()) std::cout << "\n! " << pf.warnings.size() << " data warning(s) - ask an administrator to check the platform status.\n";
        const int c = menuChoice();
        try {
            switch (c) {
                case 0: return;
                case 1: calendarMenu(pf, s); break;
                case 2: fertilizerMenu(pf, s); break;
                case 3: irrigationMenu(pf, s); break;
                case 4: pricesMenu(pf, s); break;
                case 5: marketplaceMenu(pf, s); break;
                case 6: encyclopediaMenu(pf, s); break;
                case 7: familyMenu(pf, s); break;
                case 8: landMenu(pf, s); break;
                case 9: remindersMenu(pf, s); break;
                default: std::cout << "Invalid choice.\n";
            }
        } catch (const std::runtime_error& e) {
            if (std::string(e.what()) == "Input stream closed.") throw;
            Log::error("platformUserMenu", e.what());
            std::cout << "\nSomething went wrong: " << e.what() << "\nThe error was logged. Your saved data is unchanged.\n";
        }
    }
}

void platformAdminMenu(Platform& pf, const Session& s) {
    while (true) {
        header("PLATFORM ADMINISTRATION");
        std::cout << "1. Market prices (add / import / export)\n2. Marketplace moderation\n3. Backup and restore\n"
                     "4. Platform data status\n5. Use the platform modules\n0. Back\n";
        const int c = menuChoice();
        try {
            if (c == 0) return;
            if (c == 1) priceAdmin(pf, s);
            else if (c == 2) { adminMarketplace(pf, s); pause(); }
            else if (c == 3) { adminBackup(pf, s); pause(); }
            else if (c == 4) {
                std::cout << "\nCrop profiles: " << pf.kb.profiles().size() << "\nFertilizer products: " << pf.kb.products().size()
                          << "\nCrops without detailed profile: " << pf.kb.cropsWithoutProfile().size()
                          << "\nPrice records: " << pf.prices.all().size() << "\nListings: " << pf.market.allListings().size()
                          << "\nOrders: " << pf.market.allOrders().size() << "\n";
                std::map<Quality, int> q;
                for (const auto& p : pf.kb.profiles()) q[p.quality]++;
                for (const auto& [k, v] : q) std::cout << "  profiles " << qualityBadge(k) << ": " << v << "\n";
                std::cout << "Warnings:\n";
                if (pf.warnings.empty()) std::cout << "  none\n";
                for (const auto& w : pf.warnings) std::cout << "  ! " << w << "\n";
                pause();
            } else if (c == 5) platformUserMenu(pf, s);
            else std::cout << "Invalid choice.\n";
        } catch (const std::runtime_error& e) {
            if (std::string(e.what()) == "Input stream closed.") throw;
            Log::error("platformAdminMenu", e.what());
            std::cout << "\nSomething went wrong: " << e.what() << "\n";
        }
    }
}

} // namespace scrs

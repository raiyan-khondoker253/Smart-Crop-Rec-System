#include "PlatformAIContext.h"

#include <sstream>

namespace scrs {

namespace {
bool mentions(const std::string& q, const CropProfile& p) {
    const std::string lq = text::lower(q);
    auto has = [&](const std::string& s) { return !s.empty() && lq.find(text::lower(s)) != std::string::npos; };
    if (has(p.dbName) || has(p.nameEn) || q.find(p.nameBn) != std::string::npos) return true;
    // "Rice (Boro)" -> "boro"
    const auto open = p.nameEn.find('(');
    if (open != std::string::npos) {
        std::string inner = p.nameEn.substr(open + 1, p.nameEn.find(')') - open - 1);
        if (inner.rfind("T. ", 0) == 0) inner = inner.substr(3);
        if (has(inner)) return true;
    }
    return false;
}

bool asks(const std::string& q, std::initializer_list<const char*> words) {
    const std::string lq = text::lower(q);
    for (const char* w : words) if (lq.find(w) != std::string::npos || q.find(w) != std::string::npos) return true;
    return false;
}
} // namespace

std::string PlatformAIContext::build(const std::string& userId, const std::string& question) const {
    std::ostringstream o;
    const Date today = Date::today();
    o << "TODAY: " << today.iso() << " | Bangladesh season: " << seasonForDate(today) << "\n";

    // Seasonal activities this month (helps "what should I grow this season?").
    FarmingCalendar cal(kb_);
    o << "THIS MONTH (" << monthName(today.month) << ") - general calendar "
      << qualityBadge(Quality::CompiledReference) << ":\n";
    int n = 0;
    for (const auto& a : cal.activitiesForMonth(today.month)) {
        if (++n > 25) break;
        o << "- " << a.crop->nameEn << " (" << a.crop->nameBn << "): " << a.activity << "\n";
    }

    // Crop profiles mentioned in the question.
    int profiles = 0;
    for (const auto& p : kb_.profiles()) {
        if (!mentions(question, p) || ++profiles > 3) continue;
        o << "\nCROP PROFILE " << qualityBadge(p.quality) << ": " << p.nameEn << " / " << p.nameBn << "\n";
        o << "Seasons: ";
        for (const auto& s : p.seasons) o << s << " ";
        const Window w = p.anchorWindow();
        o << "| " << (p.anchor.empty() ? "planting" : p.anchor) << " window: " << w.start.day << " "
          << monthName(w.start.month) << " - " << w.end.day << " " << monthName(w.end.month)
          << " | duration " << p.durationDays.first << "-" << p.durationDays.second << " days\n";
        o << "Irrigation: " << p.irrigation << "\n";
        o << "Harvest: " << p.harvest << " | Reference yield " << p.yieldTHa.first << "-" << p.yieldTHa.second
          << " t/ha " << qualityBadge(Quality::CompiledReference) << "\n";
        if (const FertilizerGuide* g = kb_.guideFor(p)) {
            o << "Fertilizer " << qualityBadge(g->quality) << " (" << g->unit << "): ";
            for (const auto& d : g->doses) o << d.product << " " << d.minPerHa << "-" << d.maxPerHa << "; ";
            for (const auto& c : g->conflictingValues) o << "[conflicting] " << c << "; ";
            o << "Source: " << g->source << "\n";
        } else {
            o << "Fertilizer: " << qualityBadge(Quality::Unavailable)
              << " no verified dose offline - refer user to DAE online fertilizer recommendation.\n";
        }
        o << "Pests/diseases: ";
        for (const auto& d : p.pests) o << d << ", ";
        o << "\n";
    }

    if (!userId.empty()) {
        auto plans = reminders_.plans(userId);
        if (!plans.empty()) {
            o << "\nUSER'S ACTIVE CROP PLANS:\n";
            for (const auto& p : plans)
                o << "- " << p.cropName << " planted " << p.anchorDate.iso() << " ("
                  << daysBetween(p.anchorDate, today) << " days ago), " << p.areaValue << " " << p.areaUnit << "\n";
            auto due = reminders_.due(userId, today, 14);
            auto late = reminders_.overdue(userId, today);
            o << "Reminders next 14 days " << qualityBadge(Quality::Estimate) << ":\n";
            int k = 0;
            for (const auto& r : late) if (++k <= 5) o << "- OVERDUE " << r.date.iso() << ": " << r.title << "\n";
            for (const auto& r : due) if (++k <= 15) o << "- " << r.date.iso() << ": " << r.title << "\n";
        }
    }

    if (asks(question, {"market", "buy", "sell", "price", "দাম", "কিনতে", "বিক্রি", "marketplace", "available"})) {
        o << "\nMARKETPLACE ACTIVE LISTINGS (seller contact withheld):\n";
        int k = 0;
        for (const auto& l : market_.browse("", "", "", std::nullopt)) {
            if (++k > 15) break;
            o << "- " << l.title << " [" << l.category << "] BDT " << text::fmtMoney(l.priceBdt) << "/" << l.unit
              << ", qty " << l.quantity << ", " << l.district << "\n";
        }
        if (k == 0) o << "- none\n";
        o << "MARKET PRICE DATABASE:\n";
        k = 0;
        for (const auto& crop : prices_.crops()) {
            for (const auto& r : prices_.latestPerMarket(crop)) {
                if (++k > 15) break;
                o << "- " << r.crop << " @ " << r.market << ": BDT " << r.priceMin << "-" << r.priceMax << "/" << r.unit
                  << " (" << r.priceType << ", " << r.date.iso() << ", "
                  << MarketPriceService::freshnessLabel(MarketPriceService::freshness(r, today))
                  << ", source: " << r.source << ")\n";
            }
        }
        if (k == 0) o << "- no prices imported; do not guess prices\n";
    }

    if (asks(question, {"rooftop", "garden", "family", "balcony", "ছাদ", "বাগান", "পরিবার"}))
        o << "\nTOOL: 'Family Sustainability Planner' (platform menu 7) calculates crops, containers and "
             "estimated production for a family size and space.\n";
    if (asks(question, {"acre", "bigha", "decimal", "hectare", "land", "জমি", "বিঘা", "শতক"}))
        o << "\nTOOL: 'Land-Based Crop Planning' (platform menu 8) converts units (1 acre = 100 decimal; "
             "standard bigha = 33 decimal, regional sizes vary) and allocates land to crops.\n";

    std::string s = o.str();
    if (s.size() > 9000) s = s.substr(0, 9000) + "\n[context truncated]\n";
    return s;
}

} // namespace scrs

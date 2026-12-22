#include "Advisors.h"

#include <algorithm>
#include <cstdlib>
#include <set>

namespace scrs {

// ====================================================================== calendar
bool FarmingCalendar::windowContains(const Window& w, int month, int day) {
    const int key = month * 100 + day;
    const int s = w.start.month * 100 + w.start.day;
    const int e = w.end.month * 100 + w.end.day;
    return (s <= e) ? (key >= s && key <= e) : (key >= s || key <= e);
}

bool FarmingCalendar::windowTouchesMonth(const Window& w, int month) {
    for (int d = 1; d <= 31; ++d)
        if (isValidDate(2023, month, d) && windowContains(w, month, d)) return true;
    return false;
}

namespace {
// Concrete start/end dates of a yearless window, beginning in 'year'.
std::pair<Date, Date> concrete(const Window& w, int year) {
    Date s{year, w.start.month, w.start.day};
    Date e{year, w.end.month, w.end.day};
    if (e < s) e.year += 1;
    return {s, e};
}
} // namespace

std::vector<int> FarmingCalendar::harvestMonths(const CropProfile& p) {
    auto [s, e] = concrete(p.anchorWindow(), 2023);
    const Date first = s.addDays(p.durationDays.first);
    const Date last = e.addDays(p.durationDays.second);
    std::set<int> months;
    if (daysBetween(first, last) >= 365) {
        for (int m = 1; m <= 12; ++m) months.insert(m);
    } else {
        for (Date d = first; !(last < d); d = d.addDays(1)) months.insert(d.month);
    }
    return {months.begin(), months.end()};
}

std::vector<MonthActivity> FarmingCalendar::activitiesForMonth(int month) const {
    std::vector<MonthActivity> out;
    for (const auto& p : kb_.profiles()) {
        if (windowTouchesMonth(p.sowingWindow, month))
            out.push_back({&p, p.transplantWindow ? "Seedbed sowing" : "Sowing / planting"});
        if (p.transplantWindow && windowTouchesMonth(*p.transplantWindow, month))
            out.push_back({&p, "Transplanting"});
        auto hm = harvestMonths(p);
        // Perennials (harvestable all year) are not listed as monthly harvest activity.
        if (hm.size() < 12 && std::find(hm.begin(), hm.end(), month) != hm.end())
            out.push_back({&p, "Harvest (expected)"});
    }
    return out;
}

Date FarmingCalendar::suggestedAnchorDate(const CropProfile& p, const Date& from) {
    const Window w = p.anchorWindow();
    if (windowContains(w, from.month, from.day)) return from;
    Date candidate{from.year, w.start.month, w.start.day};
    if (candidate < from) candidate.year += 1;
    return candidate;
}

const GrowthStage* FarmingCalendar::stageAt(const CropProfile& p, int day) {
    for (const auto& s : p.stages)
        if (day >= s.startDay && day < s.endDay) return &s;
    if (!p.stages.empty() && day >= p.stages.back().endDay) return &p.stages.back();
    return nullptr;
}

std::vector<DatedEvent> FarmingCalendar::schedule(const CropProfile& p, const Date& anchor) {
    std::vector<DatedEvent> events;
    bool hasHarvest = false;
    for (const auto& t : p.tasks) {
        events.push_back({anchor.addDays(t.day), t.day, t.type, t.title, true});
        if (t.type == "harvest") hasHarvest = true;
    }
    for (const auto& s : p.stages) {
        if (s.startDay == 0) continue;
        events.push_back({anchor.addDays(s.startDay), s.startDay, "stage",
                          "Growth stage begins: " + s.name + (s.nameBn.empty() ? "" : " (" + s.nameBn + ")"), true});
    }
    for (const auto& c : p.criticalIrrigation) {
        bool covered = false;
        for (const auto& t : p.tasks)
            if (t.type == "irrigation" && std::abs(t.day - c.day) <= 3) covered = true;
        if (!covered)
            events.push_back({anchor.addDays(c.day), c.day, "irrigation", "Critical water stage: " + c.label, true});
    }
    if (!hasHarvest) {
        events.push_back({anchor.addDays(p.durationDays.first), p.durationDays.first, "harvest",
                          "Expected harvest window opens", true});
    }
    std::stable_sort(events.begin(), events.end(),
                     [](const DatedEvent& a, const DatedEvent& b) { return a.dayOffset < b.dayOffset; });
    return events;
}

// ====================================================================== fertilizer
PhAssessment FertilizerAdvisor::assessPh(double ph, const Crop* crop) {
    PhAssessment a;
    if (ph < 4.5) a.category = "Extremely to very strongly acidic";
    else if (ph < 5.5) a.category = "Strongly acidic";
    else if (ph < 6.5) a.category = "Slightly acidic";
    else if (ph <= 7.5) a.category = "Neutral";
    else if (ph <= 8.5) a.category = "Slightly alkaline";
    else a.category = "Strongly alkaline";

    if (crop) {
        a.withinCropRange = ph >= crop->minPH && ph <= crop->maxPH;
        const std::string range = text::fmtNumber(crop->minPH, 1) + "-" + text::fmtNumber(crop->maxPH, 1);
        if (ph < crop->minPH)
            a.advice = "More acidic than this crop's preferred pH (" + range + "). Liming can help, but the lime "
                       "dose depends on a laboratory soil test - ask your Upazila Agriculture Office or SRDI soil lab. "
                       "Phosphorus availability is usually lower in acidic soil.";
        else if (ph > crop->maxPH)
            a.advice = "More alkaline than this crop's preferred pH (" + range + "). Add well-decomposed organic "
                       "matter and get a soil test before using any amendment. Zinc and boron deficiency is more likely.";
        else
            a.advice = "Within this crop's preferred pH range (" + range + ").";
    } else {
        a.advice = "Crop pH range not available in the database.";
    }
    return a;
}

FertilizerAdvice FertilizerAdvisor::advise(const CropProfile& crop, double areaM2, std::optional<double> soilPh,
                                           const std::string& soilType) const {
    FertilizerAdvice adv;
    adv.crop = &crop;
    adv.areaHa = areaM2 / 10000.0;

    if (soilPh) adv.ph = assessPh(*soilPh, kb_.cropRecord(crop));

    if (!soilType.empty()) {
        bool match = false;
        for (const auto& s : crop.soilTypes) if (text::equalsCI(s, soilType)) match = true;
        if (!match && !crop.soilTypes.empty())
            adv.warnings.push_back("Soil type '" + soilType + "' is not among the typical soils listed for " +
                                   crop.nameEn + ". Nutrient needs may differ - a soil test is strongly advised.");
    }

    const FertilizerGuide* g = kb_.guideFor(crop);
    if (!g) {
        adv.quality = Quality::Unavailable;
        adv.note = "No verified fertilizer dose for this crop is stored offline. The app will not guess one. "
                   "Use the DAE online fertilizer recommendation service (dae.gov.bd), the BARC Fertilizer "
                   "Recommendation Guide, or a soil-test report - then enter the nutrient values in the "
                   "'Soil-test based conversion' option.";
        return adv;
    }
    adv.quality = g->quality;
    adv.schedule = g->schedule;
    adv.source = g->source;
    adv.sourceUrl = g->sourceUrl;
    adv.note = g->note;
    adv.conflictingValues = g->conflictingValues;
    if (g->quality == Quality::Conflicting) return adv;  // never show one number as fact

    for (const auto& d : g->doses)
        adv.lines.push_back({d.product, d.minPerHa * adv.areaHa, d.maxPerHa * adv.areaHa, d.minPerHa, d.maxPerHa});
    adv.warnings.push_back("Doses are general recommendations; a soil test can reduce or increase them. "
                           "Never exceed the stated range.");
    return adv;
}

std::vector<FertilizerLine> FertilizerAdvisor::nutrientsToProducts(const NutrientTarget& target, double areaM2,
                                                                   std::vector<std::string>& notes) const {
    static const std::map<std::string, std::pair<std::string, std::string>> carrier = {
        {"N", {"Urea", "N"}}, {"P", {"TSP", "P"}}, {"K", {"MoP", "K"}},
        {"S", {"Gypsum", "S"}}, {"Zn", {"Zinc sulphate", "Zn"}}, {"B", {"Boric acid", "B"}}};
    std::vector<FertilizerLine> out;
    const double ha = areaM2 / 10000.0;
    for (const auto& [nutrient, kg] : target.kgPerHa) {
        if (kg <= 0) continue;
        auto it = carrier.find(nutrient);
        if (it == carrier.end()) { notes.push_back("Unknown nutrient '" + nutrient + "' ignored."); continue; }
        const FertilizerProduct* prod = kb_.product(it->second.first);
        if (!prod || !prod->nutrientPercent.count(it->second.second)) {
            notes.push_back("No grade data for " + it->second.first + "; cannot convert " + nutrient + ".");
            continue;
        }
        const double pct = prod->nutrientPercent.at(it->second.second);
        const double perHa = kg / (pct / 100.0);
        out.push_back({prod->name + " (for " + nutrient + ")", perHa * ha, perHa * ha, perHa, perHa});
    }
    notes.push_back("Conversion assumes standard grades (Urea 46% N, TSP 20% P, MoP 50% K, Gypsum 18% S, "
                    "zinc sulphate heptahydrate 21% Zn, boric acid 17% B). Check the grade printed on your bag.");
    if (target.kgPerHa.count("P") && target.kgPerHa.count("S"))
        notes.push_back("TSP contains little sulphur here, so S is supplied by gypsum separately.");
    return out;
}

// ====================================================================== irrigation
std::string IrrigationAdvisor::actionName(IrrigationAction a) {
    switch (a) {
        case IrrigationAction::IrrigateNow: return "IRRIGATE NOW";
        case IrrigationAction::IrrigateSoon: return "IRRIGATE WITHIN 2-3 DAYS";
        case IrrigationAction::NotNeeded: return "NO IRRIGATION NEEDED NOW";
        case IrrigationAction::CheckField: return "CHECK FIELD MOISTURE";
        case IrrigationAction::DrainOrStop: return "STOP IRRIGATION / DRAIN";
    }
    return "?";
}

IrrigationAdvice IrrigationAdvisor::advise(const CropProfile& crop, const IrrigationInput& in) const {
    IrrigationAdvice a;
    const int day = in.daysAfterAnchor;
    if (const GrowthStage* s = FarmingCalendar::stageAt(crop, day)) a.stage = s->name;

    for (const auto& c : crop.criticalIrrigation) {
        if (c.day >= day - 3) { a.nextCritical = c; a.daysToNextCritical = c.day - day; break; }
    }
    const bool criticalNow = a.nextCritical && a.daysToNextCritical <= 3;
    const bool criticalSoon = a.nextCritical && a.daysToNextCritical > 3 && a.daysToNextCritical <= 7;
    const bool isRice = crop.waterDemand == "very_high" || text::equalsCI(crop.dbName, "Rice");

    // Stop-irrigation tasks (e.g. potato haulm killing, rice drainage before harvest).
    for (const auto& t : crop.tasks) {
        if (t.type == "irrigation" && (text::containsCI(t.title, "stop") || text::containsCI(t.title, "drain")) && day >= t.day) {
            a.action = IrrigationAction::DrainOrStop;
            a.reasons.push_back("Crop is at day " + std::to_string(day) + "; schedule says: " + t.title + ".");
        }
    }

    if (a.action != IrrigationAction::DrainOrStop) {
        if (isRice) {
            a.action = IrrigationAction::CheckField;
            a.reasons.push_back("Rice: keep 2-5 cm standing water, or use AWD - re-flood when water in the "
                                "perforated pipe drops about 15 cm below the soil surface.");
            if (criticalNow) {
                a.action = IrrigationAction::IrrigateNow;
                a.reasons.push_back("Critical stage (" + a.nextCritical->label + "): do not let the field dry. "
                                    "Suspend AWD drying around flowering.");
            }
            if (in.measuredMoisturePercent)
                a.reasons.push_back("Note: soil-moisture % is not a reliable guide for flooded rice; check water depth instead.");
        } else if (in.measuredMoisturePercent) {
            a.basis = Quality::Measured;
            const double m = *in.measuredMoisturePercent;
            const Crop* rec = kb_.cropRecord(crop);
            if (!rec) {
                a.action = IrrigationAction::CheckField;
                a.reasons.push_back("No moisture range for this crop in the database.");
            } else if (m < rec->minMoisture) {
                a.action = IrrigationAction::IrrigateNow;
                a.warnings.push_back("UNDER-WATERING: measured moisture " + text::fmtNumber(m, 0) +
                                     "% is below the crop's range (" + text::fmtNumber(rec->minMoisture, 0) + "-" +
                                     text::fmtNumber(rec->maxMoisture, 0) + "%).");
            } else if (m > rec->maxMoisture) {
                a.action = IrrigationAction::NotNeeded;
                a.warnings.push_back("OVER-WATERING: measured moisture " + text::fmtNumber(m, 0) +
                                     "% is above the crop's range. Improve drainage; root rot risk.");
            } else {
                const double lowerThird = rec->minMoisture + (rec->maxMoisture - rec->minMoisture) / 3.0;
                a.action = (criticalNow && m < lowerThird) ? IrrigationAction::IrrigateSoon : IrrigationAction::NotNeeded;
                a.reasons.push_back("Measured moisture is within the crop's range.");
            }
        } else if (!in.rainfallLast7DaysMm) {
            a.action = criticalNow ? IrrigationAction::IrrigateSoon : IrrigationAction::CheckField;
            a.reasons.push_back("No moisture reading or rainfall entered. Feel test: squeeze soil from 5-10 cm "
                                "depth - if it crumbles and will not hold shape, irrigate.");
        } else {
            const double rain = *in.rainfallLast7DaysMm;
            if (rain >= 75.0) {
                a.action = IrrigationAction::NotNeeded;
                a.warnings.push_back("Heavy rain in the last 7 days (" + text::fmtNumber(rain, 0) +
                                     " mm): risk of waterlogging. Open drainage channels; do not irrigate.");
            } else if (rain >= 25.0) {
                a.action = IrrigationAction::NotNeeded;
                a.reasons.push_back("Recent rain (" + text::fmtNumber(rain, 0) + " mm in 7 days) has probably "
                                    "re-wetted the root zone. Re-check in a few days.");
            } else if (criticalNow) {
                a.action = IrrigationAction::IrrigateNow;
            } else if (criticalSoon || (in.maxTemperatureC && *in.maxTemperatureC >= 32.0 && crop.waterDemand != "low")) {
                a.action = IrrigationAction::IrrigateSoon;
                if (in.maxTemperatureC && *in.maxTemperatureC >= 32.0)
                    a.reasons.push_back("High temperature (" + text::fmtNumber(*in.maxTemperatureC, 0) +
                                        " C) increases water loss.");
            } else {
                a.action = IrrigationAction::CheckField;
                a.reasons.push_back("Little rain recently; check soil moisture by the feel test before irrigating.");
            }
        }
    }

    if (criticalNow) a.reasons.push_back("Critical water stage now: " + a.nextCritical->label + ".");
    else if (a.nextCritical && a.daysToNextCritical > 0)
        a.reasons.push_back("Next critical stage in about " + std::to_string(a.daysToNextCritical) +
                            " days (" + a.nextCritical->label + ").");

    const std::string soil = text::lower(in.soilType);
    if (soil.find("sand") != std::string::npos)
        a.reasons.push_back("Sandy soil drains quickly: give lighter, more frequent irrigation.");
    else if (soil.find("clay") != std::string::npos && !isRice)
        a.reasons.push_back("Clay soil holds water: avoid frequent heavy irrigation and check drainage.");

    if (a.basis == Quality::Estimate)
        a.warnings.push_back("ESTIMATE: based on crop stage and rule-of-thumb rainfall thresholds in this app, "
                             "not on a soil-moisture measurement.");

    a.actionText = actionName(a.action);
    a.conservationTips = {
        "Irrigate early morning or evening to reduce evaporation.",
        isRice ? "Use AWD (Alternate Wetting and Drying) - it can save irrigation water without yield loss."
               : "Use furrow or basin irrigation instead of flooding the whole field.",
        "Mulch (rice straw, dry leaves) to keep soil moist longer.",
        "Repair leaking channels; lined or pipe channels reduce losses.",
        "Harvest rain water in ponds/drums for supplementary irrigation."};
    return a;
}

} // namespace scrs

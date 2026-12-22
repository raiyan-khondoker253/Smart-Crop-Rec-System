#include "Planners.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace scrs {

// ====================================================================== family
bool FamilyPlanner::validSpace(const std::string& s) {
    return s == "rooftop" || s == "backyard" || s == "small_garden" || s == "balcony" || s == "custom";
}

namespace {
bool fitsSpace(const HomeGardenInfo& g, const std::string& space) {
    if (space == "custom") return true;
    return std::find(g.spaceTypes.begin(), g.spaceTypes.end(), space) != g.spaceTypes.end();
}

std::string waterNoteFor(const std::string& demand, bool container) {
    std::string base;
    if (demand == "low") base = "Light watering when the top 2-3 cm of soil is dry.";
    else if (demand == "medium") base = "Water regularly; keep soil evenly moist but never waterlogged.";
    else base = "High water demand; water frequently.";
    if (container) base += " Containers dry faster - in hot weather check daily (morning/evening).";
    return base;
}

int daysUntilWindow(const Window& w, const Date& from) {
    for (int i = 0; i < 366; ++i) {
        Date d = from.addDays(i);
        if (FarmingCalendar::windowContains(w, d.month, d.day)) return i;
    }
    return 999;
}
} // namespace

FamilyPlan FamilyPlanner::plan(const FamilyInput& in) const {
    FamilyPlan out;
    out.input = in;
    out.season = seasonForDate(in.startDate);
    out.plantableM2 = in.areaM2 * PLANTABLE_FRACTION;
    const bool container = in.spaceType == "rooftop" || in.spaceType == "balcony";
    out.notes.push_back("Plantable area assumed to be " + text::fmtNumber(PLANTABLE_FRACTION * 100, 0) +
                        "% of the space (" + text::fmtNumber(out.plantableM2, 1) + " m2); the rest is for paths and access.");

    // 1. Candidates that fit the space and can be planted within the next 45 days.
    struct Cand { const CropProfile* p; int wait; };
    std::vector<Cand> cands;
    for (const auto& p : kb_.profiles()) {
        if (!p.homeGarden || !fitsSpace(*p.homeGarden, in.spaceType)) continue;
        if (container && !p.homeGarden->containerFriendly) continue;
        int wait = daysUntilWindow(p.anchorWindow(), in.startDate);
        if (wait > 45) continue;
        // Large plants need enough room for at least two of them.
        if (p.homeGarden->spacingM2PerPlant * 2 > out.plantableM2) continue;
        cands.push_back({&p, wait});
    }
    // Prefer crops that can be planted now, then quick crops, then diverse categories.
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        if ((a.wait == 0) != (b.wait == 0)) return a.wait == 0;
        return a.p->durationDays.first < b.p->durationDays.first;
    });

    int maxCrops = std::clamp(static_cast<int>(out.plantableM2 / 2.5), 2, 8);
    if (in.spaceType == "balcony") maxCrops = std::min(maxCrops, 4);
    std::vector<const CropProfile*> chosen;
    std::set<std::string> usedCats;
    for (int pass = 0; pass < 2 && static_cast<int>(chosen.size()) < maxCrops; ++pass)
        for (const auto& c : cands) {
            if (static_cast<int>(chosen.size()) >= maxCrops) break;
            if (std::find(chosen.begin(), chosen.end(), c.p) != chosen.end()) continue;
            if (pass == 0 && usedCats.count(c.p->category)) continue;
            chosen.push_back(c.p);
            usedCats.insert(c.p->category);
        }

    if (chosen.empty()) {
        out.notes.push_back("No crop in the database fits this space and season within the next 45 days.");
    }

    // 2. Allocate area equally; large-spacing crops get at least two plants.
    double remaining = out.plantableM2;
    const double share = chosen.empty() ? 0 : out.plantableM2 / static_cast<double>(chosen.size());
    for (const CropProfile* p : chosen) {
        const HomeGardenInfo& g = *p->homeGarden;
        GardenCropPlan gp;
        gp.crop = p;
        gp.areaM2 = std::min(remaining, std::max(share, g.spacingM2PerPlant * 2));
        const double minimum = g.yieldKgPerPlant ? g.spacingM2PerPlant : 0.25;
        if (gp.areaM2 + 1e-9 < minimum) continue;  // not enough room left for this crop
        remaining -= gp.areaM2;
        const int wait = daysUntilWindow(p->anchorWindow(), in.startDate);
        gp.sowNow = wait == 0;
        gp.plantDate = in.startDate.addDays(wait);
        gp.harvestFrom = gp.plantDate.addDays(p->durationDays.first);
        gp.harvestTo = gp.plantDate.addDays(p->durationDays.second);

        if (g.yieldKgPerPlant) {
            gp.plants = std::max(1, static_cast<int>(std::floor(gp.areaM2 / g.spacingM2PerPlant)));
            // Closely spaced crops (onion, garlic...) share trays of ~50x50 cm instead
            // of one pot per plant.
            if (container)
                gp.containers = g.spacingM2PerPlant >= 0.1
                    ? gp.plants
                    : std::max(1, static_cast<int>(std::ceil(gp.areaM2 / 0.25)));
            gp.minKg = gp.plants * g.yieldKgPerPlant->first;
            gp.maxKg = gp.plants * g.yieldKgPerPlant->second;
            gp.seedNote = std::to_string(gp.plants) + " plants: sow 2-3 seeds per container/pit and keep the strongest" +
                          (p->anchor == "transplanting" ? ", or buy healthy seedlings." : ".");
        } else {
            gp.containers = container ? std::max(1, static_cast<int>(std::ceil(gp.areaM2 / 0.25))) : 0;  // 50x50 cm trays
            const int cycleLen = p->durationDays.second + 7;
            gp.cycles = std::max(1, in.horizonDays / std::max(1, cycleLen));
            gp.minKg = gp.areaM2 * g.yieldKgPerM2->first * gp.cycles;
            gp.maxKg = gp.areaM2 * g.yieldKgPerM2->second * gp.cycles;
            gp.seedNote = "Sow thinly in rows; follow the seed-packet rate. Re-sow every " +
                          std::to_string(cycleLen) + " days for continuous harvest (" + std::to_string(gp.cycles) + " cycles).";
        }
        gp.mediumNote = container
            ? "Containers of about " + text::fmtNumber(g.containerLitres, 0) + " L with drainage holes. General mix: "
              "1 part garden soil : 1 part well-rotted compost/cow dung : 1 part coco-peat or coarse sand."
            : "Loose, well-drained bed enriched with well-rotted compost.";
        gp.fertilizerNote = "Organic: mix compost/vermicompost at preparation and side-dress small amounts every "
                            "2-3 weeks. No chemical fertilizer doses are given for home gardens.";
        gp.waterNote = waterNoteFor(p->waterDemand, container);
        out.productionMinKg += gp.minKg;
        out.productionMaxKg += gp.maxKg;
        out.crops.push_back(gp);
    }

    // 3. Sustainability analysis.
    out.requirementKg = in.familySize * (in.gramsPerPersonPerDay / 1000.0) * in.horizonDays;
    if (out.requirementKg > 0) {
        out.coverageMinPct = 100.0 * out.productionMinKg / out.requirementKg;
        out.coverageMaxPct = 100.0 * out.productionMaxKg / out.requirementKg;
    }

    // 4. Costs only if the user supplied local prices.
    if (in.costPerContainer > 0 || in.costPerSeedPacket > 0 || in.costPerKgCompost > 0) {
        double cost = 0;
        for (const auto& c : out.crops) {
            cost += c.containers * in.costPerContainer;
            cost += in.costPerSeedPacket;  // one packet / seedling lot per crop
            if (c.containers > 0)
                cost += c.containers * (c.crop->homeGarden->containerLitres / 3.0) * 0.5 * in.costPerKgCompost;  // ~1/3 compost by volume, ~0.5 kg per L
            else
                cost += c.areaM2 * 3.0 * in.costPerKgCompost;  // ~3 kg compost per m2 bed (app assumption)
        }
        out.setupCostBdt = cost;
        out.notes.push_back("Setup cost uses your prices plus app assumptions (compost ~1/3 of container volume at "
                            "~0.5 kg/L; ~3 kg/m2 for beds). Maintenance costs depend on local prices.");
    }

    // 5. Year-round crops and seasonal rotation.
    for (const auto& p : kb_.profiles()) {
        if (!p.homeGarden || !fitsSpace(*p.homeGarden, in.spaceType)) continue;
        if (container && !p.homeGarden->containerFriendly) continue;
        if (p.seasons.size() >= 3 || p.durationDays.second >= 300) out.yearRoundCrops.push_back(p.nameEn);
    }
    for (const std::string season : {"Rabi", "Kharif-I", "Kharif-II"}) {
        std::vector<std::string> names;
        for (const auto& p : kb_.profiles())
            if (p.homeGarden && fitsSpace(*p.homeGarden, in.spaceType) && p.inSeason(season) &&
                (!container || p.homeGarden->containerFriendly))
                names.push_back(p.nameEn);
        out.rotation.push_back({season, names});
    }
    out.notes.push_back("Production figures are ESTIMATES from general per-plant/per-m2 values. A home garden "
                        "usually SUPPLEMENTS household vegetables; it rarely replaces market purchases fully.");
    if (container)
        out.notes.push_back("Rooftop: check that the roof can carry the weight of wet soil and is waterproofed; "
                            "avoid blocking drains.");
    return out;
}

// ====================================================================== land
int LandPlanner::score(const CropProfile& p, const LandInput& in, std::vector<std::string>& why) const {
    int s = 100;
    if (in.soilPh) {
        if (const Crop* c = kb_.cropRecord(p)) {
            if (*in.soilPh < c->minPH || *in.soilPh > c->maxPH) {
                s -= 30;
                why.push_back("soil pH outside preferred " + text::fmtNumber(c->minPH, 1) + "-" + text::fmtNumber(c->maxPH, 1));
            }
        }
    }
    bool soilOk = false;
    for (const auto& st : p.soilTypes) if (text::equalsCI(st, in.soilType)) soilOk = true;
    if (!soilOk) { s -= 15; why.push_back("soil type not among typical soils"); }

    const bool dry = in.season == "Rabi";
    if (in.irrigation == IrrigationAccess::None) {
        if (p.waterDemand == "very_high") return -1;  // not feasible
        if (p.waterDemand == "high" && dry) return -1;
        if (p.waterDemand == "medium" && dry) { s -= 20; why.push_back("dry-season crop that normally needs irrigation"); }
    } else if (in.irrigation == IrrigationAccess::Partial) {
        if (p.waterDemand == "very_high") { s -= 25; why.push_back("very high irrigation demand"); }
    }
    return s;
}

std::vector<std::pair<const CropProfile*, int>> LandPlanner::candidates(const LandInput& in,
                                                                         std::vector<std::string>* notes) const {
    std::vector<std::pair<const CropProfile*, int>> out;
    for (const auto& p : kb_.profiles()) {
        if (p.category == "Fruit") continue;                // perennial orchards are out of scope here
        if (p.homeGarden && p.homeGarden->yieldKgPerM2) continue;  // short leafy crops are garden crops
        if (!p.inSeason(in.season)) continue;
        std::vector<std::string> why;
        int s = score(p, in, why);
        if (s < 0) {
            if (notes) notes->push_back(p.nameEn + " excluded: needs irrigation that is not available.");
            continue;
        }
        out.push_back({&p, s});
    }
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.second > b.second; });
    return out;
}

bool LandPlanner::plan(const LandInput& in, LandPlan& out, std::string& error) const {
    out = LandPlan{};
    out.input = in;
    if (!(in.area > 0) || in.area > 100000) { error = "land area must be greater than 0"; return false; }
    if (in.settings.decimalsPerBigha < 1 || in.settings.decimalsPerBigha > 200) { error = "invalid bigha size"; return false; }
    if (in.soilPh && (*in.soilPh < 0 || *in.soilPh > 14)) { error = "soil pH must be 0-14"; return false; }
    if (in.numberOfCrops < 1 || in.numberOfCrops > 6) { error = "number of crops must be 1-6"; return false; }
    out.totalHa = convertArea(in.area, in.unit, AreaUnit::Hectare, in.settings);

    // Choose crops: user preferences first (validated), then best-ranked candidates.
    std::vector<std::string> notes;
    auto ranked = candidates(in, &notes);
    std::vector<std::pair<const CropProfile*, int>> chosen;
    std::set<std::string> used;
    for (const auto& id : in.preferredCropIds) {
        const CropProfile* p = kb_.findProfile(id);
        if (!p) { error = "unknown crop: " + id; return false; }
        if (!used.insert(p->id).second) continue;
        std::vector<std::string> why;
        int s = score(*p, in, why);
        if (!p->inSeason(in.season)) out.warnings.push_back(p->nameEn + " is not normally grown in " + in.season + ".");
        if (s < 0) { out.warnings.push_back(p->nameEn + " needs irrigation that is not available."); s = 0; }
        chosen.push_back({p, s});
    }
    for (const auto& c : ranked) {
        if (static_cast<int>(chosen.size()) >= in.numberOfCrops) break;
        if (used.insert(c.first->id).second) chosen.push_back(c);
    }
    if (chosen.empty()) { error = "no suitable crops found for this season, soil and irrigation"; return false; }
    if (static_cast<int>(chosen.size()) < in.numberOfCrops)
        out.warnings.push_back("Only " + std::to_string(chosen.size()) + " suitable crop(s) found.");
    out.warnings.insert(out.warnings.end(), notes.begin(), notes.end());

    // Shares
    std::vector<double> shares = in.sharesPercent;
    if (shares.empty()) shares.assign(chosen.size(), 100.0 / static_cast<double>(chosen.size()));
    if (shares.size() != chosen.size()) { error = "provide one share per crop"; return false; }
    double sum = 0;
    for (double s : shares) {
        if (!(s >= 0)) { error = "shares must be 0 or more"; return false; }
        sum += s;
    }
    if (sum > 100.0 + 1e-9) { error = "allocations add up to " + text::fmtNumber(sum, 1) + "% - more than your land"; return false; }
    if (sum < 99.999) out.warnings.push_back(text::fmtNumber(100.0 - sum, 1) + "% of the land is left unallocated.");

    FertilizerAdvisor fert(kb_);
    for (std::size_t i = 0; i < chosen.size(); ++i) {
        const CropProfile& p = *chosen[i].first;
        LandCropPlan c;
        c.crop = &p;
        c.suitability = chosen[i].second;
        score(p, in, c.suitabilityNotes);
        // floor to 1/10000 ha so the total can never exceed the land due to rounding
        c.areaHa = std::floor(out.totalHa * shares[i] / 100.0 * 10000.0) / 10000.0;
        c.areaInUnit = convertArea(c.areaHa, AreaUnit::Hectare, in.unit, in.settings);
        out.allocatedHa += c.areaHa;
        if (p.seedRateKgPerHa) c.seedKg = std::make_pair(p.seedRateKgPerHa->first * c.areaHa, p.seedRateKgPerHa->second * c.areaHa);
        c.fertilizer = fert.advise(p, c.areaHa * 10000.0, in.soilPh, in.soilType);
        c.irrigationSummary = "Water demand: " + p.waterDemand + ". " +
                              (p.criticalIrrigation.empty() ? std::string("No critical stages listed.")
                                                            : std::to_string(p.criticalIrrigation.size()) + " critical water stage(s).");
        c.productionMinKg = p.yieldTHa.first * 1000.0 * c.areaHa;
        c.productionMaxKg = p.yieldTHa.second * 1000.0 * c.areaHa;
        c.durationDays = p.durationDays;
        if (i < in.costPerHaBdt.size() && in.costPerHaBdt[i] > 0) c.costBdt = in.costPerHaBdt[i] * c.areaHa;
        if (i < in.pricePerKgBdt.size() && in.pricePerKgBdt[i] > 0) {
            c.pricePerKg = in.pricePerKgBdt[i];
            c.priceSource = "entered by you";
        } else if (prices_) {
            if (auto avg = prices_->latestAveragePerKg(p.dbName, 30)) {
                c.pricePerKg = *avg;
                c.priceSource = "average of wholesale/farm-gate prices in the price database (last 30 days)";
            }
        }
        if (c.pricePerKg) {
            c.valueBdt = std::make_pair(c.productionMinKg * *c.pricePerKg, c.productionMaxKg * *c.pricePerKg);
            if (c.costBdt) c.profitBdt = std::make_pair(c.valueBdt->first - *c.costBdt, c.valueBdt->second - *c.costBdt);
        }
        out.crops.push_back(c);
    }
    if (out.allocatedHa > out.totalHa + 1e-9) { error = "internal allocation error"; return false; }

    // Rotation suggestions for the other seasons.
    for (const std::string season : {"Rabi", "Kharif-I", "Kharif-II"}) {
        if (season == in.season) continue;
        LandInput other = in;
        other.season = season;
        std::vector<std::string> names;
        for (const auto& c : candidates(other)) {
            names.push_back(c.first->nameEn);
            if (names.size() >= 4) break;
        }
        out.rotation.push_back({season, names});
    }
    return true;
}

} // namespace scrs

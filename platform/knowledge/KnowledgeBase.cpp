#include "KnowledgeBase.h"

#include <algorithm>
#include <set>

namespace scrs {

namespace {

std::vector<std::string> strings(const json& j, const char* key) {
    std::vector<std::string> out;
    if (j.contains(key) && j[key].is_array())
        for (const auto& v : j[key]) if (v.is_string()) out.push_back(v.get<std::string>());
    return out;
}

std::string str(const json& j, const char* key) {
    return (j.contains(key) && j[key].is_string()) ? j[key].get<std::string>() : "";
}

std::optional<std::pair<double, double>> range(const json& j, const char* key) {
    if (!j.contains(key) || !j[key].is_array() || j[key].size() != 2) return std::nullopt;
    if (!j[key][0].is_number() || !j[key][1].is_number()) return std::nullopt;
    double a = j[key][0].get<double>(), b = j[key][1].get<double>();
    if (a < 0 || b < a) return std::nullopt;
    return std::make_pair(a, b);
}

std::optional<Window> window(const json& j, const char* key) {
    if (!j.contains(key) || !j[key].is_object()) return std::nullopt;
    const json& w = j[key];
    if (!w.contains("start") || !w.contains("end")) return std::nullopt;
    Window r;
    r.start = {w["start"][0].get<int>(), w["start"][1].get<int>()};
    r.end = {w["end"][0].get<int>(), w["end"][1].get<int>()};
    if (!isValidDate(2024, r.start.month, r.start.day) || !isValidDate(2024, r.end.month, r.end.day))
        return std::nullopt;
    return r;
}

CropProfile parseProfile(const json& j) {
    CropProfile p;
    p.id = str(j, "id");
    p.dbName = str(j, "crop_db_name");
    p.nameEn = str(j, "name_en");
    p.nameBn = str(j, "name_bn");
    p.category = str(j, "category");
    p.seasons = strings(j, "seasons");
    p.soilTypes = strings(j, "soil_types");
    p.pests = strings(j, "pests_diseases");
    p.sources = strings(j, "sources");
    p.temperature = str(j, "temperature");
    p.rainfall = str(j, "rainfall");
    p.waterDemand = str(j, "water_demand");
    p.waterRequirement = str(j, "water_requirement");
    p.seedSelection = str(j, "seed_selection");
    p.landPreparation = str(j, "land_preparation");
    p.sowingMethod = str(j, "sowing_method");
    p.seedRateKgPerHa = range(j, "seed_rate_kg_per_ha");
    p.anchor = str(j, "anchor");
    auto sw = window(j, "sowing_window");
    if (!sw) throw std::runtime_error("missing/invalid sowing_window");
    p.sowingWindow = *sw;
    p.transplantWindow = window(j, "transplant_window");
    auto dur = range(j, "duration_days");
    if (!dur) throw std::runtime_error("missing/invalid duration_days");
    p.durationDays = {static_cast<int>(dur->first), static_cast<int>(dur->second)};
    p.durationNote = str(j, "duration_note");
    p.irrigation = str(j, "irrigation");
    p.diseaseManagement = str(j, "disease_management");
    p.harvest = str(j, "harvest");
    p.storage = str(j, "storage");
    p.yieldNote = str(j, "yield_note");
    p.fertilizerGuideId = str(j, "fertilizer_guide");
    p.lastReviewed = str(j, "last_reviewed");
    p.quality = parseQuality(str(j, "quality"));
    if (auto y = range(j, "yield_t_ha")) p.yieldTHa = *y;

    if (j.contains("critical_irrigation"))
        for (const auto& c : j["critical_irrigation"]) p.criticalIrrigation.push_back({c.value("day", 0), c.value("label", "")});
    if (j.contains("growth_stages"))
        for (const auto& s : j["growth_stages"])
            p.stages.push_back({s.value("name", ""), s.value("name_bn", ""), s.value("start_day", 0), s.value("end_day", 0)});
    if (j.contains("tasks"))
        for (const auto& t : j["tasks"]) p.tasks.push_back({t.value("day", 0), t.value("type", ""), t.value("title", "")});

    if (j.contains("home_garden") && j["home_garden"].is_object()) {
        const json& g = j["home_garden"];
        HomeGardenInfo h;
        h.containerFriendly = g.value("container_friendly", false);
        h.spacingM2PerPlant = g.value("spacing_m2_per_plant", 0.0);
        h.containerLitres = g.value("container_litres", 0.0);
        h.yieldKgPerPlant = range(g, "yield_kg_per_plant");
        h.yieldKgPerM2 = range(g, "yield_kg_per_m2_per_cycle");
        h.spaceTypes = strings(g, "space_types");
        h.note = g.value("note", "");
        if (h.spacingM2PerPlant > 0 && (h.yieldKgPerPlant || h.yieldKgPerM2)) p.homeGarden = h;
    }
    if (p.id.empty() || p.nameEn.empty()) throw std::runtime_error("missing id/name_en");
    return p;
}

} // namespace

bool CropProfile::inSeason(const std::string& season) const {
    for (const auto& s : seasons) if (text::equalsCI(s, season)) return true;
    return false;
}

KnowledgeBase::KnowledgeBase(std::string dataDirectory) : dir_(std::move(dataDirectory)) {}

void KnowledgeBase::load() {
    profiles_.clear();
    guides_.clear();
    products_.clear();
    warnings_.clear();

    auto readArray = [&](const std::string& file) -> json {
        try {
            json doc = JsonStore::load(dir_ + "/" + file, json::array());
            if (!doc.is_array()) {
                warnings_.push_back(file + ": expected a JSON array");
                return json::array();
            }
            return doc;
        } catch (const std::exception& e) {
            warnings_.push_back(e.what());
            Log::error("KnowledgeBase", e.what());
            return json::array();
        }
    };

    std::set<std::string> seen;
    for (const auto& item : readArray("crop_profiles.json")) {
        try {
            CropProfile p = parseProfile(item);
            if (!seen.insert(p.id).second) {
                warnings_.push_back("Duplicate crop profile id skipped: " + p.id);
                continue;
            }
            profiles_.push_back(std::move(p));
        } catch (const std::exception& e) {
            warnings_.push_back(std::string("Invalid crop profile skipped: ") + e.what());
        }
    }

    for (const auto& g : readArray("fertilizer_guides.json")) {
        FertilizerGuide f;
        f.id = str(g, "id");
        f.profileId = str(g, "profile_id");
        f.crop = str(g, "crop");
        f.unit = str(g, "unit");
        f.source = str(g, "source");
        f.sourceUrl = str(g, "source_url");
        f.note = str(g, "note");
        f.quality = parseQuality(str(g, "quality"));
        f.conflictingValues = strings(g, "conflicting_values");
        if (g.contains("products") && g["products"].is_object()) {
            for (auto it = g["products"].begin(); it != g["products"].end(); ++it) {
                auto r = range(g["products"], it.key().c_str());
                if (r) f.doses.push_back({it.key(), r->first, r->second});
            }
        }
        if (g.contains("schedule"))
            for (const auto& s : g["schedule"]) f.schedule.push_back({s.value("timing", ""), strings(s, "products"), s.value("share", "")});
        if (f.id.empty()) { warnings_.push_back("Fertilizer guide without id skipped"); continue; }
        // A guide marked conflicting must never expose a dose table.
        if (f.quality == Quality::Conflicting) f.doses.clear();
        guides_.push_back(std::move(f));
    }

    for (const auto& p : readArray("fertilizer_products.json")) {
        FertilizerProduct fp;
        fp.name = str(p, "name");
        fp.nameBn = str(p, "name_bn");
        fp.purpose = str(p, "purpose");
        fp.source = str(p, "source");
        fp.quality = parseQuality(str(p, "quality"));
        if (p.contains("nutrients") && p["nutrients"].is_object())
            for (auto it = p["nutrients"].begin(); it != p["nutrients"].end(); ++it)
                if (it.value().is_number()) fp.nutrientPercent[it.key()] = it.value().get<double>();
        if (!fp.name.empty()) products_.push_back(std::move(fp));
    }
}

const CropProfile* KnowledgeBase::findProfile(const std::string& query) const {
    const std::string q = text::trim(query);
    if (q.empty()) return nullptr;
    for (const auto& p : profiles_)
        if (text::equalsCI(p.id, q) || text::equalsCI(p.nameEn, q) || p.nameBn == q) return &p;
    // Fall back to the original database name (e.g. "Rice" -> first rice profile).
    for (const auto& p : profiles_)
        if (text::equalsCI(p.dbName, q)) return &p;
    return nullptr;
}

std::vector<const CropProfile*> KnowledgeBase::search(const std::string& keyword) const {
    std::vector<const CropProfile*> out;
    const std::string k = text::trim(keyword);
    for (const auto& p : profiles_)
        if (k.empty() || text::containsCI(p.nameEn, k) || p.nameBn.find(k) != std::string::npos ||
            text::containsCI(p.dbName, k) || text::containsCI(p.id, k))
            out.push_back(&p);
    return out;
}

std::vector<const CropProfile*> KnowledgeBase::filter(const std::string& category, const std::string& season,
                                                      const std::string& soil) const {
    std::vector<const CropProfile*> out;
    for (const auto& p : profiles_) {
        if (!category.empty() && !text::equalsCI(p.category, category)) continue;
        if (!season.empty() && !p.inSeason(season)) continue;
        if (!soil.empty()) {
            bool ok = false;
            for (const auto& s : p.soilTypes) if (text::equalsCI(s, soil)) ok = true;
            if (!ok) continue;
        }
        out.push_back(&p);
    }
    return out;
}

std::vector<std::string> KnowledgeBase::categories() const {
    std::vector<std::string> out;
    for (const auto& p : profiles_)
        if (std::find(out.begin(), out.end(), p.category) == out.end()) out.push_back(p.category);
    return out;
}

const FertilizerGuide* KnowledgeBase::guideFor(const CropProfile& p) const {
    for (const auto& g : guides_)
        if ((!p.fertilizerGuideId.empty() && g.id == p.fertilizerGuideId) || g.profileId == p.id) return &g;
    return nullptr;
}

const FertilizerProduct* KnowledgeBase::product(const std::string& name) const {
    for (const auto& p : products_) if (text::equalsCI(p.name, name)) return &p;
    return nullptr;
}

const Crop* KnowledgeBase::cropRecord(const CropProfile& p) const {
    if (!crops_) return nullptr;
    for (const auto& c : *crops_) if (text::equalsCI(c.name, p.dbName)) return &c;
    return nullptr;
}

std::vector<Crop> KnowledgeBase::cropsWithoutProfile() const {
    std::vector<Crop> out;
    if (!crops_) return out;
    for (const auto& c : *crops_) {
        bool has = false;
        for (const auto& p : profiles_) if (text::equalsCI(p.dbName, c.name)) has = true;
        if (!has) out.push_back(c);
    }
    return out;
}

} // namespace scrs

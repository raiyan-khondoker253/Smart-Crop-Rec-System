// Loads the Bangladesh crop knowledge base (crop profiles, fertilizer guides,
// fertilizer products) and links it to the existing crops.dat records.
#ifndef SCRS_KNOWLEDGE_BASE_H
#define SCRS_KNOWLEDGE_BASE_H

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../Crop.h"
#include "../core/Core.h"

namespace scrs {

struct MonthDay { int month = 1; int day = 1; };
struct Window { MonthDay start; MonthDay end; };

struct GrowthStage { std::string name, nameBn; int startDay = 0, endDay = 0; };
struct ScheduleTask { int day = 0; std::string type, title; };
struct CriticalPoint { int day = 0; std::string label; };

struct HomeGardenInfo {
    bool containerFriendly = false;
    double spacingM2PerPlant = 0;
    double containerLitres = 0;
    std::optional<std::pair<double, double>> yieldKgPerPlant;
    std::optional<std::pair<double, double>> yieldKgPerM2;
    std::vector<std::string> spaceTypes;  // rooftop, balcony, backyard, small_garden
    std::string note;
};

struct CropProfile {
    std::string id, dbName, nameEn, nameBn, category;
    std::vector<std::string> seasons, soilTypes, pests, sources;
    std::string temperature, rainfall, waterDemand, waterRequirement;
    std::string seedSelection, landPreparation, sowingMethod;
    std::optional<std::pair<double, double>> seedRateKgPerHa;
    std::string anchor;  // sowing | transplanting | planting
    Window sowingWindow;
    std::optional<Window> transplantWindow;
    std::pair<int, int> durationDays{0, 0};
    std::string durationNote, irrigation, diseaseManagement, harvest, storage;
    std::vector<CriticalPoint> criticalIrrigation;
    std::vector<GrowthStage> stages;
    std::vector<ScheduleTask> tasks;
    std::pair<double, double> yieldTHa{0, 0};
    std::string yieldNote, fertilizerGuideId, lastReviewed;
    std::optional<HomeGardenInfo> homeGarden;
    Quality quality = Quality::CompiledReference;

    // Window during which the anchor event (planting/transplanting) happens.
    Window anchorWindow() const { return transplantWindow ? *transplantWindow : sowingWindow; }
    bool inSeason(const std::string& season) const;
};

struct FertilizerDose { std::string product; double minPerHa = 0, maxPerHa = 0; };
struct FertilizerStep { std::string timing; std::vector<std::string> products; std::string share; };

struct FertilizerGuide {
    std::string id, profileId, crop, unit, source, sourceUrl, note;
    Quality quality = Quality::Unavailable;
    std::vector<FertilizerDose> doses;
    std::vector<FertilizerStep> schedule;
    std::vector<std::string> conflictingValues;
};

struct FertilizerProduct {
    std::string name, nameBn, purpose, source;
    std::map<std::string, double> nutrientPercent;
    Quality quality = Quality::Unavailable;
};

class KnowledgeBase {
public:
    explicit KnowledgeBase(std::string dataDirectory = "data/agriculture");

    void load();                                   // never throws; problems go to warnings()
    void attachCropDatabase(const std::vector<Crop>* crops) { crops_ = crops; }

    const std::vector<CropProfile>& profiles() const { return profiles_; }
    const std::vector<FertilizerProduct>& products() const { return products_; }
    const std::vector<std::string>& warnings() const { return warnings_; }

    const CropProfile* findProfile(const std::string& query) const;    // id / English / Bengali / db name
    std::vector<const CropProfile*> search(const std::string& keyword) const;
    std::vector<const CropProfile*> filter(const std::string& category, const std::string& season,
                                           const std::string& soil) const;
    std::vector<std::string> categories() const;

    const FertilizerGuide* guideFor(const CropProfile& p) const;
    const FertilizerProduct* product(const std::string& name) const;

    // Link a profile to the original crops.dat record (pH/temperature/moisture ranges).
    const Crop* cropRecord(const CropProfile& p) const;
    // crops.dat records that have no detailed profile yet.
    std::vector<Crop> cropsWithoutProfile() const;

private:
    std::string dir_;
    const std::vector<Crop>* crops_ = nullptr;
    std::vector<CropProfile> profiles_;
    std::vector<FertilizerGuide> guides_;
    std::vector<FertilizerProduct> products_;
    std::vector<std::string> warnings_;
};

} // namespace scrs

#endif

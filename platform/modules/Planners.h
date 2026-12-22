// Phase 9-10: Family Sustainability Planner and Smart Land-Based Crop Planning.
#ifndef SCRS_PLANNERS_H
#define SCRS_PLANNERS_H

#include <optional>
#include <string>
#include <vector>

#include "Advisors.h"
#include "Market.h"

namespace scrs {

// ====================================================================== family
struct FamilyInput {
    int familySize = 4;
    std::string spaceType = "rooftop";   // rooftop | backyard | small_garden | balcony | custom
    double areaM2 = 20;
    Date startDate = Date::today();
    int horizonDays = 120;               // one growing season
    double gramsPerPersonPerDay = 400;   // WHO: at least 400 g fruit + vegetables per person per day
    // Optional local costs (BDT). Zero = unknown.
    double costPerContainer = 0, costPerSeedPacket = 0, costPerKgCompost = 0;
};

struct GardenCropPlan {
    const CropProfile* crop = nullptr;
    double areaM2 = 0;
    int plants = 0;          // plants (or 0 for area-based leafy crops)
    int containers = 0;      // for rooftop/balcony
    int cycles = 1;          // successive sowings within the horizon
    double minKg = 0, maxKg = 0;
    Date plantDate, harvestFrom, harvestTo;
    bool sowNow = false;
    std::string seedNote, waterNote, mediumNote, fertilizerNote;
};

struct FamilyPlan {
    FamilyInput input;
    double plantableM2 = 0;
    std::string season;
    std::vector<GardenCropPlan> crops;
    double requirementKg = 0, productionMinKg = 0, productionMaxKg = 0;
    double coverageMinPct = 0, coverageMaxPct = 0;
    std::optional<double> setupCostBdt;
    std::vector<std::string> yearRoundCrops;
    std::vector<std::pair<std::string, std::vector<std::string>>> rotation;  // season -> crops
    std::vector<std::string> notes;
};

class FamilyPlanner {
public:
    static constexpr double PLANTABLE_FRACTION = 0.7;  // 30% kept for paths/access (app assumption)
    explicit FamilyPlanner(const KnowledgeBase& kb) : kb_(kb) {}
    FamilyPlan plan(const FamilyInput& in) const;
    static bool validSpace(const std::string& s);

private:
    const KnowledgeBase& kb_;
};

// ====================================================================== land
enum class IrrigationAccess { Full, Partial, None };

struct LandInput {
    double area = 1;
    AreaUnit unit = AreaUnit::Acre;
    AreaSettings settings;
    std::string soilType = "Loam";
    std::optional<double> soilPh;
    IrrigationAccess irrigation = IrrigationAccess::Full;
    std::string district;
    std::string season = "Rabi";
    int numberOfCrops = 3;
    std::vector<std::string> preferredCropIds;     // optional: user picks crops
    std::vector<double> sharesPercent;             // optional: custom allocation, sum <= 100
    std::vector<double> costPerHaBdt;              // optional, per crop (0 = unknown)
    std::vector<double> pricePerKgBdt;             // optional, per crop (0 = use market data)
};

struct LandCropPlan {
    const CropProfile* crop = nullptr;
    int suitability = 0;
    std::vector<std::string> suitabilityNotes;
    double areaHa = 0, areaInUnit = 0;
    std::optional<std::pair<double, double>> seedKg;
    FertilizerAdvice fertilizer;
    std::string irrigationSummary;
    double productionMinKg = 0, productionMaxKg = 0;
    std::pair<int, int> durationDays{0, 0};
    std::optional<double> costBdt;
    std::optional<double> pricePerKg;
    std::string priceSource;
    std::optional<std::pair<double, double>> valueBdt, profitBdt;
};

struct LandPlan {
    LandInput input;
    double totalHa = 0, allocatedHa = 0;
    std::vector<LandCropPlan> crops;
    std::vector<std::string> warnings;
    std::vector<std::pair<std::string, std::vector<std::string>>> rotation;
};

class LandPlanner {
public:
    LandPlanner(const KnowledgeBase& kb, const MarketPriceService* prices) : kb_(kb), prices_(prices) {}
    // Ranked candidates for the land (season, soil, pH, irrigation).
    std::vector<std::pair<const CropProfile*, int>> candidates(const LandInput& in,
                                                               std::vector<std::string>* notes = nullptr) const;
    bool plan(const LandInput& in, LandPlan& out, std::string& error) const;

private:
    const KnowledgeBase& kb_;
    const MarketPriceService* prices_;
    int score(const CropProfile& p, const LandInput& in, std::vector<std::string>& why) const;
};

} // namespace scrs

#endif

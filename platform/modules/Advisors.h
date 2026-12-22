// Phase 3-5: Smart Farming Calendar, Fertilizer Recommendation, Smart Irrigation.
// Pure logic - no console I/O - so every function is unit-testable.
#ifndef SCRS_ADVISORS_H
#define SCRS_ADVISORS_H

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "../knowledge/KnowledgeBase.h"

namespace scrs {

// ------------------------------------------------------------ calendar
struct MonthActivity {
    const CropProfile* crop = nullptr;
    std::string activity;  // "Seedbed / sowing", "Transplanting / planting", "Harvest"
};

struct DatedEvent {
    Date date;
    int dayOffset = 0;      // days after the anchor (planting/transplanting) date
    std::string type;       // seed_prep, sowing, fertilizer, irrigation, monitoring, harvest, stage
    std::string title;
    bool estimated = true;  // derived from a general schedule, not field data
};

class FarmingCalendar {
public:
    explicit FarmingCalendar(const KnowledgeBase& kb) : kb_(kb) {}

    static bool windowContains(const Window& w, int month, int day);
    static bool windowTouchesMonth(const Window& w, int month);
    // Months (1-12) in which harvest can occur given the anchor window and duration.
    static std::vector<int> harvestMonths(const CropProfile& p);

    std::vector<MonthActivity> activitiesForMonth(int month) const;
    // Next anchor date on/after 'from' (start of the anchor window).
    static Date suggestedAnchorDate(const CropProfile& p, const Date& from);
    // Full dated schedule from the actual planting/transplanting date.
    static std::vector<DatedEvent> schedule(const CropProfile& p, const Date& anchorDate);
    static const GrowthStage* stageAt(const CropProfile& p, int dayAfterAnchor);

private:
    const KnowledgeBase& kb_;
};

// ------------------------------------------------------------ fertilizer
struct FertilizerLine {
    std::string product;
    double minKg = 0, maxKg = 0;          // scaled to the user's area
    double minPerHa = 0, maxPerHa = 0;
};

struct PhAssessment {
    std::string category;                  // e.g. "Strongly acidic"
    std::optional<bool> withinCropRange;   // unknown if crop range missing
    std::string advice;
};

struct FertilizerAdvice {
    const CropProfile* crop = nullptr;
    Quality quality = Quality::Unavailable;
    double areaHa = 0;
    std::vector<FertilizerLine> lines;
    std::vector<FertilizerStep> schedule;
    std::vector<std::string> conflictingValues;
    std::string source, sourceUrl, note;
    std::optional<PhAssessment> ph;
    std::vector<std::string> warnings;
};

// Soil-test nutrient recommendation (kg/ha of nutrient) supplied by the user
// from an SRDI/DAE soil test report.
struct NutrientTarget { std::map<std::string, double> kgPerHa; };  // keys: N P K S Zn B

class FertilizerAdvisor {
public:
    explicit FertilizerAdvisor(const KnowledgeBase& kb) : kb_(kb) {}

    FertilizerAdvice advise(const CropProfile& crop, double areaM2, std::optional<double> soilPh,
                            const std::string& soilType) const;
    static PhAssessment assessPh(double ph, const Crop* range);
    // Converts nutrient kg/ha into product kg for the area using product grades.
    std::vector<FertilizerLine> nutrientsToProducts(const NutrientTarget& target, double areaM2,
                                                    std::vector<std::string>& notes) const;

private:
    const KnowledgeBase& kb_;
};

// ------------------------------------------------------------ irrigation
struct IrrigationInput {
    int daysAfterAnchor = 0;
    std::string soilType;
    std::optional<double> measuredMoisturePercent;  // from a moisture meter
    std::optional<double> rainfallLast7DaysMm;
    std::optional<double> maxTemperatureC;
};

enum class IrrigationAction { IrrigateNow, IrrigateSoon, NotNeeded, CheckField, DrainOrStop };

struct IrrigationAdvice {
    IrrigationAction action = IrrigationAction::CheckField;
    std::string actionText;
    std::string stage;
    Quality basis = Quality::Estimate;     // Measured when a moisture reading was used
    std::vector<std::string> reasons, warnings, conservationTips;
    std::optional<CriticalPoint> nextCritical;
    int daysToNextCritical = -1;
};

class IrrigationAdvisor {
public:
    explicit IrrigationAdvisor(const KnowledgeBase& kb) : kb_(kb) {}
    IrrigationAdvice advise(const CropProfile& crop, const IrrigationInput& in) const;
    static std::string actionName(IrrigationAction a);

private:
    const KnowledgeBase& kb_;
};

} // namespace scrs

#endif

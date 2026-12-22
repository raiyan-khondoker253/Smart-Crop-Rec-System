
#include "RecommendationEngine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace std;

namespace {

// Normalize soil names so "Sandy Loam" and "sandyloam"
// are treated as the same soil type.
string normalizeSoilType(const string& value) {
    string normalized;

    for (unsigned char ch : value) {
        if (!isspace(ch)) {
            normalized += static_cast<char>(
                tolower(ch)
            );
        }
    }

    return normalized;
}

// Check whether a value is finite and within a range.
bool inRange(
    double value,
    double minimum,
    double maximum
) {
    return isfinite(value) &&
           isfinite(minimum) &&
           isfinite(maximum) &&
           minimum <= maximum &&
           value >= minimum &&
           value <= maximum;
}

// Each of the five conditions contributes 20 points.
const double SOIL_WEIGHT = 20.0;
const double NUMERIC_WEIGHT = 20.0;

// Calculate the score based on distance from the midpoint.
//
// Midpoint       = 100%
// Minimum/Maximum = 0%
// Outside range   = 0%
double scoreRange(
    const string& label,
    const string& unit,
    double value,
    double minimum,
    double maximum,
    vector<string>& issues
) {
    if (!isfinite(value) ||
        !isfinite(minimum) ||
        !isfinite(maximum) ||
        minimum > maximum) {

        issues.push_back(
            label + " has an invalid crop range."
        );

        return 0.0;
    }

    // Calculate the midpoint automatically.
    const double midpoint =
        (minimum + maximum) / 2.0;

    // Handle a range where minimum and maximum are equal.
    if (minimum == maximum) {
        if (value == midpoint) {
            return NUMERIC_WEIGHT;
        }

        issues.push_back(
            label + " does not match the required value."
        );

        return 0.0;
    }

    // Farmer's input must be inside the crop's range.
    if (value < minimum || value > maximum) {
        ostringstream message;

        message << fixed << setprecision(2)
                << label << " (" << value << unit
                << ") is outside the crop range ("
                << minimum << "-" << maximum
                << unit << ").";

        issues.push_back(message.str());

        return 0.0;
    }

    // Calculate the maximum distance from midpoint.
    const double halfRange =
        (maximum - minimum) / 2.0;

    // Calculate how far the farmer's input is from midpoint.
    const double distance =
        abs(value - midpoint);

    // Convert closeness into a score between 0 and 1.
    const double accuracy =
        1.0 - (distance / halfRange);

    return NUMERIC_WEIGHT *
           max(0.0, min(1.0, accuracy));
}

} // namespace


// Validate farmer input.
bool RecommendationEngine::isValidInput(
    const SoilData& data
) const {
    return !normalizeSoilType(data.soilType).empty() &&
           inRange(data.ph, 0, 14) &&
           inRange(data.temperature, -50, 70) &&
           inRange(data.rainfall, 0, 10000) &&
           inRange(data.moisture, 0, 100);
}


// Check whether all five conditions are inside crop ranges.
bool RecommendationEngine::isSuitable(
    const Crop& crop,
    const SoilData& data
) const {
    if (!isValidInput(data)) {
        return false;
    }

    return normalizeSoilType(crop.soilType) ==
               normalizeSoilType(data.soilType) &&

           inRange(
               data.ph,
               crop.minPH,
               crop.maxPH
           ) &&

           inRange(
               data.temperature,
               crop.minTemperature,
               crop.maxTemperature
           ) &&

           inRange(
               data.rainfall,
               crop.minRainfall,
               crop.maxRainfall
           ) &&

           inRange(
               data.moisture,
               crop.minMoisture,
               crop.maxMoisture
           );
}


// Return only crops that match all five conditions.
vector<Crop> RecommendationEngine::recommend(
    const vector<Crop>& crops,
    const SoilData& data
) const {
    if (!isValidInput(data)) {
        throw invalid_argument(
            "Invalid soil or environmental data."
        );
    }

    vector<Crop> recommendations;

    for (const Crop& crop : crops) {
        if (isSuitable(crop, data)) {
            recommendations.push_back(crop);
        }
    }

    sort(
        recommendations.begin(),
        recommendations.end(),
        [](const Crop& a, const Crop& b) {
            if (a.name == b.name) {
                return a.id < b.id;
            }

            return a.name < b.name;
        }
    );

    return recommendations;
}


// Evaluate one crop using midpoint-based scoring.
Recommendation RecommendationEngine::evaluate(
    const Crop& crop,
    const SoilData& data
) const {
    Recommendation result;
    result.crop = crop;

    if (!isValidInput(data)) {
        throw invalid_argument(
            "Invalid soil or environmental data."
        );
    }

    double score = 0.0;

    // 1. Soil type: 20%
    if (normalizeSoilType(crop.soilType) ==
        normalizeSoilType(data.soilType)) {

        score += SOIL_WEIGHT;

    } else {
        result.issues.push_back(
            "Soil type '" + data.soilType +
            "' does not match preferred soil '" +
            crop.soilType + "'."
        );
    }

    // 2. pH: 20%
    score += scoreRange(
        "pH",
        "",
        data.ph,
        crop.minPH,
        crop.maxPH,
        result.issues
    );

    // 3. Temperature: 20%
    score += scoreRange(
        "Temperature",
        " C",
        data.temperature,
        crop.minTemperature,
        crop.maxTemperature,
        result.issues
    );

    // 4. Rainfall: 20%
    score += scoreRange(
        "Rainfall",
        " mm",
        data.rainfall,
        crop.minRainfall,
        crop.maxRainfall,
        result.issues
    );

    // 5. Moisture: 20%
    score += scoreRange(
        "Moisture",
        " %",
        data.moisture,
        crop.minMoisture,
        crop.maxMoisture,
        result.issues
    );

    result.score = max(0.0, min(100.0, score));

    return result;
}


// Rank crops from highest score to lowest score.
vector<Recommendation> RecommendationEngine::rank(
    const vector<Crop>& crops,
    const SoilData& data,
    size_t topN,
    double minScore
) const {
    if (!isValidInput(data)) {
        throw invalid_argument(
            "Invalid soil or environmental data."
        );
    }

    vector<Recommendation> results;

    for (const Crop& crop : crops) {
        Recommendation item = evaluate(crop, data);

        if (item.score >= minScore) {
            results.push_back(std::move(item));
        }
    }

    sort(
        results.begin(),
        results.end(),
        [](const Recommendation& a,
           const Recommendation& b) {

            if (a.score != b.score) {
                return a.score > b.score;
            }

            if (a.crop.name != b.crop.name) {
                return a.crop.name < b.crop.name;
            }

            return a.crop.id < b.crop.id;
        }
    );

    if (results.size() > topN) {
        results.resize(topN);
    }

    return results;
}

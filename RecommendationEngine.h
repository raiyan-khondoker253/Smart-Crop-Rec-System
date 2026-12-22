
#ifndef RECOMMENDATIONENGINE_H
#define RECOMMENDATIONENGINE_H

#include <cstddef>
#include <string>
#include <vector>
#include "Crop.h"

struct SoilData {
    std::string soilType;
    double ph = 7.0;
    double temperature = 25.0;
    double rainfall = 100.0;
    double moisture = 50.0;
};

// One ranked result: how well a crop fits the entered data.
struct Recommendation {
    Crop crop;
    double score = 0;                  // 0 - 100
    std::vector<std::string> issues;   // what is outside the ideal range
};

class RecommendationEngine {
public:
    bool isValidInput(const SoilData& data) const;

    bool isSuitable(
        const Crop& crop,
        const SoilData& data
    ) const;

    std::vector<Crop> recommend(
        const std::vector<Crop>& crops,
        const SoilData& data
    ) const;

    // Score one crop from 0 to 100 and explain any mismatch.
    Recommendation evaluate(
        const Crop& crop,
        const SoilData& data
    ) const;

    // Best matches first. Crops below minScore are dropped
    // and at most topN results are returned.
    std::vector<Recommendation> rank(
        const std::vector<Crop>& crops,
        const SoilData& data,
        std::size_t topN = 5,
        double minScore = 50.0
    ) const;
};

#endif

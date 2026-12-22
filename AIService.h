
#ifndef AI_SERVICE_H
#define AI_SERVICE_H

#include <functional>
#include <string>
#include <vector>
#include "RecommendationEngine.h"

class AIService {
public:
    static void startChat(
        const SoilData& farmerData,
        const std::vector<Crop>& allCrops,
        const std::vector<Recommendation>& ranked
    );

    // Extended platform: platformContextProvider(question) returns
    // Smart Agriculture Platform data relevant to the user's question.
    static void startChat(
        const SoilData& farmerData,
        const std::vector<Crop>& allCrops,
        const std::vector<Recommendation>& ranked,
        const std::function<std::string(const std::string&)>& platformContextProvider
    );
};

#endif

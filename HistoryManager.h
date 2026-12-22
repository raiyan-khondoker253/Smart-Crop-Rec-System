#ifndef HISTORYMANAGER_H
#define HISTORYMANAGER_H

#include <ctime>
#include <string>
#include <vector>
#include "RecommendationEngine.h"

struct HistoryResult {
    std::string cropName;
    double score = 0;
};

struct HistoryEntry {
    std::string userId;
    std::time_t timestamp = 0;
    SoilData input;
    std::vector<HistoryResult> results;
};

class HistoryManager {
private:
    std::vector<HistoryEntry> entries;
    std::string filePath;

    void load();
    void save() const;

public:
    explicit HistoryManager(
        const std::string& path = "history.dat"
    );

    // Saves one search. Keeps only the newest 20 per user.
    void addEntry(
        const std::string& userId,
        const SoilData& input,
        const std::vector<Recommendation>& results
    );

    // Newest first.
    std::vector<HistoryEntry> getForUser(
        const std::string& userId
    ) const;

    // Returns how many records were removed.
    std::size_t clearForUser(const std::string& userId);
};

#endif

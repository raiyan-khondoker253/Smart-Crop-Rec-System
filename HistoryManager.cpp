#include "HistoryManager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

using namespace std;

namespace {

const string FILE_HEADER = "SCRS_HISTORY_V1";
const size_t MAX_PER_USER = 20;
const size_t MAX_RESULTS = 20;

bool validEntry(const HistoryEntry& entry) {
    return !entry.userId.empty() &&
           entry.userId.size() <= 64 &&
           entry.userId.find_first_of(" \n\t") ==
               string::npos &&
           entry.input.soilType.size() <= 100 &&
           isfinite(entry.input.ph) &&
           isfinite(entry.input.temperature) &&
           isfinite(entry.input.rainfall) &&
           isfinite(entry.input.moisture) &&
           entry.results.size() <= MAX_RESULTS;
}

} // namespace

HistoryManager::HistoryManager(const string& path)
    : filePath(path) {
    load();
}

void HistoryManager::load() {
    ifstream file(filePath);

    if (!file) {
        entries.clear();
        return;
    }

    string header;
    getline(file, header);

    if (header != FILE_HEADER) {
        throw runtime_error(
            "Invalid history file format."
        );
    }

    vector<HistoryEntry> loaded;
    string line;

    while (getline(file, line)) {
        if (line.empty()) {
            continue;
        }

        istringstream input(line);
        HistoryEntry entry;
        long long time = 0;
        size_t count = 0;

        if (!(input >> entry.userId
                    >> time
                    >> quoted(entry.input.soilType)
                    >> entry.input.ph
                    >> entry.input.temperature
                    >> entry.input.rainfall
                    >> entry.input.moisture
                    >> count) ||
            count > MAX_RESULTS) {
            throw runtime_error(
                "Invalid history record."
            );
        }

        entry.timestamp = static_cast<time_t>(time);

        for (size_t i = 0; i < count; ++i) {
            HistoryResult result;

            if (!(input >> quoted(result.cropName)
                        >> result.score)) {
                throw runtime_error(
                    "Invalid history record."
                );
            }

            entry.results.push_back(result);
        }

        if (!validEntry(entry)) {
            throw runtime_error(
                "Invalid history values."
            );
        }

        loaded.push_back(std::move(entry));
    }

    if (file.bad()) {
        throw runtime_error(
            "Error reading history file."
        );
    }

    entries = std::move(loaded);
}

void HistoryManager::save() const {
    const string tempPath = filePath + ".tmp";

    ofstream file(tempPath, ios::trunc);

    if (!file) {
        throw runtime_error(
            "Unable to save history file."
        );
    }

    file << FILE_HEADER << '\n';
    file << setprecision(17);

    for (const HistoryEntry& entry : entries) {
        file << entry.userId << ' '
             << static_cast<long long>(entry.timestamp)
             << ' '
             << quoted(entry.input.soilType) << ' '
             << entry.input.ph << ' '
             << entry.input.temperature << ' '
             << entry.input.rainfall << ' '
             << entry.input.moisture << ' '
             << entry.results.size();

        for (const HistoryResult& result : entry.results) {
            file << ' ' << quoted(result.cropName)
                 << ' ' << result.score;
        }

        file << '\n';
    }

    file.flush();

    if (!file) {
        throw runtime_error(
            "Failed to write history file."
        );
    }

    file.close();

    if (std::rename(
            tempPath.c_str(),
            filePath.c_str()
        ) != 0) {
        throw runtime_error(
            "Failed to replace history file."
        );
    }
}

void HistoryManager::addEntry(
    const string& userId,
    const SoilData& input,
    const vector<Recommendation>& results
) {
    HistoryEntry entry;
    entry.userId = userId;
    entry.timestamp = time(nullptr);
    entry.input = input;

    if (entry.input.soilType.size() > 100) {
        entry.input.soilType.resize(100);
    }

    for (const Recommendation& item : results) {
        if (entry.results.size() >= MAX_RESULTS) {
            break;
        }

        entry.results.push_back(
            {item.crop.name, item.score}
        );
    }

    if (!validEntry(entry)) {
        throw invalid_argument("Invalid history entry.");
    }

    vector<HistoryEntry> previous = entries;
    entries.push_back(std::move(entry));

    // Drop the oldest records of this user if over the limit.
    size_t count = 0;

    for (const HistoryEntry& e : entries) {
        if (e.userId == userId) {
            ++count;
        }
    }

    for (auto it = entries.begin();
         count > MAX_PER_USER && it != entries.end();) {
        if (it->userId == userId) {
            it = entries.erase(it);
            --count;
        } else {
            ++it;
        }
    }

    try {
        save();
    } catch (...) {
        entries = std::move(previous);
        throw;
    }
}

vector<HistoryEntry> HistoryManager::getForUser(
    const string& userId
) const {
    vector<HistoryEntry> result;

    for (auto it = entries.rbegin();
         it != entries.rend(); ++it) {
        if (it->userId == userId) {
            result.push_back(*it);
        }
    }

    return result;
}

size_t HistoryManager::clearForUser(
    const string& userId
) {
    vector<HistoryEntry> previous = entries;

    const size_t before = entries.size();

    entries.erase(
        remove_if(
            entries.begin(),
            entries.end(),
            [&](const HistoryEntry& e) {
                return e.userId == userId;
            }
        ),
        entries.end()
    );

    const size_t removed = before - entries.size();

    if (removed > 0) {
        try {
            save();
        } catch (...) {
            entries = std::move(previous);
            throw;
        }
    }

    return removed;
}

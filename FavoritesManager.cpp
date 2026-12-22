#include "FavoritesManager.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;

namespace {

const string FILE_HEADER = "SCRS_FAVORITES_V1";
const size_t MAX_PER_USER = 100;

} // namespace

FavoritesManager::FavoritesManager(const string& path)
    : filePath(path) {
    load();
}

void FavoritesManager::load() {
    ifstream file(filePath);

    if (!file) {
        items.clear();
        return;
    }

    string header;
    getline(file, header);

    if (header != FILE_HEADER) {
        throw runtime_error(
            "Invalid favorites file format."
        );
    }

    vector<pair<string, int>> loaded;
    string line;

    while (getline(file, line)) {
        if (line.empty()) {
            continue;
        }

        istringstream input(line);
        string userId;
        int cropId = 0;

        if (!(input >> userId >> cropId) ||
            userId.size() > 64 || cropId <= 0) {
            throw runtime_error(
                "Invalid favorites record."
            );
        }

        pair<string, int> item(userId, cropId);

        if (find(loaded.begin(), loaded.end(), item) ==
            loaded.end()) {
            loaded.push_back(item);
        }
    }

    if (file.bad()) {
        throw runtime_error(
            "Error reading favorites file."
        );
    }

    items = std::move(loaded);
}

void FavoritesManager::save() const {
    const string tempPath = filePath + ".tmp";

    ofstream file(tempPath, ios::trunc);

    if (!file) {
        throw runtime_error(
            "Unable to save favorites file."
        );
    }

    file << FILE_HEADER << '\n';

    for (const auto& item : items) {
        file << item.first << ' ' << item.second << '\n';
    }

    file.flush();

    if (!file) {
        throw runtime_error(
            "Failed to write favorites file."
        );
    }

    file.close();

    if (std::rename(
            tempPath.c_str(),
            filePath.c_str()
        ) != 0) {
        throw runtime_error(
            "Failed to replace favorites file."
        );
    }
}

bool FavoritesManager::isFavorite(
    const string& userId,
    int cropId
) const {
    return find(
               items.begin(),
               items.end(),
               make_pair(userId, cropId)
           ) != items.end();
}

bool FavoritesManager::add(
    const string& userId,
    int cropId
) {
    if (userId.empty() || userId.size() > 64 ||
        userId.find_first_of(" \n\t") != string::npos ||
        cropId <= 0 ||
        isFavorite(userId, cropId)) {
        return false;
    }

    if (getForUser(userId).size() >= MAX_PER_USER) {
        return false;
    }

    items.emplace_back(userId, cropId);

    try {
        save();
    } catch (...) {
        items.pop_back();
        throw;
    }

    return true;
}

bool FavoritesManager::remove(
    const string& userId,
    int cropId
) {
    auto it = find(
        items.begin(),
        items.end(),
        make_pair(userId, cropId)
    );

    if (it == items.end()) {
        return false;
    }

    vector<pair<string, int>> previous = items;
    items.erase(it);

    try {
        save();
    } catch (...) {
        items = std::move(previous);
        throw;
    }

    return true;
}

vector<int> FavoritesManager::getForUser(
    const string& userId
) const {
    vector<int> result;

    for (const auto& item : items) {
        if (item.first == userId) {
            result.push_back(item.second);
        }
    }

    return result;
}

void FavoritesManager::removeCrop(int cropId) {
    vector<pair<string, int>> previous = items;

    items.erase(
        remove_if(
            items.begin(),
            items.end(),
            [&](const pair<string, int>& item) {
                return item.second == cropId;
            }
        ),
        items.end()
    );

    if (items.size() != previous.size()) {
        try {
            save();
        } catch (...) {
            items = std::move(previous);
            throw;
        }
    }
}

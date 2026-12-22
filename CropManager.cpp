

#include "CropManager.h"

#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace std;

namespace {

const string FILE_HEADER_V1 = "SCRS_CROPS_V1";
const string FILE_HEADER = "SCRS_CROPS_V2";

string toLower(const string& value) {
    string result = value;

    for (char& ch : result) {
        ch = static_cast<char>(
            tolower(static_cast<unsigned char>(ch))
        );
    }

    return result;
}

bool validRange(
    double minimum,
    double maximum,
    double lowerLimit,
    double upperLimit
) {
    return isfinite(minimum) &&
           isfinite(maximum) &&
           minimum >= lowerLimit &&
           maximum <= upperLimit &&
           minimum <= maximum;
}

} // namespace

CropManager::CropManager(const string& path)
    : filePath(path) {
    loadCrops();
}

bool CropManager::isValidCrop(
    const Crop& crop
) const {
    if (crop.id <= 0 ||
        crop.name.empty() ||
        crop.name.size() > 100 ||
        crop.soilType.empty() ||
        crop.soilType.size() > 100) {
        return false;
    }

    if (crop.name.find('\n') != string::npos ||
        crop.soilType.find('\n') != string::npos ||
        crop.season.find('\n') != string::npos ||
        crop.fertilizer.find('\n') != string::npos) {
        return false;
    }

    if (crop.season.size() > 100 ||
        crop.fertilizer.size() > 200 ||
        crop.growthDays < 0 ||
        crop.growthDays > 1000) {
        return false;
    }

    return validRange(crop.minPH, crop.maxPH, 0, 14) &&
           validRange(
               crop.minTemperature,
               crop.maxTemperature,
               -50, 70
           ) &&
           validRange(
               crop.minRainfall,
               crop.maxRainfall,
               0, 10000
           ) &&
           validRange(
               crop.minMoisture,
               crop.maxMoisture,
               0, 100
           );
}

void CropManager::loadCrops() {
    ifstream file(filePath);

    if (!file) {
        ifstream probe(filePath);
        if (!probe) {
            crops.clear();
            return;
        }

        throw runtime_error(
            "Unable to open crop database."
        );
    }

    string header;
    getline(file, header);

    const bool isV2 = (header == FILE_HEADER);

    if (!isV2 && header != FILE_HEADER_V1) {
        throw runtime_error(
            "Invalid crop database format."
        );
    }

    vector<Crop> loadedCrops;
    string line;

    while (getline(file, line)) {
        if (line.empty()) {
            continue;
        }

        istringstream input(line);
        Crop crop;

        if (!(input >> crop.id
                    >> quoted(crop.name)
                    >> quoted(crop.soilType)
                    >> crop.minPH
                    >> crop.maxPH
                    >> crop.minTemperature
                    >> crop.maxTemperature
                    >> crop.minRainfall
                    >> crop.maxRainfall
                    >> crop.minMoisture
                    >> crop.maxMoisture)) {
            throw runtime_error(
                "Invalid crop record."
            );
        }

        // Version 2 records carry three extra fields.
        if (isV2 &&
            !(input >> quoted(crop.season)
                    >> quoted(crop.fertilizer)
                    >> crop.growthDays)) {
            throw runtime_error(
                "Invalid crop record."
            );
        }

        if (!isValidCrop(crop)) {
            throw runtime_error(
                "Invalid crop values."
            );
        }

        for (const Crop& existing : loadedCrops) {
            if (existing.id == crop.id) {
                throw runtime_error(
                    "Duplicate crop ID."
                );
            }
        }

        loadedCrops.push_back(crop);
    }

    if (file.bad()) {
        throw runtime_error(
            "Error reading crop database."
        );
    }

    crops = std::move(loadedCrops);
}

void CropManager::saveCrops() const {
    const string tempPath = filePath + ".tmp";

    ofstream file(tempPath, ios::trunc);

    if (!file) {
        throw runtime_error(
            "Unable to save crop database."
        );
    }

    file << FILE_HEADER << '\n';
    file << setprecision(17);

    for (const Crop& crop : crops) {
        file << crop.id << ' '
             << quoted(crop.name) << ' '
             << quoted(crop.soilType) << ' '
             << crop.minPH << ' '
             << crop.maxPH << ' '
             << crop.minTemperature << ' '
             << crop.maxTemperature << ' '
             << crop.minRainfall << ' '
             << crop.maxRainfall << ' '
             << crop.minMoisture << ' '
             << crop.maxMoisture << ' '
             << quoted(crop.season) << ' '
             << quoted(crop.fertilizer) << ' '
             << crop.growthDays << '\n';
    }

    file.flush();

    if (!file) {
        throw runtime_error(
            "Failed to write crop database."
        );
    }

    file.close();

    // Do not delete the original database if replacement fails.
    if (std::rename(
            tempPath.c_str(),
            filePath.c_str()
        ) != 0) {
        throw runtime_error(
            "Failed to replace crop database."
        );
    }
}

bool CropManager::addCrop(const Crop& crop) {
    if (!isValidCrop(crop) ||
        findCrop(crop.id) != nullptr) {
        return false;
    }

    crops.push_back(crop);

    try {
        saveCrops();
    } catch (...) {
        crops.pop_back();
        throw;
    }

    return true;
}

bool CropManager::updateCrop(
    int id,
    const Crop& updatedCrop
) {
    if (!isValidCrop(updatedCrop) ||
        updatedCrop.id != id) {
        return false;
    }

    for (Crop& crop : crops) {
        if (crop.id == id) {
            Crop previous = crop;
            crop = updatedCrop;

            try {
                saveCrops();
            } catch (...) {
                crop = previous;
                throw;
            }

            return true;
        }
    }

    return false;
}

bool CropManager::deleteCrop(int id) {
    for (size_t i = 0; i < crops.size(); ++i) {
        if (crops[i].id == id) {
            Crop removed = crops[i];

            crops.erase(crops.begin() + i);

            try {
                saveCrops();
            } catch (...) {
                crops.insert(
                    crops.begin() + i,
                    removed
                );
                throw;
            }

            return true;
        }
    }

    return false;
}

const Crop* CropManager::findCrop(int id) const {
    for (const Crop& crop : crops) {
        if (crop.id == id) {
            return &crop;
        }
    }

    return nullptr;
}

const vector<Crop>& CropManager::getAllCrops() const {
    return crops;
}

vector<Crop> CropManager::searchByName(
    const string& keyword
) const {
    vector<Crop> matches;
    const string needle = toLower(keyword);

    if (needle.empty()) {
        return matches;
    }

    for (const Crop& crop : crops) {
        if (toLower(crop.name).find(needle) !=
            string::npos) {
            matches.push_back(crop);
        }
    }

    return matches;
}

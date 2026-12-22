
#ifndef CROPMANAGER_H
#define CROPMANAGER_H

#include <string>
#include <vector>
#include "Crop.h"

class CropManager {
private:
    std::vector<Crop> crops;
    std::string filePath;

    void loadCrops();
    void saveCrops() const;
    bool isValidCrop(const Crop& crop) const;

public:
    explicit CropManager(
        const std::string& path = "crops.dat"
    );

    bool addCrop(const Crop& crop);
    bool updateCrop(int id, const Crop& updatedCrop);
    bool deleteCrop(int id);

    const Crop* findCrop(int id) const;

    // Case-insensitive partial match on crop name.
    std::vector<Crop> searchByName(
        const std::string& keyword
    ) const;

    const std::vector<Crop>& getAllCrops() const;
};

#endif

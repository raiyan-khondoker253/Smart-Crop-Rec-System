#ifndef CROP_H
#define CROP_H

#include <string>

struct Crop {
    int id = 0;
    std::string name;
    std::string soilType;

    double minPH = 0;
    double maxPH = 14;

    double minTemperature = 0;
    double maxTemperature = 50;

    double minRainfall = 0;
    double maxRainfall = 5000;

    double minMoisture = 0;
    double maxMoisture = 100;

    // Extra information (optional, may be empty / 0).
    std::string season;      // e.g. "Rabi (Nov-Mar)"
    std::string fertilizer;  // e.g. "Urea, TSP, MoP"
    int growthDays = 0;      // days from sowing to harvest
};

#endif

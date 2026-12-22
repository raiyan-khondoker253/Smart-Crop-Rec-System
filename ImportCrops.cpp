
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>

#include "CropManager.h"

using namespace std;

// Handles normal CSV fields and quoted fields.
vector<string> parseCSVLine(const string& line) {
    vector<string> fields;
    string field;
    bool insideQuotes = false;

    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];

        if (c == '"') {
            if (insideQuotes && i + 1 < line.size()
                && line[i + 1] == '"') {
                field += '"';
                i++;
            } else {
                insideQuotes = !insideQuotes;
            }
        } else if (c == ',' && !insideQuotes) {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }

    fields.push_back(field);
    return fields;
}

string trim(const string& value) {
    size_t start = value.find_first_not_of(" \t\r\n");

    if (start == string::npos) {
        return "";
    }

    size_t end = value.find_last_not_of(" \t\r\n");
    return value.substr(start, end - start + 1);
}

int main(int argc, char* argv[]) {
    string csvPath = "bangladesh_137_crops.csv";

    if (argc > 1) {
        csvPath = argv[1];
    }

    ifstream file(csvPath);

    if (!file.is_open()) {
        cerr << "Error: Could not open CSV file: "
             << csvPath << "\n";
        return 1;
    }

    CropManager manager;

    string line;
    int lineNumber = 0;
    int imported = 0;
    int failed = 0;

    // Skip CSV header.
    if (!getline(file, line)) {
        cerr << "Error: CSV file is empty.\n";
        return 1;
    }

    lineNumber++;

    while (getline(file, line)) {
        lineNumber++;

        if (trim(line).empty()) {
            continue;
        }

        try {
            vector<string> fields = parseCSVLine(line);

            if (fields.size() != 11) {
                throw runtime_error(
                    "Expected 11 CSV columns, found "
                    + to_string(fields.size())
                );
            }

            Crop crop;

            crop.id = stoi(trim(fields[0]));
            crop.name = trim(fields[1]);
            crop.soilType = trim(fields[2]);

            crop.minPH = stod(trim(fields[3]));
            crop.maxPH = stod(trim(fields[4]));

            crop.minTemperature = stod(trim(fields[5]));
            crop.maxTemperature = stod(trim(fields[6]));

            crop.minRainfall = stod(trim(fields[7]));
            crop.maxRainfall = stod(trim(fields[8]));

            crop.minMoisture = stod(trim(fields[9]));
            crop.maxMoisture = stod(trim(fields[10]));

            // Optional fields are not provided by this CSV.
            crop.season = "";
            crop.fertilizer = "";
            crop.growthDays = 0;

            if (manager.addCrop(crop)) {
                imported++;
                cout << "[IMPORTED] "
                     << crop.id << " - "
                     << crop.name << "\n";
            } else {
                failed++;
                cout << "[FAILED] "
                     << "Line " << lineNumber
                     << ": " << crop.name
                     << " (invalid data or duplicate ID)\n";
            }

        } catch (const exception& e) {
            failed++;
            cout << "[ERROR] Line "
                 << lineNumber << ": "
                 << e.what() << "\n";
        }
    }

    file.close();

    cout << "\n================================\n";
    cout << "       CSV IMPORT SUMMARY\n";
    cout << "================================\n";
    cout << "Successfully imported: " << imported << "\n";
    cout << "Failed records:        " << failed << "\n";
    cout << "Total processed:       "
         << imported + failed << "\n";
    cout << "================================\n";

    return failed == 0 ? 0 : 1;
}

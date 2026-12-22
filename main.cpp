#include <iostream>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <cmath>
#include <cctype>
#include <ctime>
#include <cstdlib>
#include <thread>
#include <chrono>
#include "AIService.h"

#include "AuthManager.h"
#include "CropManager.h"
#include "FavoritesManager.h"
#include "HistoryManager.h"
#include "RecommendationEngine.h"
#include "platform/ui/PlatformMenus.h"

using namespace std;

// ==========================================
// SCREEN HELPERS
// ==========================================

void clearScreen() {
    cout << "\033[2J\033[3J\033[H" << flush;
}

void pauseScreen(const string& msg = "\nPress Enter to continue...") {
    cout << msg;
    string dummy;
    getline(cin, dummy);
}

void waitSeconds(int seconds) {
    this_thread::sleep_for(chrono::seconds(seconds));
}

// ==========================================
// INPUT HELPERS
// ==========================================

int readChoice() {
    string line;

    if (!getline(cin, line)) {
        return -1;
    }

    try {
        size_t position = 0;
        int choice = stoi(line, &position);

        if (position != line.size()) {
            return 0;
        }

        return choice;
    } catch (...) {
        return 0;
    }
}

string readText(const string& prompt) {
    string value;

    cout << prompt;

    if (!getline(cin, value)) {
        throw runtime_error("Input stream closed.");
    }

    return value;
}

int readInteger(const string& prompt) {
    while (true) {
        string value = readText(prompt);

        try {
            size_t position = 0;
            int result = stoi(value, &position);

            if (position == value.size()) {
                return result;
            }
        } catch (...) {
        }

        cout << "Invalid input. Enter a whole number.\n";
    }
}

double readDouble(const string& prompt) {
    while (true) {
        string value = readText(prompt);

        try {
            size_t position = 0;
            double result = stod(value, &position);

            if (position == value.size() &&
                isfinite(result)) {
                return result;
            }
        } catch (...) {
        }

        cout << "Invalid input. Enter a valid number.\n";
    }
}

// Blank input means "not provided" and returns 0.
int readOptionalDays(const string& prompt) {
    while (true) {
        string value = readText(prompt);

        if (value.empty()) {
            return 0;
        }

        try {
            size_t position = 0;
            int result = stoi(value, &position);

            if (position == value.size() &&
                result >= 0 && result <= 1000) {
                return result;
            }
        } catch (...) {
        }

        cout << "Enter a whole number from 0 to 1000, "
             << "or press Enter to skip.\n";
    }
}

// ==========================================
// DISPLAY FUNCTIONS
// ==========================================

void printLine() {
    cout << "========================================\n";
}

void displayCrop(const Crop& crop) {
    printLine();

    cout << "Crop ID       : " << crop.id << "\n";
    cout << "Crop Name     : " << crop.name << "\n";
    cout << "Soil Type     : " << crop.soilType << "\n";

    cout << "pH Range      : "
         << crop.minPH << " - " << crop.maxPH << "\n";

    cout << "Temperature   : "
         << crop.minTemperature << " - "
         << crop.maxTemperature << " C\n";

    cout << "Rainfall      : "
         << crop.minRainfall << " - "
         << crop.maxRainfall << " mm\n";

    cout << "Moisture      : "
         << crop.minMoisture << " - "
         << crop.maxMoisture << " %\n";

    if (!crop.season.empty()) {
        cout << "Season        : " << crop.season << "\n";
    }

    if (!crop.fertilizer.empty()) {
        cout << "Fertilizer    : "
             << crop.fertilizer << "\n";
    }

    if (crop.growthDays > 0) {
        cout << "Growth Period : "
             << crop.growthDays << " days\n";
    }
}

void viewAllCrops(const CropManager& manager) {
    cout << "\n========== AVAILABLE CROPS ==========\n";

    const vector<Crop>& crops = manager.getAllCrops();

    if (crops.empty()) {
        cout << "No crops have been added yet.\n";
        return;
    }

    cout << "Total crops: " << crops.size() << "\n";

    for (const Crop& crop : crops) {
        displayCrop(crop);
    }

    printLine();
}

// ==========================================
// AUTHENTICATION
// ==========================================

void signUp(AuthManager& auth) {
    cout << "\n========== SIGN UP ==========\n";

    string username = readText("Username: ");

    if (!auth.isValidUsername(username)) {
        cout << "Invalid username.\n";
        cout << "Use 3-20 letters, numbers, or underscores.\n";
        return;
    }

    string password = readText(
        "Password (12-128 characters): "
    );

    string confirmation = readText(
        "Confirm password: "
    );

    if (password != confirmation) {
        cout << "Passwords do not match.\n";
        return;
    }

    if (password.size() < 12 ||
        password.size() > 128) {
        cout << "Password must be 12-128 characters.\n";
        return;
    }

    if (auth.signUp(username, password)) {
        cout << "\nAccount created successfully!\n";
        cout << "You can now log in.\n";
    } else {
        cout << "\nRegistration failed.\n";
        cout << "The username may already exist.\n";
    }
}

void login(AuthManager& auth) {
    cout << "\n========== LOGIN ==========\n";

    string username = readText("Username: ");
    string password = readText("Password: ");

    if (auth.login(username, password)) {
        cout << "\nLogin successful!\n";
        cout << "Welcome, "
             << auth.getCurrentUser()->username
             << "!\n";
    } else {
        cout << "\nInvalid credentials or disabled account.\n";
    }
}

void viewProfile(const AuthManager& auth) {
    const User* user = auth.getCurrentUser();

    if (user == nullptr) {
        cout << "No user is logged in.\n";
        return;
    }

    cout << "\n========== MY PROFILE ==========\n";
    cout << "User ID  : " << user->id << "\n";
    cout << "Username : " << user->username << "\n";
    cout << "Role     : "
         << (user->role == UserRole::ADMIN
             ? "ADMIN" : "USER")
         << "\n";

    cout << "Status   : "
         << (user->status == AccountStatus::ACTIVE
             ? "ACTIVE" : "DISABLED")
         << "\n";
}

// ==========================================
// CROP INPUT
// ==========================================

Crop readCropData(int id) {
    Crop crop;
    crop.id = id;

    cout << "\nEnter Crop Information\n";
    printLine();

    crop.name = readText("Crop name: ");
    crop.soilType = readText("Soil type: ");

    cout << "\nSoil pH (0-14)\n";
    crop.minPH = readDouble("Minimum pH: ");
    crop.maxPH = readDouble("Maximum pH: ");

    cout << "\nTemperature (-50 to 70 C)\n";
    crop.minTemperature =
        readDouble("Minimum temperature: ");
    crop.maxTemperature =
        readDouble("Maximum temperature: ");

    cout << "\nRainfall (0-10000 mm)\n";
    crop.minRainfall =
        readDouble("Minimum rainfall: ");
    crop.maxRainfall =
        readDouble("Maximum rainfall: ");

    cout << "\nSoil Moisture (0-100%)\n";
    crop.minMoisture =
        readDouble("Minimum moisture: ");
    crop.maxMoisture =
        readDouble("Maximum moisture: ");

    cout << "\nOptional details (press Enter to skip)\n";
    crop.season = readText("Best season: ");
    crop.fertilizer =
        readText("Recommended fertilizer: ");
    crop.growthDays =
        readOptionalDays("Growth period (days): ");

    return crop;
}

// ==========================================
// ADMIN CROP MANAGEMENT
// ==========================================

void addCrop(CropManager& manager) {
    cout << "\n========== ADD CROP ==========\n";

    int id = readInteger("Enter new crop ID: ");

    if (manager.findCrop(id) != nullptr) {
        cout << "This crop ID already exists.\n";
        return;
    }

    Crop crop = readCropData(id);

    if (manager.addCrop(crop)) {
        cout << "\nCrop added and saved successfully!\n";
    } else {
        cout << "\nInvalid crop information.\n";
        cout << "Check the values and minimum/maximum ranges.\n";
    }
}

void updateCrop(CropManager& manager) {
    cout << "\n========== UPDATE CROP ==========\n";

    int id = readInteger("Enter crop ID to update: ");

    const Crop* existing = manager.findCrop(id);

    if (existing == nullptr) {
        cout << "Crop not found.\n";
        return;
    }

    cout << "\nCurrent crop information:\n";
    displayCrop(*existing);

    cout << "\nEnter all updated information:\n";
    Crop updated = readCropData(id);

    if (manager.updateCrop(id, updated)) {
        cout << "\nCrop updated successfully!\n";
    } else {
        cout << "\nUpdate failed. Check crop values.\n";
    }
}

void deleteCrop(
    CropManager& manager,
    FavoritesManager& favorites
) {
    cout << "\n========== DELETE CROP ==========\n";

    int id = readInteger("Enter crop ID to delete: ");

    const Crop* crop = manager.findCrop(id);

    if (crop == nullptr) {
        cout << "Crop not found.\n";
        return;
    }

    displayCrop(*crop);

    string confirmation = readText(
        "\nType DELETE to confirm: "
    );

    if (confirmation != "DELETE") {
        cout << "Deletion cancelled.\n";
        return;
    }

    if (manager.deleteCrop(id)) {
        favorites.removeCrop(id);
        cout << "\nCrop deleted successfully!\n";
    } else {
        cout << "\nCould not delete crop.\n";
    }
}

void searchCrop(const CropManager& manager) {
    cout << "\n========== SEARCH CROP ==========\n";

    string query = readText(
        "Enter crop name or ID (Enter to cancel): "
    );

    if (query.empty()) {
        return;
    }

    bool numeric = true;

    for (unsigned char ch : query) {
        if (!isdigit(ch)) {
            numeric = false;
            break;
        }
    }

    if (numeric) {
        int id = 0;

        try {
            id = stoi(query);
        } catch (...) {
            cout << "Invalid crop ID.\n";
            return;
        }

        const Crop* crop = manager.findCrop(id);

        if (crop == nullptr) {
            cout << "Crop not found.\n";
            return;
        }

        displayCrop(*crop);
        printLine();
        return;
    }

    vector<Crop> matches = manager.searchByName(query);

    if (matches.empty()) {
        cout << "No crop name contains \""
             << query << "\".\n";
        return;
    }

    cout << "Found " << matches.size()
         << " crop(s).\n";

    for (const Crop& crop : matches) {
        displayCrop(crop);
    }

    printLine();
}

void manageCrops(
    CropManager& manager,
    FavoritesManager& favorites
) {
    while (true) {
        clearScreen();

        printLine();
        cout << "          CROP MANAGEMENT\n";
        printLine();

        cout << "1. Add Crop\n";
        cout << "2. View All Crops\n";
        cout << "3. Search Crop\n";
        cout << "4. Update Crop\n";
        cout << "5. Delete Crop\n";
        cout << "6. Back to Admin Dashboard\n";

        cout << "\nEnter choice: ";

        int choice = readChoice();

        if (choice == -1 || choice == 6) {
            return;
        }

        clearScreen();

        switch (choice) {
            case 1:
                addCrop(manager);
                break;

            case 2:
                viewAllCrops(manager);
                break;

            case 3:
                searchCrop(manager);
                break;

            case 4:
                updateCrop(manager);
                break;

            case 5:
                deleteCrop(manager, favorites);
                break;

            default:
                cout << "Invalid choice.\n";
        }

        pauseScreen("\nPress Enter to go back...");
    }
}

// ==========================================
// CROP RECOMMENDATION
// ==========================================

void displayRecommendation(
    size_t position,
    const Recommendation& item
) {
    cout << "\n#" << position << "  "
         << item.crop.name << "  -  "
         << item.score << "% match";

    if (item.issues.empty()) {
        cout << "  (perfect fit)";
    }

    cout << "\n";

    displayCrop(item.crop);

    if (!item.issues.empty()) {
        cout << "Why not 100%  :\n";

        for (const string& issue : item.issues) {
            cout << "   - " << issue << "\n";
        }
    }
}

// user, history and favorites may be nullptr (admin test mode).
void getRecommendation(
    const CropManager& manager,
    const RecommendationEngine& engine,
    const User* user,
    HistoryManager* history,
    FavoritesManager* favorites
) {
    cout << "\n========== CROP RECOMMENDATION ==========\n";

    if (manager.getAllCrops().empty()) {
        cout << "No crop records are available.\n";
        cout << "An administrator must add crops first.\n";
        return;
    }

    SoilData data;

    cout << "\nEnter your agricultural information:\n";

    data.soilType = readText("Soil type: ");
    data.ph = readDouble("Soil pH (0-14): ");
    data.temperature =
        readDouble("Temperature (C): ");
    data.rainfall =
        readDouble("Rainfall (mm): ");
    data.moisture =
        readDouble("Soil moisture (%): ");

    if (!engine.isValidInput(data)) {
        cout << "\nInvalid environmental information.\n";
        cout << "Please check all input values.\n";
        return;
    }

    vector<Recommendation> ranked =
        engine.rank(manager.getAllCrops(), data);

    // Save this search to the user's history.
    if (history != nullptr && user != nullptr) {
        try {
            history->addEntry(user->id, data, ranked);
        } catch (const exception& error) {
            cout << "\nWarning: could not save history ("
                 << error.what() << ").\n";
        }
    }

    // ==========================================
    // CLEAN RECOMMENDATION RESULTS
    // ==========================================

    // Input screen is cleared so only the results are shown.
    clearScreen();

    printLine();
    cout << "          SMART CROP RECOMMENDATIONS\n";
    printLine();

    if (ranked.empty()) {
        cout << "\n  No matching crops found.\n";
        cout << "  Try different soil or environmental conditions.\n";
        printLine();
        return;
    }

    cout << "\n  YOUR TOP " << ranked.size()
         << " RECOMMENDED CROPS\n\n";

    cout << "  --------------------------------------------\n";

    for (size_t i = 0; i < ranked.size(); ++i) {
        const Recommendation& item = ranked[i];

        // Create a 20-character progress bar.
        int filled = static_cast<int>(
            item.score / 5.0 + 0.5
        );

        if (filled < 0) filled = 0;
        if (filled > 20) filled = 20;

        cout << "  " << setw(2) << setfill('0')
             << (i + 1) << ". "
             << setfill(' ')
             << left << setw(23)
             << item.crop.name
             << right
             << fixed << setprecision(1)
             << setw(6) << item.score << "%\n";

        cout << "      ["
             << string(filled, '#')
             << string(20 - filled, '-')
             << "]\n\n";
    }

    cout << "  --------------------------------------------\n";

    cout << "\n  Total recommendations : "
         << ranked.size() << "\n";

    cout << "  Highest match         : "
         << fixed << setprecision(1)
         << ranked.front().score << "%\n";

    cout << "\n  These crops best match your supplied conditions.\n";
    cout << "  Actual crop performance may vary.\n";

    printLine();

    // Offer to save one result as a favorite.
    // (Done before the AI chat so the result list stays on screen.)
    if (favorites != nullptr && user != nullptr) {

        string input = readText(
            "\n  Enter result number to save "
            "(Enter to skip): "
        );

        if (!input.empty()) {
            int choice = 0;
            bool valid = true;

            try {
                size_t position = 0;
                choice = stoi(input, &position);

                if (position != input.size() ||
                    choice < 1 ||
                    choice > static_cast<int>(ranked.size())) {
                    valid = false;
                }
            } catch (...) {
                valid = false;
            }

            if (!valid) {
                cout << "\n  Invalid selection. Nothing saved.\n";
            } else {
                int cropId = ranked[choice - 1].crop.id;

                if (favorites->add(user->id, cropId)) {
                    cout << "\n  Crop saved to your favorites!\n";
                } else {
                    cout << "\n  Already in favorites "
                         << "or favorites list is full.\n";
                }
            }
        }
    }

    // ==========================================
    // INTERACTIVE AI CHAT
    // ==========================================

    string chatChoice = readText(
        "\n  Would you like to chat with AI? (y/n): "
    );

    if (chatChoice == "y" || chatChoice == "Y") {
        clearScreen();

        AIService::startChat(
            data,
            manager.getAllCrops(),
            ranked
        );
    }
}

// ==========================================
// RECOMMENDATION HISTORY
// ==========================================

void viewHistory(
    const User* user,
    HistoryManager& history
) {
    cout << "\n========== MY RECOMMENDATION HISTORY "
         << "==========\n";

    vector<HistoryEntry> entries =
        history.getForUser(user->id);

    if (entries.empty()) {
        cout << "You have no saved recommendations yet.\n";
        return;
    }

    const size_t shown =
        entries.size() < 10 ? entries.size() : 10;

    cout << "Showing your latest " << shown
         << " of " << entries.size()
         << " saved search(es).\n";

    for (size_t i = 0; i < shown; ++i) {
        const HistoryEntry& entry = entries[i];

        char buffer[32] = "unknown time";
        tm* local = localtime(&entry.timestamp);

        if (local != nullptr) {
            strftime(
                buffer, sizeof(buffer),
                "%Y-%m-%d %H:%M", local
            );
        }

        printLine();
        cout << "#" << (i + 1) << "  " << buffer << "\n";
        cout << "Input   : soil=" << entry.input.soilType
             << ", pH=" << entry.input.ph
             << ", temp=" << entry.input.temperature
             << " C, rain=" << entry.input.rainfall
             << " mm, moisture=" << entry.input.moisture
             << " %\n";

        if (entry.results.empty()) {
            cout << "Result  : no matching crops\n";
        } else {
            cout << "Result  :\n";

            for (const HistoryResult& result :
                 entry.results) {
                cout << "   - " << result.cropName
                     << " (" << result.score << "%)\n";
            }
        }
    }

    printLine();

    string answer = readText(
        "\nType CLEAR to delete your history, "
        "or press Enter to go back: "
    );

    if (answer == "CLEAR") {
        size_t removed = history.clearForUser(user->id);
        cout << "Deleted " << removed
             << " saved search(es).\n";
    }
}

// ==========================================
// FAVORITE CROPS
// ==========================================

void viewFavorites(
    const User* user,
    const CropManager& manager,
    const FavoritesManager& favorites
) {
    cout << "\n========== MY FAVORITE CROPS ==========\n";

    vector<int> ids = favorites.getForUser(user->id);
    size_t shown = 0;

    for (int id : ids) {
        const Crop* crop = manager.findCrop(id);

        if (crop != nullptr) {
            displayCrop(*crop);
            ++shown;
        }
    }

    if (shown == 0) {
        cout << "You have no favorite crops yet.\n";
        return;
    }

    printLine();
    cout << "Total favorites: " << shown << "\n";
}

void favoritesMenu(
    const User* user,
    const CropManager& manager,
    FavoritesManager& favorites
) {
    while (true) {
        clearScreen();

        printLine();
        cout << "          MY FAVORITE CROPS\n";
        printLine();

        cout << "1. View Favorites\n";
        cout << "2. Add Crop to Favorites\n";
        cout << "3. Remove Crop from Favorites\n";
        cout << "4. Back\n";

        cout << "\nEnter choice: ";

        int choice = readChoice();

        if (choice == -1 || choice == 4) {
            return;
        }

        clearScreen();

        switch (choice) {
            case 1:
                viewFavorites(user, manager, favorites);
                break;

            case 2: {
                int id = readInteger("Crop ID to add: ");

                if (manager.findCrop(id) == nullptr) {
                    cout << "Crop not found.\n";
                } else if (favorites.add(user->id, id)) {
                    cout << "Added to your favorites!\n";
                } else {
                    cout << "Already in your favorites "
                         << "(or the list is full).\n";
                }

                break;
            }

            case 3: {
                int id = readInteger(
                    "Crop ID to remove: "
                );

                if (favorites.remove(user->id, id)) {
                    cout << "Removed from favorites.\n";
                } else {
                    cout << "That crop is not in your "
                         << "favorites.\n";
                }

                break;
            }

            default:
                cout << "Invalid choice.\n";
        }

        pauseScreen("\nPress Enter to go back...");
    }
}

// ==========================================
// CHANGE PASSWORD
// ==========================================

void changePassword(AuthManager& auth) {
    cout << "\n========== CHANGE PASSWORD ==========\n";

    string oldPassword = readText("Current password: ");
    string newPassword = readText(
        "New password (12-128 characters): "
    );
    string confirmation = readText(
        "Confirm new password: "
    );

    if (newPassword != confirmation) {
        cout << "New passwords do not match.\n";
        return;
    }

    if (newPassword.size() < 12 ||
        newPassword.size() > 128) {
        cout << "Password must be 12-128 characters.\n";
        return;
    }

    if (newPassword == oldPassword) {
        cout << "The new password must be different "
             << "from the current one.\n";
        return;
    }

    if (auth.changePassword(oldPassword, newPassword)) {
        cout << "\nPassword changed successfully!\n";
    } else {
        cout << "\nCurrent password is incorrect.\n";
    }
}

// ==========================================
// AI AGRICULTURE ASSISTANT
// ==========================================

void agricultureAssistant(
    const CropManager& manager,
    scrs::Platform* platform = nullptr,
    const string& userId = ""
) {
    printLine();
    cout << "       AI AGRICULTURE ASSISTANT\n";
    printLine();

    cout << "Ask questions about:\n";
    cout << "- Crop diseases and symptoms\n";
    cout << "- Disease prevention and management\n";
    cout << "- Fertilizers and soil health\n";
    cout << "- Pesticide information\n";
    cout << "- General agricultural guidance\n";
    cout << "- Calendar, irrigation, reminders, garden and land planning\n";
    cout << "- Marketplace products and market prices\n";

    cout << "\nStarting AI Assistant...\n";
    cout << "Type 'exit' to leave the conversation.\n";

    SoilData emptyData;
    vector<Recommendation> emptyRecommendations;

    if (platform == nullptr) {
        AIService::startChat(
            emptyData,
            manager.getAllCrops(),
            emptyRecommendations
        );
        return;
    }

    // Extended: each question also receives relevant platform data.
    AIService::startChat(
        emptyData,
        manager.getAllCrops(),
        emptyRecommendations,
        [platform, userId](const string& question) {
            return platform->aiContext(userId, question);
        }
    );
}

// ==========================================
// USER DASHBOARD
// ==========================================

void userDashboard(
    AuthManager& auth,
    const CropManager& manager,
    const RecommendationEngine& engine,
    HistoryManager& history,
    FavoritesManager& favorites,
    scrs::Platform& platform
) {
    bool notifiedThisLogin = false;

    while (auth.isLoggedIn() && !auth.isAdmin()) {
        // Clears the login screen / previous screen.
        clearScreen();

        const User* user = auth.getCurrentUser();

        printLine();
        cout << "           USER DASHBOARD\n";
        printLine();

        cout << "Welcome, " << user->username << "!\n\n";

        const scrs::Session session{user->id, user->username, false};
        const string banner = scrs::reminderBanner(
            platform, session, !notifiedThisLogin
        );
        notifiedThisLogin = true;

        if (!banner.empty()) {
            cout << banner << "\n";
        }

        cout << "1. Get Crop Recommendation\n";
        cout << "2. AI Agriculture Assistant\n";
        cout << "3. View Available Crops\n";
        cout << "4. Search Crops (name or ID)\n";
        cout << "5. My Recommendation History\n";
        cout << "6. My Favorite Crops\n";
        cout << "7. View My Profile\n";
        cout << "8. Change Password\n";
        cout << "9. Logout\n";
        cout << "10. Smart Agriculture Platform (9 modules)\n";

        cout << "\nEnter choice: ";

        int choice = readChoice();

        if (choice == -1) {
            auth.logout();
            return;
        }

        // Logout handles its own screen.
        if (choice != 9) {
            clearScreen();
        }

        bool needPause = true;

        switch (choice) {
            case 1:
                getRecommendation(
                    manager, engine,
                    user, &history, &favorites
                );
                break;

            case 2:
                agricultureAssistant(manager, &platform, user->id);
                needPause = false;
                break;

            case 3:
                viewAllCrops(manager);
                break;

            case 4:
                searchCrop(manager);
                break;

            case 5:
                viewHistory(user, history);
                break;

            case 6:
                favoritesMenu(user, manager, favorites);
                needPause = false;
                break;

            case 7:
                viewProfile(auth);
                break;

            case 8:
                changePassword(auth);
                break;

            case 9:
                auth.logout();
                clearScreen();
                cout << "\nLogged out successfully!\n";
                waitSeconds(1);
                needPause = false;
                break;

            case 10:
                scrs::platformUserMenu(platform, session);
                needPause = false;
                break;

            default:
                cout << "Invalid choice.\n";
        }

        if (needPause) {
            pauseScreen("\nPress Enter to go back to dashboard...");
        }
    }
}

// ==========================================
// ADMIN DASHBOARD
// ==========================================

void adminDashboard(
    AuthManager& auth,
    CropManager& manager,
    const RecommendationEngine& engine,
    FavoritesManager& favorites,
    scrs::Platform& platform
) {
    while (auth.isLoggedIn() && auth.isAdmin()) {
        clearScreen();

        printLine();
        cout << "           ADMIN DASHBOARD\n";
        printLine();

        cout << "Welcome, "
             << auth.getCurrentUser()->username
             << "!\n\n";

        cout << "1. Manage Crops\n";
        cout << "2. View All Crops\n";
        cout << "3. Test Crop Recommendation\n";
        cout << "4. View My Profile\n";
        cout << "5. Change Password\n";
        cout << "6. Logout\n";
        cout << "7. Platform Administration (prices, marketplace, backups)\n";

        cout << "\nEnter choice: ";

        int choice = readChoice();

        if (choice == -1) {
            auth.logout();
            return;
        }

        if (choice != 6) {
            clearScreen();
        }

        bool needPause = true;

        switch (choice) {
            case 1:
                manageCrops(manager, favorites);
                needPause = false;
                break;

            case 2:
                viewAllCrops(manager);
                break;

            case 3:
                // Test mode: nothing is saved to history.
                getRecommendation(
                    manager, engine,
                    nullptr, nullptr, nullptr
                );
                break;

            case 4:
                viewProfile(auth);
                break;

            case 5:
                changePassword(auth);
                break;

            case 6:
                auth.logout();
                clearScreen();
                cout << "\nLogged out successfully!\n";
                waitSeconds(1);
                needPause = false;
                break;

            case 7: {
                const User* admin = auth.getCurrentUser();
                scrs::platformAdminMenu(
                    platform,
                    scrs::Session{admin->id, admin->username, true}
                );
                needPause = false;
                break;
            }

            default:
                cout << "Invalid choice.\n";
        }

        if (needPause) {
            pauseScreen("\nPress Enter to go back to dashboard...");
        }
    }
}

// ==========================================
// MAIN APPLICATION
// ==========================================

int main() {
    try {
        AuthManager auth;
        CropManager cropManager;
        RecommendationEngine engine;
        HistoryManager history;
        FavoritesManager favorites;

        // Extended Smart Agriculture Platform (data/agriculture, data/app).
        scrs::Log::setPath("logs/platform.log");
        scrs::Platform platform(&cropManager.getAllCrops());
        platform.load();

        cout << fixed << setprecision(2);

        while (true) {
            clearScreen();

            printLine();
            cout << "   SMART CROP RECOMMENDATION SYSTEM\n";
            printLine();

            cout << "\n1. Sign Up\n";
            cout << "2. Login\n";
            cout << "3. Exit\n";

            cout << "\nEnter choice: ";

            int choice = readChoice();

            if (choice == -1 || choice == 3) {
                clearScreen();
                cout << "\nThank you for using SCRS!\n";
                break;
            }

            switch (choice) {
                case 1:
                    clearScreen();
                    signUp(auth);
                    pauseScreen();
                    break;

                case 2:
                    clearScreen();
                    login(auth);

                    if (auth.isLoggedIn()) {
                        // Show "Login successful" for 1 second,
                        // then the dashboard clears the screen.
                        waitSeconds(1);

                        if (auth.isAdmin()) {
                            adminDashboard(
                                auth,
                                cropManager,
                                engine,
                                favorites,
                                platform
                            );
                        } else {
                            userDashboard(
                                auth,
                                cropManager,
                                engine,
                                history,
                                favorites,
                                platform
                            );
                        }
                    } else {
                        pauseScreen();
                    }
                    break;

                default:
                    cout << "\nInvalid choice. Try again.\n";
                    pauseScreen();
            }
        }

    } catch (const exception& error) {
        cerr << "\nApplication error: "
             << error.what() << "\n";
        return 1;
    }

    return 0;
}
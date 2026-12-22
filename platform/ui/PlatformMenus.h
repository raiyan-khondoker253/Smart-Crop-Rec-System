// Phase 12: console UI for the nine Smart Agriculture Platform modules,
// matching the existing terminal design language of main.cpp.
#ifndef SCRS_PLATFORM_MENUS_H
#define SCRS_PLATFORM_MENUS_H

#include <memory>
#include <string>
#include <vector>

#include "../../Crop.h"
#include "../ai/PlatformAIContext.h"
#include "../modules/Planners.h"

namespace scrs {

struct Session {
    std::string userId, username;
    bool admin = false;
};

// Owns all platform services. Created once in main().
class Platform {
public:
    explicit Platform(const std::vector<Crop>* crops);
    void load();                                     // never throws; collects warnings

    KnowledgeBase kb;
    MarketPriceService prices;
    Marketplace market;
    ReminderService reminders;
    std::vector<std::string> warnings;

    std::string aiContext(const std::string& userId, const std::string& question) const;
};

void platformUserMenu(Platform& platform, const Session& session);
void platformAdminMenu(Platform& platform, const Session& session);
// Short banner for the dashboard: due/overdue reminders. Also sends a desktop
// notification once per login when SCRS_DESKTOP_NOTIFY=1.
std::string reminderBanner(Platform& platform, const Session& session, bool notify);

} // namespace scrs

#endif

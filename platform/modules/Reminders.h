// Phase 11: Smart Farming Reminder & Notification System, plus backup/restore.
#ifndef SCRS_REMINDERS_H
#define SCRS_REMINDERS_H

#include <optional>
#include <string>
#include <vector>

#include "Advisors.h"

namespace scrs {

struct CultivationPlan {
    std::string id, userId, profileId, cropName, method, note, status, createdAt;
    Date anchorDate;
    double areaValue = 0;
    std::string areaUnit;
};

struct Reminder {
    std::string id, userId, planId, type, title, status;  // status: pending | done | cancelled | past
    Date date;
    bool estimated = true;   // from a general schedule (not a field measurement)
    bool custom = false;
};

class ReminderService {
public:
    explicit ReminderService(std::string path = "data/app/reminders.json");
    void load();

    bool createPlan(const std::string& userId, const CropProfile& crop, const Date& anchorDate, double area,
                    const std::string& unit, const std::string& method, const std::string& note,
                    std::string& error, std::string* newPlanId = nullptr);
    bool addCustom(const std::string& userId, const std::string& planId, const Date& date, const std::string& title,
                   std::string& error);
    bool setStatus(const std::string& userId, const std::string& reminderId, const std::string& status, std::string& error);
    bool reschedule(const std::string& userId, const std::string& reminderId, const Date& newDate, std::string& error);
    // Shift all pending reminders of a plan (manual schedule adjustment).
    bool shiftPlan(const std::string& userId, const std::string& planId, int days, std::string& error);
    bool closePlan(const std::string& userId, const std::string& planId, std::string& error);  // archive + cancel pending

    std::vector<CultivationPlan> plans(const std::string& userId, bool activeOnly = true) const;
    std::vector<Reminder> forPlan(const std::string& userId, const std::string& planId) const;
    std::vector<Reminder> due(const std::string& userId, const Date& from, int days) const;   // pending in [from, from+days)
    std::vector<Reminder> overdue(const std::string& userId, const Date& today) const;
    const CultivationPlan* plan(const std::string& id) const;

private:
    std::string path_;
    std::vector<CultivationPlan> plans_;
    std::vector<Reminder> reminders_;
    void save() const;
    Reminder* own(const std::string& userId, const std::string& id, std::string& error);
};

// Desktop notifications (macOS: osascript, Linux: notify-send). Opt-in with
// SCRS_DESKTOP_NOTIFY=1. Text is passed as process arguments - never through a shell.
class Notifier {
public:
    static bool enabled();
    static bool desktop(const std::string& title, const std::string& body);
};

class BackupService {
public:
    explicit BackupService(std::string root = ".", std::string backupDir = "backups");
    // Returns the backup folder name.
    bool create(std::string& name, std::string& error) const;
    std::vector<std::string> list() const;  // newest first
    bool restore(const std::string& name, std::string& error) const;  // takes a safety backup first
    static const std::vector<std::string>& files();

private:
    std::string root_, dir_;
    void prune(std::size_t keep) const;
};

} // namespace scrs

#endif

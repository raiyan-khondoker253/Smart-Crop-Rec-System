#include "Reminders.h"
#include "Market.h"  // nowStamp

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <spawn.h>
#include <sys/wait.h>

extern char** environ;

namespace fs = std::filesystem;

namespace scrs {

// ====================================================================== reminders
ReminderService::ReminderService(std::string path) : path_(std::move(path)) {}

void ReminderService::load() {
    plans_.clear();
    reminders_.clear();
    json doc = JsonStore::load(path_, json{{"plans", json::array()}, {"reminders", json::array()}});
    for (const auto& j : doc.value("plans", json::array())) {
        CultivationPlan p;
        p.id = j.value("id", "");
        p.userId = j.value("user_id", "");
        p.profileId = j.value("profile_id", "");
        p.cropName = j.value("crop_name", "");
        p.method = j.value("method", "");
        p.note = j.value("note", "");
        p.status = j.value("status", "active");
        p.createdAt = j.value("created_at", "");
        p.areaValue = j.value("area_value", 0.0);
        p.areaUnit = j.value("area_unit", "");
        auto d = Date::parse(j.value("anchor_date", ""));
        if (p.id.empty() || p.userId.empty() || !d) { Log::error("ReminderService", "skipped invalid plan"); continue; }
        p.anchorDate = *d;
        plans_.push_back(p);
    }
    for (const auto& j : doc.value("reminders", json::array())) {
        Reminder r;
        r.id = j.value("id", "");
        r.userId = j.value("user_id", "");
        r.planId = j.value("plan_id", "");
        r.type = j.value("type", "custom");
        r.title = j.value("title", "");
        r.status = j.value("status", "pending");
        r.estimated = j.value("estimated", true);
        r.custom = j.value("custom", false);
        auto d = Date::parse(j.value("date", ""));
        if (r.id.empty() || r.userId.empty() || !d) { Log::error("ReminderService", "skipped invalid reminder"); continue; }
        r.date = *d;
        reminders_.push_back(r);
    }
}

void ReminderService::save() const {
    json doc{{"plans", json::array()}, {"reminders", json::array()}};
    for (const auto& p : plans_)
        doc["plans"].push_back({{"id", p.id}, {"user_id", p.userId}, {"profile_id", p.profileId}, {"crop_name", p.cropName},
                                {"method", p.method}, {"note", p.note}, {"status", p.status}, {"created_at", p.createdAt},
                                {"area_value", p.areaValue}, {"area_unit", p.areaUnit}, {"anchor_date", p.anchorDate.iso()}});
    for (const auto& r : reminders_)
        doc["reminders"].push_back({{"id", r.id}, {"user_id", r.userId}, {"plan_id", r.planId}, {"type", r.type},
                                    {"title", r.title}, {"status", r.status}, {"estimated", r.estimated},
                                    {"custom", r.custom}, {"date", r.date.iso()}});
    JsonStore::save(path_, doc, true);
}

bool ReminderService::createPlan(const std::string& userId, const CropProfile& crop, const Date& anchor, double area,
                                 const std::string& unit, const std::string& method, const std::string& note,
                                 std::string& error, std::string* newPlanId) {
    if (userId.empty()) { error = "login required"; return false; }
    if (!(area > 0) || area > 100000) { error = "area must be greater than 0"; return false; }
    if (!parseAreaUnit(unit)) { error = "unknown area unit"; return false; }
    if (!text::isSafeLine(method, 60) || !text::isSafeLine(note, 200)) { error = "method/note too long"; return false; }
    const Date today = Date::today();
    if (daysBetween(anchor, today) > crop.durationDays.second) { error = "planting date is older than the crop's whole duration"; return false; }
    if (daysBetween(today, anchor) > 365) { error = "planting date is more than a year ahead"; return false; }
    int active = 0;
    for (const auto& p : plans_) if (p.userId == userId && p.status == "active") ++active;
    if (active >= 20) { error = "maximum of 20 active crop plans"; return false; }

    CultivationPlan p;
    p.id = text::generateId("PLN");
    p.userId = userId;
    p.profileId = crop.id;
    p.cropName = crop.nameEn;
    p.method = method;
    p.note = note;
    p.status = "active";
    p.createdAt = nowStamp();
    p.anchorDate = anchor;
    p.areaValue = area;
    p.areaUnit = unit;
    plans_.push_back(p);

    for (const auto& e : FarmingCalendar::schedule(crop, anchor)) {
        Reminder r;
        r.id = text::generateId("REM");
        r.userId = userId;
        r.planId = p.id;
        r.type = e.type;
        r.title = crop.nameEn + ": " + e.title;
        r.date = e.date;
        r.estimated = e.estimated;
        // Tasks already in the past when the plan is registered are kept for the record only.
        r.status = (r.date < today) ? "past" : "pending";
        reminders_.push_back(r);
    }
    save();
    if (newPlanId) *newPlanId = p.id;
    return true;
}

Reminder* ReminderService::own(const std::string& userId, const std::string& id, std::string& error) {
    for (auto& r : reminders_) {
        if (r.id != id) continue;
        if (r.userId != userId) { error = "you can only change your own reminders"; return nullptr; }
        return &r;
    }
    error = "reminder not found";
    return nullptr;
}

bool ReminderService::addCustom(const std::string& userId, const std::string& planId, const Date& date,
                                const std::string& title, std::string& error) {
    if (userId.empty()) { error = "login required"; return false; }
    if (title.empty() || !text::isSafeLine(title, 120)) { error = "title is required (max 120 characters)"; return false; }
    if (!planId.empty()) {
        const CultivationPlan* p = plan(planId);
        if (!p || p->userId != userId) { error = "plan not found"; return false; }
    }
    Reminder r;
    r.id = text::generateId("REM");
    r.userId = userId;
    r.planId = planId;
    r.type = "custom";
    r.title = title;
    r.date = date;
    r.status = "pending";
    r.estimated = false;
    r.custom = true;
    reminders_.push_back(r);
    save();
    return true;
}

bool ReminderService::setStatus(const std::string& userId, const std::string& id, const std::string& status, std::string& error) {
    if (status != "done" && status != "cancelled" && status != "pending") { error = "invalid status"; return false; }
    Reminder* r = own(userId, id, error);
    if (!r) return false;
    r->status = status;
    save();
    return true;
}

bool ReminderService::reschedule(const std::string& userId, const std::string& id, const Date& d, std::string& error) {
    Reminder* r = own(userId, id, error);
    if (!r) return false;
    r->date = d;
    if (r->status == "past" || r->status == "cancelled") r->status = "pending";
    save();
    return true;
}

bool ReminderService::shiftPlan(const std::string& userId, const std::string& planId, int days, std::string& error) {
    const CultivationPlan* p = plan(planId);
    if (!p || p->userId != userId) { error = "plan not found"; return false; }
    if (days < -60 || days > 60 || days == 0) { error = "shift must be between -60 and 60 days (not 0)"; return false; }
    int n = 0;
    for (auto& r : reminders_)
        if (r.planId == planId && r.status == "pending" && !r.custom) { r.date = r.date.addDays(days); ++n; }
    save();
    if (n == 0) { error = "no pending reminders to shift"; return false; }
    return true;
}

bool ReminderService::closePlan(const std::string& userId, const std::string& planId, std::string& error) {
    for (auto& p : plans_) {
        if (p.id != planId) continue;
        if (p.userId != userId) { error = "not your plan"; return false; }
        p.status = "archived";
        for (auto& r : reminders_) if (r.planId == planId && r.status == "pending") r.status = "cancelled";
        save();
        return true;
    }
    error = "plan not found";
    return false;
}

std::vector<CultivationPlan> ReminderService::plans(const std::string& userId, bool activeOnly) const {
    std::vector<CultivationPlan> out;
    for (const auto& p : plans_)
        if (p.userId == userId && (!activeOnly || p.status == "active")) out.push_back(p);
    return out;
}

std::vector<Reminder> ReminderService::forPlan(const std::string& userId, const std::string& planId) const {
    std::vector<Reminder> out;
    for (const auto& r : reminders_) if (r.userId == userId && r.planId == planId) out.push_back(r);
    std::stable_sort(out.begin(), out.end(), [](const Reminder& a, const Reminder& b) { return a.date < b.date; });
    return out;
}

std::vector<Reminder> ReminderService::due(const std::string& userId, const Date& from, int days) const {
    std::vector<Reminder> out;
    const Date to = from.addDays(days);
    for (const auto& r : reminders_)
        if (r.userId == userId && r.status == "pending" && !(r.date < from) && r.date < to) out.push_back(r);
    std::stable_sort(out.begin(), out.end(), [](const Reminder& a, const Reminder& b) { return a.date < b.date; });
    return out;
}

std::vector<Reminder> ReminderService::overdue(const std::string& userId, const Date& today) const {
    std::vector<Reminder> out;
    for (const auto& r : reminders_)
        if (r.userId == userId && r.status == "pending" && r.date < today) out.push_back(r);
    std::stable_sort(out.begin(), out.end(), [](const Reminder& a, const Reminder& b) { return a.date < b.date; });
    return out;
}

const CultivationPlan* ReminderService::plan(const std::string& id) const {
    for (const auto& p : plans_) if (p.id == id) return &p;
    return nullptr;
}

// ====================================================================== notifier
bool Notifier::enabled() {
    const char* v = std::getenv("SCRS_DESKTOP_NOTIFY");
    return v && std::string(v) == "1";
}

bool Notifier::desktop(const std::string& title, const std::string& body) {
    if (!enabled()) return false;
    std::vector<std::string> args;
#ifdef __APPLE__
    // Text is read from argv inside AppleScript, so it is never interpreted as code.
    args = {"osascript", "-e", "on run argv", "-e",
            "display notification (item 2 of argv) with title (item 1 of argv)", "-e", "end run", title, body};
#else
    args = {"notify-send", "--", title, body};
#endif
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    pid_t pid = 0;
    if (posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) != 0) return false;
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// ====================================================================== backup
BackupService::BackupService(std::string root, std::string backupDir) : root_(std::move(root)), dir_(std::move(backupDir)) {}

const std::vector<std::string>& BackupService::files() {
    static const std::vector<std::string> f = {
        "users.dat", "crops.dat", "history.dat", "favorites.dat",
        "data/app/marketplace.json", "data/app/reminders.json", "data/app/market_prices.json",
        "data/app/saved_plans.json",
        "data/agriculture/crop_profiles.json", "data/agriculture/fertilizer_guides.json",
        "data/agriculture/fertilizer_products.json", "data/agriculture/crop_diseases.json",
        "data/agriculture/dae_sources.json"};
    return f;
}

bool BackupService::create(std::string& name, std::string& error) const {
    try {
        std::time_t now = std::time(nullptr);
        std::tm local{};
        localtime_r(&now, &local);
        char stamp[32];
        std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
        name = stamp;
        fs::path base = fs::path(root_) / dir_;
        for (int i = 1; fs::exists(base / name); ++i) name = std::string(stamp) + "-" + std::to_string(i);
        fs::path target = base / name;
        fs::create_directories(target);
        json manifest{{"created", nowStamp()}, {"files", json::array()}};
        for (const auto& f : files()) {
            fs::path src = fs::path(root_) / f;
            if (!fs::exists(src)) continue;
            fs::create_directories((target / f).parent_path());
            fs::copy_file(src, target / f, fs::copy_options::overwrite_existing);
            manifest["files"].push_back({{"path", f}, {"bytes", fs::file_size(src)}});
        }
        JsonStore::save((target / "manifest.json").string(), manifest, true);
        fs::permissions(target, fs::perms::owner_all, fs::perm_options::replace);
        prune(30);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        Log::error("BackupService::create", error);
        return false;
    }
}

std::vector<std::string> BackupService::list() const {
    std::vector<std::string> out;
    std::error_code ec;
    fs::path base = fs::path(root_) / dir_;
    if (!fs::exists(base, ec)) return out;
    for (const auto& e : fs::directory_iterator(base, ec))
        if (e.is_directory() && fs::exists(e.path() / "manifest.json")) out.push_back(e.path().filename().string());
    std::sort(out.rbegin(), out.rend());
    return out;
}

bool BackupService::restore(const std::string& name, std::string& error) const {
    if (name.empty() || name.find('/') != std::string::npos || name.find("..") != std::string::npos) {
        error = "invalid backup name"; return false;
    }
    fs::path src = fs::path(root_) / dir_ / name;
    if (!fs::exists(src / "manifest.json")) { error = "backup not found"; return false; }
    std::string safety;
    if (!create(safety, error)) { error = "could not create safety backup: " + error; return false; }
    try {
        json manifest = JsonStore::load((src / "manifest.json").string(), json::object());
        for (const auto& f : manifest.value("files", json::array())) {
            const std::string rel = f.value("path", "");
            if (std::find(files().begin(), files().end(), rel) == files().end()) continue;  // allow-list only
            fs::path dst = fs::path(root_) / rel;
            if (dst.has_parent_path()) fs::create_directories(dst.parent_path());
            fs::copy_file(src / rel, dst, fs::copy_options::overwrite_existing);
        }
        Log::info("BackupService", "restored " + name + " (safety backup " + safety + ")");
        return true;
    } catch (const std::exception& e) {
        error = std::string(e.what()) + " - your previous data is in backup " + safety;
        Log::error("BackupService::restore", error);
        return false;
    }
}

void BackupService::prune(std::size_t keep) const {
    auto all = list();
    std::error_code ec;
    for (std::size_t i = keep; i < all.size(); ++i) fs::remove_all(fs::path(root_) / dir_ / all[i], ec);
}

} // namespace scrs

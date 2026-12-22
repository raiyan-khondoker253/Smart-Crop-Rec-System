// Builds compact, quality-labelled context from the platform modules for the
// existing AI agriculture assistant (AIService).
#ifndef SCRS_PLATFORM_AI_CONTEXT_H
#define SCRS_PLATFORM_AI_CONTEXT_H

#include <string>

#include "../modules/Market.h"
#include "../modules/Reminders.h"

namespace scrs {

class PlatformAIContext {
public:
    PlatformAIContext(const KnowledgeBase& kb, const MarketPriceService& prices, const Marketplace& market,
                      const ReminderService& reminders)
        : kb_(kb), prices_(prices), market_(market), reminders_(reminders) {}

    // userId may be empty (admin/test). Output is bounded in size.
    std::string build(const std::string& userId, const std::string& question) const;

private:
    const KnowledgeBase& kb_;
    const MarketPriceService& prices_;
    const Marketplace& market_;
    const ReminderService& reminders_;
};

} // namespace scrs

#endif

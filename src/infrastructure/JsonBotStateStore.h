#pragma once

#include <filesystem>

#include "IBotStateStore.h"

namespace childmonitor::infrastructure {

/// Stores the last scheduled report date in `bot-state.json`.
/// Writes use a temp file + MoveFileEx(MOVEFILE_REPLACE_EXISTING) (atomic rewrite).
class JsonBotStateStore final : public domain::IBotStateStore {
public:
    explicit JsonBotStateStore(std::filesystem::path file);

    std::optional<std::chrono::year_month_day> lastScheduledReportDate() const override;
    void setLastScheduledReportDate(std::chrono::year_month_day date) override;

private:
    std::filesystem::path file_;
};

} // namespace childmonitor::infrastructure

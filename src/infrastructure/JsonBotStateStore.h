#pragma once

#include <filesystem>

#include "IBotStateStore.h"

namespace childmonitor::infrastructure {

/// Stores the last scheduled report mark in `bot-state.json` as
/// `{"lastScheduledReport":{"reportDate":"YYYY-MM-DD","slotTime":"HH:MM"}}`
/// (a legacy date-only file is still read).
/// Writes use a temp file + MoveFileEx(MOVEFILE_REPLACE_EXISTING) (atomic rewrite).
class JsonBotStateStore final : public domain::IBotStateStore {
public:
    explicit JsonBotStateStore(std::filesystem::path file);

    std::optional<domain::ScheduledReportMark> lastScheduledReport() const override;
    void setLastScheduledReport(const domain::ScheduledReportMark& mark) override;

private:
    std::filesystem::path file_;
};

} // namespace childmonitor::infrastructure

#pragma once

#include <chrono>
#include <optional>

namespace childmonitor::domain {

/// Remembers the local date of the last scheduled report that was delivered.
class IBotStateStore {
public:
    virtual ~IBotStateStore() = default;

    /// Local date of the last sent scheduled report, or std::nullopt if unknown.
    virtual std::optional<std::chrono::year_month_day> lastScheduledReportDate() const = 0;

    /// Persists the local date of the last sent scheduled report.
    virtual void setLastScheduledReportDate(std::chrono::year_month_day date) = 0;
};

} // namespace childmonitor::domain

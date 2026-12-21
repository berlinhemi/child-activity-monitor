#pragma once

#include <optional>

#include "ScheduledReportMark.h"

namespace childmonitor::domain {

/// Remembers the last scheduled report that was delivered.
class IBotStateStore {
public:
    virtual ~IBotStateStore() = default;

    /// Mark of the last sent scheduled report, or std::nullopt if unknown.
    virtual std::optional<ScheduledReportMark> lastScheduledReport() const = 0;

    /// Persists the mark of the last sent scheduled report.
    virtual void setLastScheduledReport(const ScheduledReportMark& mark) = 0;
};

} // namespace childmonitor::domain


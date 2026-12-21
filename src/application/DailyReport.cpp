#include "DailyReport.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace childmonitor::application {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

std::chrono::year_month_day utcDate(TimePoint timePoint) {
    return std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(timePoint)};
}

std::string formatDate(std::chrono::year_month_day date) {
    char buffer[16];
    const int written =
        std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", static_cast<int>(date.year()),
                      static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()));
    if (written <= 0 || written >= static_cast<int>(sizeof(buffer))) {
        return {};
    }
    return std::string(buffer, static_cast<std::size_t>(written));
}

bool startsOnPeriod(domain::SessionEvent event) {
    return event == domain::SessionEvent::Boot || event == domain::SessionEvent::Resume;
}

bool endsOnPeriod(domain::SessionEvent event) {
    return event == domain::SessionEvent::Shutdown || event == domain::SessionEvent::Sleep;
}

const char* sessionEventLabel(domain::SessionEvent event) {
    switch (event) {
    case domain::SessionEvent::Boot:
        return "Загрузка";
    case domain::SessionEvent::Shutdown:
        return "Выключение";
    case domain::SessionEvent::Sleep:
        return "Сон";
    case domain::SessionEvent::Resume:
        return "Пробуждение";
    }
    return "Событие";
}

/// Sums on-periods (Boot/Resume .. Shutdown/Sleep) clipped to [fromUtc, toUtc).
std::chrono::seconds totalOnTime(const std::vector<domain::Session>& sortedSessions,
                                 TimePoint fromUtc, TimePoint toUtc, TimePoint now) {
    std::chrono::milliseconds total{0};
    bool on = false;
    TimePoint start{};

    const auto close = [&](TimePoint end) {
        const TimePoint clippedStart = std::max(start, fromUtc);
        const TimePoint clippedEnd = std::min(end, toUtc);
        if (clippedEnd > clippedStart) {
            total += std::chrono::duration_cast<std::chrono::milliseconds>(clippedEnd - clippedStart);
        }
    };

    for (const auto& session : sortedSessions) {
        if (startsOnPeriod(session.event)) {
            if (!on) {
                on = true;
                start = session.timestamp;
            }
        } else if (endsOnPeriod(session.event)) {
            if (on) {
                close(session.timestamp);
                on = false;
            }
        }
    }
    if (on) {
        close(now);
    }
    return std::chrono::duration_cast<std::chrono::seconds>(total);
}

/// Appends the "По часам:" section: `ЧЧ-ЧЧ  app — time; app — time` (top apps).
void appendHourlySection(std::string& text, const DailyReport& report,
                         const std::function<std::string(TimePoint)>& formatClock,
                         std::size_t topApps) {
    text += "По часам:\n";
    if (report.hours.empty()) {
        text += "  (нет активности)\n";
        return;
    }
    for (const auto& hour : report.hours) {
        const std::string from = formatClock(hour.hourStartUtc).substr(0, 2);
        const std::string to = formatClock(hour.hourEndUtc).substr(0, 2);
        text += "  " + from + "-" + to;
        const std::size_t shown = std::min<std::size_t>(topApps, hour.activity.processes.size());
        for (std::size_t i = 0; i < shown; ++i) {
            const auto& usage = hour.activity.processes[i];
            text += (i == 0 ? "  " : "; ");
            text += usage.exeName + " — " + formatDuration(usage.total);
        }
        text += "\n";
    }
}

} // namespace

DailyReport buildDailyReport(domain::IStorage& storage,
                             std::chrono::year_month_day localDate, TimePoint fromUtc,
                             TimePoint toUtc, TimePoint now,
                             const std::vector<HourSlot>& hourSlots) {
    DailyReport report;
    report.date = localDate;
    if (toUtc <= fromUtc) {
        return report;
    }

    // Files are named by the UTC date of the interval start, so an interval that
    // overlaps fromUtc may live in the previous UTC day's file.
    std::vector<std::chrono::year_month_day> dates;
    const auto addDate = [&dates](std::chrono::year_month_day date) {
        if (std::find(dates.begin(), dates.end(), date) == dates.end()) {
            dates.push_back(date);
        }
    };
    addDate(utcDate(fromUtc - std::chrono::milliseconds{1}));
    addDate(utcDate(fromUtc));
    addDate(utcDate(toUtc - std::chrono::milliseconds{1}));
    std::sort(dates.begin(), dates.end());

    std::vector<domain::ActivityInterval> intervals;
    for (const auto& date : dates) {
        const auto loaded = storage.loadActivityIntervals(date);
        intervals.insert(intervals.end(), loaded.begin(), loaded.end());
    }
    report.activity = summarizeActivity(intervals, fromUtc, toUtc);

    for (const auto& slot : hourSlots) {
        if (slot.endUtc <= slot.startUtc) {
            continue;
        }
        ActivitySummary hourSummary = summarizeActivity(intervals, slot.startUtc, slot.endUtc);
        if (hourSummary.totalActive > std::chrono::seconds::zero()) {
            report.hours.push_back(
                HourActivity{slot.startUtc, slot.endUtc, std::move(hourSummary)});
        }
    }

    std::vector<domain::Session> sessions = storage.loadSessions();
    std::stable_sort(sessions.begin(), sessions.end(),
                     [](const domain::Session& left, const domain::Session& right) {
                         return left.timestamp < right.timestamp;
                     });
    report.totalOn = totalOnTime(sessions, fromUtc, toUtc, now);
    for (const auto& session : sessions) {
        if (session.timestamp >= fromUtc && session.timestamp < toUtc) {
            report.sessions.push_back(session);
        }
    }
    return report;
}

std::string formatDuration(std::chrono::seconds duration) {
    if (duration < std::chrono::seconds::zero()) {
        duration = std::chrono::seconds::zero();
    }
    const auto hours = std::chrono::duration_cast<std::chrono::hours>(duration);
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(duration - hours);
    const std::chrono::seconds seconds = duration - hours - minutes;

    char buffer[64];
    const long long h = hours.count();
    const long long m = minutes.count();
    const long long s = seconds.count();
    int written = 0;
    if (h > 0 && m > 0) {
        written = std::snprintf(buffer, sizeof(buffer), "%lld ч %lld мин", h, m);
    } else if (h > 0) {
        written = std::snprintf(buffer, sizeof(buffer), "%lld ч", h);
    } else if (m > 0) {
        written = std::snprintf(buffer, sizeof(buffer), "%lld мин", m);
    } else if (s > 0) {
        written = std::snprintf(buffer, sizeof(buffer), "%lld сек", s);
    } else {
        written = std::snprintf(buffer, sizeof(buffer), "0 мин");
    }
    if (written <= 0 || written >= static_cast<int>(sizeof(buffer))) {
        return {};
    }
    return std::string(buffer, static_cast<std::size_t>(written));
}

std::string formatDailyReport(
    const DailyReport& report,
    const std::function<std::string(TimePoint)>& formatClock) {
    std::string text;
    text += "Отчёт за " + formatDate(report.date) + "\n";
    text += "Компьютер включён: " + formatDuration(report.totalOn) + "\n";
    text += "Активное время: " + formatDuration(report.activity.totalActive) + "\n";
    if (report.activity.processes.empty()) {
        text += "  (нет данных)\n";
    } else {
        for (const auto& usage : report.activity.processes) {
            text += "  " + usage.exeName + " — " + formatDuration(usage.total) + "\n";
        }
    }
    if (!report.hours.empty()) {
        appendHourlySection(text, report, formatClock, 3);
    }
    text += "Сессии:\n";
    if (report.sessions.empty()) {
        text += "  (нет событий)\n";
    } else {
        for (const auto& session : report.sessions) {
            text += "  " + formatClock(session.timestamp) + "  " +
                    sessionEventLabel(session.event) + "\n";
        }
    }
    return text;
}

std::string formatHourlyReport(const DailyReport& report,
                               const std::function<std::string(TimePoint)>& formatClock,
                               std::size_t topApps) {
    std::string text = "Отчёт за " + formatDate(report.date) + "\n";
    appendHourlySection(text, report, formatClock, topApps);
    return text;
}

} // namespace childmonitor::application
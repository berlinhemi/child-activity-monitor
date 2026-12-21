#include "JsonBotStateStore.h"

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>

#include <nlohmann/json.hpp>

namespace childmonitor::infrastructure {
namespace {

using json = nlohmann::json;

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

std::optional<std::chrono::year_month_day> parseDate(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return std::nullopt;
    }
    int parts[3] = {0, 0, 0};
    const std::size_t starts[3] = {0, 5, 8};
    const std::size_t counts[3] = {4, 2, 2};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < counts[i]; ++j) {
            const char ch = text[starts[i] + j];
            if (ch < '0' || ch > '9') {
                return std::nullopt;
            }
            parts[i] = parts[i] * 10 + (ch - '0');
        }
    }
    const std::chrono::year_month_day date{
        std::chrono::year{parts[0]} /
        std::chrono::month{static_cast<unsigned>(parts[1])} /
        std::chrono::day{static_cast<unsigned>(parts[2])}};
    if (!date.ok()) {
        return std::nullopt;
    }
    return date;
}

std::string formatSlotTime(std::chrono::seconds slotTime) {
    const auto total = slotTime.count();
    const long long clamped = total < 0 ? 0 : total;
    const long long hours = clamped / 3600;
    const long long minutes = (clamped % 3600) / 60;
    char buffer[8];
    const int written = std::snprintf(buffer, sizeof(buffer), "%02lld:%02lld", hours, minutes);
    if (written <= 0 || written >= static_cast<int>(sizeof(buffer))) {
        return {};
    }
    return std::string(buffer, static_cast<std::size_t>(written));
}

std::optional<std::chrono::seconds> parseSlotTime(const std::string& text) {
    if (text.size() != 5 || text[2] != ':') {
        return std::nullopt;
    }
    for (const std::size_t index : {0u, 1u, 3u, 4u}) {
        if (text[index] < '0' || text[index] > '9') {
            return std::nullopt;
        }
    }
    const int hours = (text[0] - '0') * 10 + (text[1] - '0');
    const int minutes = (text[3] - '0') * 10 + (text[4] - '0');
    if (hours > 23 || minutes > 59) {
        return std::nullopt;
    }
    return std::chrono::hours{hours} + std::chrono::minutes{minutes};
}

// A legacy state file only stored the date: treat the whole day as sent.
constexpr std::chrono::seconds kEndOfDaySlot{23 * 3600 + 59 * 60 + 59};

} // namespace

JsonBotStateStore::JsonBotStateStore(std::filesystem::path file) : file_(std::move(file)) {}

std::optional<domain::ScheduledReportMark> JsonBotStateStore::lastScheduledReport() const {
    std::ifstream in(file_, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const json parsed = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::nullopt;
    }
    const auto markIt = parsed.find("lastScheduledReport");
    if (markIt != parsed.end() && markIt->is_object()) {
        const auto dateIt = markIt->find("reportDate");
        const auto slotIt = markIt->find("slotTime");
        if (dateIt != markIt->end() && dateIt->is_string() && slotIt != markIt->end() &&
            slotIt->is_string()) {
            const auto date = parseDate(dateIt->get<std::string>());
            const auto slot = parseSlotTime(slotIt->get<std::string>());
            if (date && slot) {
                return domain::ScheduledReportMark{*date, *slot};
            }
        }
    }
    const auto legacyIt = parsed.find("lastScheduledReportDate");
    if (legacyIt != parsed.end() && legacyIt->is_string()) {
        if (const auto date = parseDate(legacyIt->get<std::string>())) {
            return domain::ScheduledReportMark{*date, kEndOfDaySlot};
        }
    }
    return std::nullopt;
}

void JsonBotStateStore::setLastScheduledReport(const domain::ScheduledReportMark& mark) {
    const std::string text =
        json{{"lastScheduledReport",
              {{"reportDate", formatDate(mark.reportDate)},
               {"slotTime", formatSlotTime(mark.slotTime)}}}}
            .dump(-1, ' ', false, json::error_handler_t::replace);

    std::error_code error;
    if (!file_.parent_path().empty()) {
        std::filesystem::create_directories(file_.parent_path(), error);
    }
    std::filesystem::path temp = file_;
    temp += L".tmp";

    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return;
        }
        out << text << '\n';
        out.flush();
        if (!out.good()) {
            return;
        }
    }
    ::MoveFileExW(temp.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING);
}

} // namespace childmonitor::infrastructure

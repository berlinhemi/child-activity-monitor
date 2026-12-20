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

} // namespace

JsonBotStateStore::JsonBotStateStore(std::filesystem::path file) : file_(std::move(file)) {}

std::optional<std::chrono::year_month_day> JsonBotStateStore::lastScheduledReportDate() const {
    std::ifstream in(file_, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const json parsed = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::nullopt;
    }
    const auto it = parsed.find("lastScheduledReportDate");
    if (it == parsed.end() || !it->is_string()) {
        return std::nullopt;
    }
    return parseDate(it->get<std::string>());
}

void JsonBotStateStore::setLastScheduledReportDate(std::chrono::year_month_day date) {
    const std::string text =
        json{{"lastScheduledReportDate", formatDate(date)}}.dump(-1, ' ', false,
                                                                 json::error_handler_t::replace);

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

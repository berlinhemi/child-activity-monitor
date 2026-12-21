#include "JsonlStorage.h"

#include <windows.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

namespace childmonitor::infrastructure {
namespace {

using json = nlohmann::json;

// Timestamps are stored as ISO-8601 UTC strings: "YYYY-MM-DDTHH:MM:SS.mmmZ".
std::string formatUtc(std::chrono::system_clock::time_point timePoint) {
    const auto total = std::chrono::floor<std::chrono::milliseconds>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            timePoint.time_since_epoch()));
    const auto secondsPart = std::chrono::floor<std::chrono::seconds>(total);
    const auto millis = static_cast<int>((total - secondsPart).count());

    const std::time_t seconds =
        std::chrono::system_clock::to_time_t(std::chrono::system_clock::time_point{secondsPart});
    std::tm utc{};
    if (gmtime_s(&utc, &seconds) != 0) {
        return {};
    }

    char buffer[32];
    const int written = std::snprintf(
        buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", utc.tm_year + 1900,
        utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec, millis);
    if (written <= 0 || written >= static_cast<int>(sizeof(buffer))) {
        return {};
    }
    return std::string(buffer, static_cast<std::size_t>(written));
}

bool readDigits(std::string_view text, std::size_t& pos, std::size_t count, int& value) {
    if (pos + count > text.size()) {
        return false;
    }
    int result = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const char ch = text[pos + i];
        if (ch < '0' || ch > '9') {
            return false;
        }
        result = result * 10 + (ch - '0');
    }
    pos += count;
    value = result;
    return true;
}

bool readChar(std::string_view text, std::size_t& pos, char expected) {
    if (pos >= text.size() || text[pos] != expected) {
        return false;
    }
    ++pos;
    return true;
}

std::optional<std::chrono::system_clock::time_point> parseUtc(std::string_view text) {
    std::size_t pos = 0;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int millis = 0;
    const bool wellFormed = readDigits(text, pos, 4, year) && readChar(text, pos, '-') &&
                            readDigits(text, pos, 2, month) && readChar(text, pos, '-') &&
                            readDigits(text, pos, 2, day) && readChar(text, pos, 'T') &&
                            readDigits(text, pos, 2, hour) && readChar(text, pos, ':') &&
                            readDigits(text, pos, 2, minute) && readChar(text, pos, ':') &&
                            readDigits(text, pos, 2, second) && readChar(text, pos, '.') &&
                            readDigits(text, pos, 3, millis) && readChar(text, pos, 'Z') &&
                            pos == text.size();
    if (!wellFormed) {
        return std::nullopt;
    }
    if (hour > 23 || minute > 59 || second > 59 ||
        !std::chrono::year_month_day{std::chrono::year{year} / std::chrono::month{static_cast<unsigned>(month)} /
                                     std::chrono::day{static_cast<unsigned>(day)}}
             .ok()) {
        return std::nullopt;
    }

    std::tm utc{};
    utc.tm_year = year - 1900;
    utc.tm_mon = month - 1;
    utc.tm_mday = day;
    utc.tm_hour = hour;
    utc.tm_min = minute;
    utc.tm_sec = second;
    const std::time_t seconds = _mkgmtime(&utc);
    if (seconds == static_cast<std::time_t>(-1)) {
        return std::nullopt;
    }
    return std::chrono::system_clock::from_time_t(seconds) +
           std::chrono::milliseconds{millis};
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

std::chrono::year_month_day utcDate(std::chrono::system_clock::time_point timePoint) {
    const auto day = std::chrono::floor<std::chrono::days>(timePoint);
    return std::chrono::year_month_day{day};
}

// Parses "activity-YYYY-MM-DD.jsonl"; returns std::nullopt for other names.
std::optional<std::chrono::year_month_day> parseActivityFileName(const std::string& name) {
    constexpr std::string_view kPrefix = "activity-";
    constexpr std::string_view kSuffix = ".jsonl";
    constexpr std::size_t kDateLength = 10;
    if (name.size() != kPrefix.size() + kDateLength + kSuffix.size() ||
        name.compare(0, kPrefix.size(), kPrefix) != 0 ||
        name.compare(name.size() - kSuffix.size(), kSuffix.size(), kSuffix) != 0) {
        return std::nullopt;
    }
    const std::string_view dateText(name.data() + kPrefix.size(), kDateLength);
    if (dateText[4] != '-' || dateText[7] != '-') {
        return std::nullopt;
    }
    int parts[3] = {0, 0, 0};
    const std::size_t starts[3] = {0, 5, 8};
    const std::size_t counts[3] = {4, 2, 2};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < counts[i]; ++j) {
            const char ch = dateText[starts[i] + j];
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

const char* sessionEventToString(domain::SessionEvent event) {
    switch (event) {
    case domain::SessionEvent::Boot:
        return "Boot";
    case domain::SessionEvent::Shutdown:
        return "Shutdown";
    case domain::SessionEvent::Sleep:
        return "Sleep";
    case domain::SessionEvent::Resume:
        return "Resume";
    }
    return "Unknown";
}

std::optional<domain::SessionEvent> sessionEventFromString(std::string_view text) {
    if (text == "Boot") {
        return domain::SessionEvent::Boot;
    }
    if (text == "Shutdown") {
        return domain::SessionEvent::Shutdown;
    }
    if (text == "Sleep") {
        return domain::SessionEvent::Sleep;
    }
    if (text == "Resume") {
        return domain::SessionEvent::Resume;
    }
    return std::nullopt;
}

json intervalToJson(const domain::ActivityInterval& interval) {
    return json{
        {"start", formatUtc(interval.start)},
        {"end", formatUtc(interval.end)},
        {"pid", interval.process.pid},
        {"exeName", interval.process.exeName},
        {"windowTitle", interval.process.windowTitle},
    };
}

std::optional<domain::ActivityInterval> intervalFromJson(const json& object) {
    if (!object.is_object()) {
        return std::nullopt;
    }
    try {
        const auto start = parseUtc(object.at("start").get<std::string>());
        const auto end = parseUtc(object.at("end").get<std::string>());
        if (!start || !end) {
            return std::nullopt;
        }
        domain::ActivityInterval interval;
        interval.start = *start;
        interval.end = *end;
        interval.process.pid = object.at("pid").get<std::uint32_t>();
        interval.process.exeName = object.at("exeName").get<std::string>();
        interval.process.windowTitle = object.at("windowTitle").get<std::string>();
        return interval;
    } catch (const json::exception&) {
        return std::nullopt;
    }
}

json sessionToJson(const domain::Session& session) {
    return json{
        {"timestamp", formatUtc(session.timestamp)},
        {"event", sessionEventToString(session.event)},
    };
}

std::optional<domain::Session> sessionFromJson(const json& object) {
    if (!object.is_object()) {
        return std::nullopt;
    }
    try {
        const auto timestamp = parseUtc(object.at("timestamp").get<std::string>());
        const auto event = sessionEventFromString(object.at("event").get<std::string>());
        if (!timestamp || !event) {
            return std::nullopt;
        }
        domain::Session session;
        session.timestamp = *timestamp;
        session.event = *event;
        return session;
    } catch (const json::exception&) {
        return std::nullopt;
    }
}

// Appends one complete line to the file: the whole line goes out in a single write.
void appendLine(const std::filesystem::path& file, const std::string& line) {
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) {
        return;
    }
    out << line << '\n';
    out.flush();
}

// Reads all non-empty lines; malformed or schema-invalid lines are skipped
// (a crash during append may leave a truncated last line).
template <typename T, typename Parser>
std::vector<T> readLines(const std::filesystem::path& file, Parser parse) {
    std::vector<T> result;
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return result;
    }
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        const json parsed = json::parse(line, nullptr, /*allow_exceptions=*/false);
        if (parsed.is_discarded()) {
            continue;
        }
        if (auto item = parse(parsed)) {
            result.push_back(std::move(*item));
        }
    }
    return result;
}

void dumpLine(const std::filesystem::path& file, const json& object) {
    // Replace invalid UTF-8 instead of throwing on odd window titles.
    appendLine(file, object.dump(-1, ' ', false, json::error_handler_t::replace));
}

} // namespace

JsonlStorage::JsonlStorage(std::filesystem::path dataDir) : dataDir_(std::move(dataDir)) {
    if (!dataDir_.empty()) {
        std::error_code error;
        std::filesystem::create_directories(dataDir_, error);
    }
}

void JsonlStorage::appendActivityInterval(const domain::ActivityInterval& interval) {
    const std::filesystem::path file =
        dataDir_ / ("activity-" + formatDate(utcDate(interval.start)) + ".jsonl");
    dumpLine(file, intervalToJson(interval));
}

std::vector<domain::ActivityInterval> JsonlStorage::loadActivityIntervals(
    std::chrono::year_month_day date) const {
    const std::filesystem::path file = dataDir_ / ("activity-" + formatDate(date) + ".jsonl");
    return readLines<domain::ActivityInterval>(file, intervalFromJson);
}

void JsonlStorage::appendSession(const domain::Session& session) {
    dumpLine(dataDir_ / "sessions.jsonl", sessionToJson(session));
}

std::vector<domain::Session> JsonlStorage::loadSessions() const {
    return readLines<domain::Session>(dataDir_ / "sessions.jsonl", sessionFromJson);
}

void JsonlStorage::pruneBefore(std::chrono::system_clock::time_point cutoffUtc) {
    if (dataDir_.empty()) {
        return;
    }
    const std::chrono::year_month_day cutoffDate = utcDate(cutoffUtc);

    std::error_code dirError;
    for (const auto& entry : std::filesystem::directory_iterator(dataDir_, dirError)) {
        if (dirError) {
            break;
        }
        std::error_code entryError;
        if (!entry.is_regular_file(entryError) || entryError) {
            continue;
        }
        const auto fileDate = parseActivityFileName(entry.path().filename().string());
        if (fileDate && *fileDate < cutoffDate) {
            std::error_code removeError;
            std::filesystem::remove(entry.path(), removeError);
        }
    }

    const std::filesystem::path sessionsFile = dataDir_ / "sessions.jsonl";
    const std::vector<domain::Session> sessions =
        readLines<domain::Session>(sessionsFile, sessionFromJson);
    if (sessions.empty()) {
        return;
    }
    std::vector<domain::Session> kept;
    kept.reserve(sessions.size());
    for (const auto& session : sessions) {
        if (session.timestamp >= cutoffUtc) {
            kept.push_back(session);
        }
    }
    if (kept.size() == sessions.size()) {
        return;
    }

    // Full rewrite of sessions.jsonl: temp file + atomic replace.
    std::filesystem::path temp = sessionsFile;
    temp += L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return;
        }
        for (const auto& session : kept) {
            out << sessionToJson(session).dump(-1, ' ', false, json::error_handler_t::replace)
                << '\n';
        }
        out.flush();
        if (!out.good()) {
            return;
        }
    }
    if (::MoveFileExW(temp.c_str(), sessionsFile.c_str(), MOVEFILE_REPLACE_EXISTING) == FALSE) {
        std::error_code removeError;
        std::filesystem::remove(temp, removeError);
    }
}

} // namespace childmonitor::infrastructure
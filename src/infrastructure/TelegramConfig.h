#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace childmonitor::infrastructure {

/// Configuration loaded from telegram.json.
struct TelegramConfig {
    std::string token;
    std::vector<std::string> allowedChatIds;
    /// Local time of day (seconds since midnight) for the daily report.
    std::chrono::seconds dailyReportTime{std::chrono::hours{21}};
};

/// Parses config from JSON text; `allowedChatIds` may be an array or a single
/// number/string. Returns std::nullopt when the text is not valid config.
std::optional<TelegramConfig> parseTelegramConfig(const std::string& jsonText);

/// Loads and validates `file`; returns std::nullopt when it is missing or invalid.
std::optional<TelegramConfig> loadTelegramConfig(const std::filesystem::path& file);

} // namespace childmonitor::infrastructure

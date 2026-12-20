#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace childmonitor::infrastructure {

/// Cloudflare Worker relay settings: requests go to `<url>/telegram/<method>`
/// with an `X-Relay-Secret` header; the bot token lives in the worker secrets.
struct TelegramRelay {
    std::string url;
    std::string secret;

    bool operator==(const TelegramRelay&) const = default;
};

/// Parsed relay URL: https://host[:port][/prefix].
struct RelayEndpoint {
    std::string host;
    int port = 443;
    /// "" or "/prefix" (no trailing slash).
    std::string basePath;

    bool operator==(const RelayEndpoint&) const = default;
};

/// Parses an https relay URL; rejects non-https, empty host, userinfo,
/// query/fragment and bad ports.
std::optional<RelayEndpoint> parseRelayUrl(const std::string& url);

/// Configuration loaded from telegram.json.
struct TelegramConfig {
    /// Bot token for direct api.telegram.org access; may be empty when `relay` is set.
    std::string token;
    std::vector<std::string> allowedChatIds;
    /// Local time of day (seconds since midnight) for the daily report.
    std::chrono::seconds dailyReportTime{std::chrono::hours{21}};
    /// When set, all Bot API requests go through this relay instead of api.telegram.org.
    std::optional<TelegramRelay> relay;
};

/// Parses config from JSON text; `allowedChatIds` may be an array or a single
/// number/string; either `token` or `relay` (or both) must be present.
/// Returns std::nullopt when the text is not valid config.
std::optional<TelegramConfig> parseTelegramConfig(const std::string& jsonText);

/// Loads and validates `file`; returns std::nullopt when it is missing or invalid.
std::optional<TelegramConfig> loadTelegramConfig(const std::filesystem::path& file);

} // namespace childmonitor::infrastructure

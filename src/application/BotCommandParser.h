#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace childmonitor::application {

enum class BotCommandKind {
    Help,
    Report,
};

struct BotCommand {
    BotCommandKind kind = BotCommandKind::Help;
    /// For Report: requested local date; std::nullopt means "today".
    std::optional<std::chrono::year_month_day> date;

    bool operator==(const BotCommand&) const = default;
};

/// Parses a bot message into a command; returns std::nullopt when the text is
/// not a recognized command. Accepts the optional "@botname" suffix
/// ("/report@my_bot 2026-12-19"). Commands are case-insensitive:
///   /help, /today (alias of /report), /report [YYYY-MM-DD].
std::optional<BotCommand> parseBotCommand(const std::string& text);

/// True when the trimmed text starts with '/', i.e. it looks like a command
/// even if parseBotCommand() did not recognize it.
bool looksLikeCommand(const std::string& text);

/// Help text replied to /help and unknown commands.
std::string botHelpText();

} // namespace childmonitor::application

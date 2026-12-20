#pragma once

#include <string>

namespace childmonitor::domain {

/// One incoming bot message (the subset of a Telegram update we use).
struct BotUpdate {
    long long updateId = 0;
    std::string chatId;
    std::string text;

    bool operator==(const BotUpdate&) const = default;
};

} // namespace childmonitor::domain

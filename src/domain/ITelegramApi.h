#pragma once

#include <string>
#include <vector>

#include "BotUpdate.h"

namespace childmonitor::domain {

/// Transport to a messenger bot (Telegram Bot API in infrastructure).
class ITelegramApi {
public:
    virtual ~ITelegramApi() = default;

    /// Sends a plain-text message to `chatId`; returns false on transport/API error.
    virtual bool sendMessage(const std::string& chatId, const std::string& text) = 0;

    /// Receives updates with update_id >= `offset` (long polling up to timeoutSeconds).
    /// Returns an empty list on timeout or transport/API error.
    virtual std::vector<BotUpdate> pollUpdates(long long offset, int timeoutSeconds) = 0;
};

} // namespace childmonitor::domain

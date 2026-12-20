#pragma once

#include <string>

#include "ITelegramApi.h"

namespace childmonitor::infrastructure {

/// Telegram Bot API client over WinHTTP (HTTPS via Schannel, no extra dependencies).
/// The token is only used to build request paths and is never logged.
class WinHttpTelegramApi final : public domain::ITelegramApi {
public:
    explicit WinHttpTelegramApi(std::string token);

    bool sendMessage(const std::string& chatId, const std::string& text) override;
    std::vector<domain::BotUpdate> pollUpdates(long long offset, int timeoutSeconds) override;

private:
    /// POST form-urlencoded to /bot<token>/<method>; returns the response body ("" on error).
    std::string postForm(const wchar_t* method, const std::string& formBody, int receiveTimeoutMs);

    std::string token_;
};

} // namespace childmonitor::infrastructure

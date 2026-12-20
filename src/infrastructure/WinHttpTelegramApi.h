#pragma once

#include <optional>
#include <string>

#include "ITelegramApi.h"
#include "TelegramConfig.h"

namespace childmonitor::infrastructure {

/// Telegram Bot API client over WinHTTP (HTTPS via Schannel, no extra dependencies).
/// Direct mode sends to `https://api.telegram.org/bot<token>/<method>`; relay mode
/// sends to `<relay.url>/telegram/<method>` with an `X-Relay-Secret` header and
/// the Cloudflare Worker forwards to Telegram using its own bot-token secret.
/// The token and relay secret are never logged.
class WinHttpTelegramApi final : public domain::ITelegramApi {
public:
    explicit WinHttpTelegramApi(std::string token);
    explicit WinHttpTelegramApi(TelegramRelay relay);

    bool sendMessage(const std::string& chatId, const std::string& text) override;
    std::vector<domain::BotUpdate> pollUpdates(long long offset, int timeoutSeconds) override;

private:
    /// POST form-urlencoded to the Telegram method; returns the response body ("" on error).
    std::string postForm(const wchar_t* method, const std::string& formBody, int receiveTimeoutMs);

    std::string token_;
    std::optional<TelegramRelay> relay_;
    std::optional<RelayEndpoint> relayEndpoint_;
};

} // namespace childmonitor::infrastructure

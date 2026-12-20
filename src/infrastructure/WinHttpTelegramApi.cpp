#include "WinHttpTelegramApi.h"

#include <windows.h>
#include <winhttp.h>

#include <string>

#include <nlohmann/json.hpp>

namespace childmonitor::infrastructure {
namespace {

using json = nlohmann::json;

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int size =
        ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(),
                          size);
    return result;
}

std::string urlEncode(const std::string& text) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size() * 3);
    for (const unsigned char ch : text) {
        const bool unreserved = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                                (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' ||
                                ch == '.' || ch == '~';
        if (unreserved) {
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('%');
            out.push_back(kHex[ch >> 4]);
            out.push_back(kHex[ch & 0x0F]);
        }
    }
    return out;
}

class WinHttpHandle {
public:
    explicit WinHttpHandle(HINTERNET handle) : handle_(handle) {}
    ~WinHttpHandle() {
        if (handle_ != nullptr) {
            ::WinHttpCloseHandle(handle_);
        }
    }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;

    HINTERNET get() const { return handle_; }

private:
    HINTERNET handle_ = nullptr;
};

bool readResponse(HINTERNET request, std::string& response) {
    for (;;) {
        DWORD available = 0;
        if (::WinHttpQueryDataAvailable(request, &available) == FALSE) {
            return false;
        }
        if (available == 0) {
            return true;
        }
        std::string chunk(static_cast<std::size_t>(available), '\0');
        DWORD read = 0;
        if (::WinHttpReadData(request, chunk.data(), available, &read) == FALSE) {
            return false;
        }
        response.append(chunk, 0, static_cast<std::size_t>(read));
    }
}

} // namespace

WinHttpTelegramApi::WinHttpTelegramApi(std::string token) : token_(std::move(token)) {}

WinHttpTelegramApi::WinHttpTelegramApi(TelegramRelay relay)
    : relay_(std::move(relay)), relayEndpoint_(parseRelayUrl(relay_->url)) {}

std::string WinHttpTelegramApi::postForm(const wchar_t* method, const std::string& formBody,
                                         int receiveTimeoutMs) {
    const bool useRelay = relay_.has_value();
    if (useRelay && !relayEndpoint_) {
        return {};
    }
    WinHttpHandle session(::WinHttpOpen(L"child-activity-monitor/1.0",
                                        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (session.get() == nullptr) {
        return {};
    }
    ::WinHttpSetTimeouts(session.get(), 15000, 15000, 15000, receiveTimeoutMs);

    const std::wstring host = useRelay ? widen(relayEndpoint_->host) : std::wstring(L"api.telegram.org");
    const INTERNET_PORT port = useRelay ? static_cast<INTERNET_PORT>(relayEndpoint_->port)
                                        : INTERNET_DEFAULT_HTTPS_PORT;
    WinHttpHandle connection(::WinHttpConnect(session.get(), host.c_str(), port, 0));
    if (connection.get() == nullptr) {
        return {};
    }

    const std::wstring path = useRelay
                                  ? widen(relayEndpoint_->basePath) + L"/telegram/" + method
                                  : L"/bot" + widen(token_) + L"/" + method;
    WinHttpHandle request(::WinHttpOpenRequest(connection.get(), L"POST", path.c_str(), nullptr,
                                               WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE));
    if (request.get() == nullptr) {
        return {};
    }

    std::wstring headers = L"Content-Type: application/x-www-form-urlencoded";
    if (useRelay) {
        headers += L"\r\nX-Relay-Secret: " + widen(relay_->secret);
    }
    BOOL ok = ::WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(-1),
                                   formBody.empty() ? WINHTTP_NO_REQUEST_DATA
                                                    : const_cast<char*>(formBody.data()),
                                   static_cast<DWORD>(formBody.size()),
                                   static_cast<DWORD>(formBody.size()), 0);
    if (ok != FALSE) {
        ok = ::WinHttpReceiveResponse(request.get(), nullptr);
    }
    std::string response;
    if (ok != FALSE) {
        readResponse(request.get(), response);
    }
    return response;
}

bool WinHttpTelegramApi::sendMessage(const std::string& chatId, const std::string& text) {
    const std::string body = "chat_id=" + urlEncode(chatId) + "&text=" + urlEncode(text);
    const std::string response = postForm(L"sendMessage", body, 30000);
    const json parsed = json::parse(response, nullptr, /*allow_exceptions=*/false);
    return !parsed.is_discarded() && parsed.is_object() && parsed.value("ok", false);
}

std::vector<domain::BotUpdate> WinHttpTelegramApi::pollUpdates(long long offset,
                                                               int timeoutSeconds) {
    std::vector<domain::BotUpdate> result;
    const std::string body = "offset=" + std::to_string(offset) +
                             "&timeout=" + std::to_string(timeoutSeconds) +
                             "&allowed_updates=%5B%22message%22%5D";
    const int receiveTimeoutMs = (timeoutSeconds > 0 ? timeoutSeconds * 1000 : 0) + 15000;
    const std::string response = postForm(L"getUpdates", body, receiveTimeoutMs);

    const json parsed = json::parse(response, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded() || !parsed.is_object() || !parsed.value("ok", false)) {
        return result;
    }
    const auto resultIt = parsed.find("result");
    if (resultIt == parsed.end() || !resultIt->is_array()) {
        return result;
    }
    for (const auto& item : *resultIt) {
        if (!item.is_object()) {
            continue;
        }
        const auto messageIt = item.find("message");
        if (messageIt == item.end() || !messageIt->is_object()) {
            continue;
        }
        const auto chatIt = messageIt->find("chat");
        const auto textIt = messageIt->find("text");
        if (chatIt == messageIt->end() || !chatIt->is_object() ||
            textIt == messageIt->end() || !textIt->is_string()) {
            continue;
        }
        const auto idIt = chatIt->find("id");
        if (idIt == chatIt->end() || !idIt->is_number_integer()) {
            continue;
        }
        domain::BotUpdate update;
        update.updateId = item.value("update_id", 0LL);
        update.chatId = std::to_string(idIt->get<long long>());
        update.text = textIt->get<std::string>();
        result.push_back(std::move(update));
    }
    return result;
}

} // namespace childmonitor::infrastructure

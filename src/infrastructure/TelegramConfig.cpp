#include "TelegramConfig.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <string_view>

#include <nlohmann/json.hpp>

namespace childmonitor::infrastructure {
namespace {

using json = nlohmann::json;

std::optional<std::chrono::seconds> parseTimeOfDay(const std::string& text) {
    if (text.size() != 5 || text[2] != ':') {
        return std::nullopt;
    }
    for (const std::size_t index : {0u, 1u, 3u, 4u}) {
        if (text[index] < '0' || text[index] > '9') {
            return std::nullopt;
        }
    }
    const int hours = (text[0] - '0') * 10 + (text[1] - '0');
    const int minutes = (text[3] - '0') * 10 + (text[4] - '0');
    if (hours > 23 || minutes > 59) {
        return std::nullopt;
    }
    return std::chrono::hours{hours} + std::chrono::minutes{minutes};
}

bool addChatId(TelegramConfig& config, const json& value) {
    if (value.is_number_integer()) {
        config.allowedChatIds.push_back(std::to_string(value.get<long long>()));
        return true;
    }
    if (value.is_number_unsigned()) {
        config.allowedChatIds.push_back(std::to_string(value.get<unsigned long long>()));
        return true;
    }
    if (value.is_string()) {
        const std::string id = value.get<std::string>();
        if (id.empty()) {
            return false;
        }
        config.allowedChatIds.push_back(id);
        return true;
    }
    return false;
}

} // namespace

std::optional<RelayEndpoint> parseRelayUrl(const std::string& url) {
    constexpr std::string_view kScheme = "https://";
    if (url.size() <= kScheme.size()) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < kScheme.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(url[i])) != kScheme[i]) {
            return std::nullopt;
        }
    }
    std::string_view rest(url);
    rest.remove_prefix(kScheme.size());
    if (rest.find_first_of("?#") != std::string_view::npos) {
        return std::nullopt;
    }

    const std::size_t slash = rest.find('/');
    const std::string_view authority = rest.substr(0, slash);
    const std::string_view path =
        (slash == std::string_view::npos) ? std::string_view{} : rest.substr(slash);
    if (authority.empty() || authority.find('@') != std::string_view::npos) {
        return std::nullopt;
    }

    RelayEndpoint endpoint;
    std::string_view host = authority;
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string_view::npos) {
        host = authority.substr(0, colon);
        const std::string_view portText = authority.substr(colon + 1);
        if (portText.empty() || portText.size() > 5) {
            return std::nullopt;
        }
        int port = 0;
        for (const char ch : portText) {
            if (ch < '0' || ch > '9') {
                return std::nullopt;
            }
            port = port * 10 + (ch - '0');
        }
        if (port < 1 || port > 65535) {
            return std::nullopt;
        }
        endpoint.port = port;
    }
    if (host.empty()) {
        return std::nullopt;
    }
    for (const char ch : host) {
        const unsigned char code = static_cast<unsigned char>(ch);
        if (std::isalnum(code) == 0 && ch != '.' && ch != '-' && ch != '_') {
            return std::nullopt;
        }
    }
    endpoint.host = std::string(host);

    std::string basePath(path);
    while (!basePath.empty() && basePath.back() == '/') {
        basePath.pop_back();
    }
    endpoint.basePath = std::move(basePath);
    return endpoint;
}

std::optional<TelegramConfig> parseTelegramConfig(const std::string& jsonText) {
    const json parsed = json::parse(jsonText, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::nullopt;
    }

    TelegramConfig config;
    const auto relayIt = parsed.find("relay");
    if (relayIt != parsed.end()) {
        if (!relayIt->is_object()) {
            return std::nullopt;
        }
        const auto urlIt = relayIt->find("url");
        const auto secretIt = relayIt->find("secret");
        if (urlIt == relayIt->end() || !urlIt->is_string() || secretIt == relayIt->end() ||
            !secretIt->is_string()) {
            return std::nullopt;
        }
        TelegramRelay relay{urlIt->get<std::string>(), secretIt->get<std::string>()};
        if (relay.secret.empty() || !parseRelayUrl(relay.url)) {
            return std::nullopt;
        }
        config.relay = std::move(relay);
    }

    const auto tokenIt = parsed.find("token");
    if (tokenIt != parsed.end()) {
        if (!tokenIt->is_string()) {
            return std::nullopt;
        }
        config.token = tokenIt->get<std::string>();
    }
    if (!config.relay && config.token.empty()) {
        return std::nullopt;
    }

    const auto idsIt = parsed.find("allowedChatIds");
    if (idsIt == parsed.end()) {
        return std::nullopt;
    }
    if (idsIt->is_array()) {
        for (const auto& item : *idsIt) {
            if (!addChatId(config, item)) {
                return std::nullopt;
            }
        }
    } else if (!addChatId(config, *idsIt)) {
        return std::nullopt;
    }
    if (config.allowedChatIds.empty()) {
        return std::nullopt;
    }

    const auto timeIt = parsed.find("dailyReportTime");
    if (timeIt != parsed.end()) {
        if (!timeIt->is_string()) {
            return std::nullopt;
        }
        const auto time = parseTimeOfDay(timeIt->get<std::string>());
        if (!time) {
            return std::nullopt;
        }
        config.reportTimes = {*time};
    }

    const auto scheduleIt = parsed.find("schedule");
    if (scheduleIt != parsed.end()) {
        if (!scheduleIt->is_object()) {
            return std::nullopt;
        }
        const auto timesIt = scheduleIt->find("times");
        if (timesIt != scheduleIt->end()) {
            if (!timesIt->is_array() || timesIt->empty()) {
                return std::nullopt;
            }
            std::vector<std::chrono::seconds> times;
            times.reserve(timesIt->size());
            for (const auto& item : *timesIt) {
                if (!item.is_string()) {
                    return std::nullopt;
                }
                const auto time = parseTimeOfDay(item.get<std::string>());
                if (!time) {
                    return std::nullopt;
                }
                times.push_back(*time);
            }
            config.reportTimes = std::move(times);
        }
        const auto topIt = scheduleIt->find("topAppsPerHour");
        if (topIt != scheduleIt->end()) {
            if (!topIt->is_number_integer()) {
                return std::nullopt;
            }
            const long long value = topIt->get<long long>();
            if (value < 1 || value > 10) {
                return std::nullopt;
            }
            config.topAppsPerHour = static_cast<std::size_t>(value);
        }
    }

    std::sort(config.reportTimes.begin(), config.reportTimes.end());
    config.reportTimes.erase(std::unique(config.reportTimes.begin(), config.reportTimes.end()),
                             config.reportTimes.end());
    return config;
}

std::optional<TelegramConfig> loadTelegramConfig(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    return parseTelegramConfig(text);
}

} // namespace childmonitor::infrastructure

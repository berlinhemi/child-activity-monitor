#include "TelegramConfig.h"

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

std::optional<TelegramConfig> parseTelegramConfig(const std::string& jsonText) {
    const json parsed = json::parse(jsonText, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::nullopt;
    }

    TelegramConfig config;
    const auto tokenIt = parsed.find("token");
    if (tokenIt == parsed.end() || !tokenIt->is_string()) {
        return std::nullopt;
    }
    config.token = tokenIt->get<std::string>();
    if (config.token.empty()) {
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
        config.dailyReportTime = *time;
    }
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

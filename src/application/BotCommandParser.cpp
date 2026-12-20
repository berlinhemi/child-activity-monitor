#include "BotCommandParser.h"

#include <cctype>
#include <string_view>
#include <vector>

namespace childmonitor::application {
namespace {

std::string trim(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

std::vector<std::string> splitWords(const std::string& text) {
    std::vector<std::string> words;
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])) != 0) {
            ++pos;
        }
        const std::size_t start = pos;
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])) == 0) {
            ++pos;
        }
        if (pos > start) {
            words.push_back(text.substr(start, pos - start));
        }
    }
    return words;
}

std::string lower(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::optional<std::chrono::year_month_day> parseDate(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return std::nullopt;
    }
    int parts[3] = {0, 0, 0};
    const std::size_t starts[3] = {0, 5, 8};
    const std::size_t counts[3] = {4, 2, 2};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < counts[i]; ++j) {
            const char ch = text[starts[i] + j];
            if (ch < '0' || ch > '9') {
                return std::nullopt;
            }
            parts[i] = parts[i] * 10 + (ch - '0');
        }
    }
    const std::chrono::year_month_day date{
        std::chrono::year{parts[0]} /
        std::chrono::month{static_cast<unsigned>(parts[1])} /
        std::chrono::day{static_cast<unsigned>(parts[2])}};
    if (!date.ok()) {
        return std::nullopt;
    }
    return date;
}

} // namespace

std::optional<BotCommand> parseBotCommand(const std::string& text) {
    const std::vector<std::string> words = splitWords(trim(text));
    if (words.empty()) {
        return std::nullopt;
    }
    std::string name = words[0];
    if (name.empty() || name[0] != '/') {
        return std::nullopt;
    }
    const std::size_t at = name.find('@');
    if (at != std::string::npos) {
        name.erase(at);
    }
    name = lower(name);

    if (name == "/help") {
        return BotCommand{BotCommandKind::Help, std::nullopt};
    }
    if (name == "/today") {
        return BotCommand{BotCommandKind::Report, std::nullopt};
    }
    if (name == "/report") {
        if (words.size() < 2) {
            return BotCommand{BotCommandKind::Report, std::nullopt};
        }
        const auto date = parseDate(words[1]);
        if (!date) {
            return std::nullopt;
        }
        return BotCommand{BotCommandKind::Report, date};
    }
    return std::nullopt;
}

bool looksLikeCommand(const std::string& text) {
    const std::string trimmed = trim(text);
    return !trimmed.empty() && trimmed[0] == '/';
}

std::string botHelpText() {
    return "Команды:\n"
           "/report — отчёт за сегодня\n"
           "/report ГГГГ-ММ-ДД — отчёт за указанный день\n"
           "/help — эта справка\n";
}

} // namespace childmonitor::application

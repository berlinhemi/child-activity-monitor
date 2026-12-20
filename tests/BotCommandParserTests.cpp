#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "BotCommandParser.h"

namespace {

using namespace childmonitor::application;

TEST(BotCommandParserTest, ParsesReportWithoutDateAndTrimsWhitespace) {
    EXPECT_EQ(parseBotCommand("/report"), (BotCommand{BotCommandKind::Report, std::nullopt}));
    EXPECT_EQ(parseBotCommand("  /report  "), (BotCommand{BotCommandKind::Report, std::nullopt}));
    EXPECT_EQ(parseBotCommand("/today"), (BotCommand{BotCommandKind::Report, std::nullopt}));
}

TEST(BotCommandParserTest, ParsesReportWithDate) {
    const std::chrono::year_month_day date =
        std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
    EXPECT_EQ(parseBotCommand("/report 2026-12-19"), (BotCommand{BotCommandKind::Report, date}));
}

TEST(BotCommandParserTest, AcceptsBotSuffixAndAnyCase) {
    const std::chrono::year_month_day date =
        std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
    EXPECT_EQ(parseBotCommand("/report@my_bot 2026-12-19"),
              (BotCommand{BotCommandKind::Report, date}));
    EXPECT_EQ(parseBotCommand("/report@my_bot"), (BotCommand{BotCommandKind::Report, std::nullopt}));
    EXPECT_EQ(parseBotCommand("/HELP"), (BotCommand{BotCommandKind::Help, std::nullopt}));
}

TEST(BotCommandParserTest, ParsesHelp) {
    EXPECT_EQ(parseBotCommand("/help"), (BotCommand{BotCommandKind::Help, std::nullopt}));
    EXPECT_EQ(parseBotCommand("/help extra"), (BotCommand{BotCommandKind::Help, std::nullopt}));
}

TEST(BotCommandParserTest, RejectsUnknownCommandsAndPlainText) {
    EXPECT_FALSE(parseBotCommand("/foo").has_value());
    EXPECT_FALSE(parseBotCommand("/report 2026-13-40").has_value());
    EXPECT_FALSE(parseBotCommand("/report 19.12.2026").has_value());
    EXPECT_FALSE(parseBotCommand("просто текст").has_value());
    EXPECT_FALSE(parseBotCommand("").has_value());
    EXPECT_FALSE(parseBotCommand("   ").has_value());
}

TEST(BotCommandParserTest, DetectsCommandLikeText) {
    EXPECT_TRUE(looksLikeCommand("/foo"));
    EXPECT_TRUE(looksLikeCommand("  /bar baz"));
    EXPECT_FALSE(looksLikeCommand("foo"));
    EXPECT_FALSE(looksLikeCommand(""));
}

TEST(BotCommandParserTest, HelpTextMentionsCommands) {
    const std::string help = botHelpText();
    EXPECT_NE(help.find("/report"), std::string::npos);
    EXPECT_NE(help.find("/help"), std::string::npos);
}

} // namespace

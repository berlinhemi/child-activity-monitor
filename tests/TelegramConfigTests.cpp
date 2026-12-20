#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "TelegramConfig.h"

namespace {

using namespace childmonitor::infrastructure;

TEST(TelegramConfigTest, ParsesScalarChatIdAndTime) {
    const auto config = parseTelegramConfig(
        R"({"token":"123:abc","allowedChatIds":178380679,"dailyReportTime":"18:00"})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->token, "123:abc");
    EXPECT_EQ(config->allowedChatIds, (std::vector<std::string>{"178380679"}));
    EXPECT_EQ(config->dailyReportTime, std::chrono::hours{18});
}

TEST(TelegramConfigTest, ParsesArrayOfMixedChatIds) {
    const auto config = parseTelegramConfig(
        R"({"token":"t","allowedChatIds":[1,"-100123","42"],"dailyReportTime":"00:05"})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->allowedChatIds, (std::vector<std::string>{"1", "-100123", "42"}));
    EXPECT_EQ(config->dailyReportTime, std::chrono::seconds{300});
}

TEST(TelegramConfigTest, DefaultsDailyReportTimeWhenMissing) {
    const auto config = parseTelegramConfig(R"({"token":"t","allowedChatIds":[1]})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->dailyReportTime, std::chrono::hours{21});
}

TEST(TelegramConfigTest, RejectsInvalidConfigs) {
    EXPECT_FALSE(parseTelegramConfig("not json").has_value());
    EXPECT_FALSE(parseTelegramConfig("[]").has_value());
    EXPECT_FALSE(parseTelegramConfig(R"({"allowedChatIds":[1]})").has_value());
    EXPECT_FALSE(parseTelegramConfig(R"({"token":"","allowedChatIds":[1]})").has_value());
    EXPECT_FALSE(parseTelegramConfig(R"({"token":"t"})").has_value());
    EXPECT_FALSE(parseTelegramConfig(R"({"token":"t","allowedChatIds":[]})").has_value());
    EXPECT_FALSE(parseTelegramConfig(R"({"token":"t","allowedChatIds":[true]})").has_value());
    EXPECT_FALSE(
        parseTelegramConfig(R"({"token":"t","allowedChatIds":[1],"dailyReportTime":"25:00"})")
            .has_value());
    EXPECT_FALSE(
        parseTelegramConfig(R"({"token":"t","allowedChatIds":[1],"dailyReportTime":"9:00"})")
            .has_value());
    EXPECT_FALSE(
        parseTelegramConfig(R"({"token":"t","allowedChatIds":[1],"dailyReportTime":18})")
            .has_value());
}

TEST(TelegramConfigTest, LoadsFromFileAndMissingFileReturnsNullopt) {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "cam-telegram-config-test";
    std::error_code error;
    std::filesystem::remove_all(dir, error);
    std::filesystem::create_directories(dir, error);
    const std::filesystem::path file = dir / "telegram.json";
    {
        std::ofstream out(file, std::ios::binary);
        out << R"({"token":"t","allowedChatIds":7})";
    }

    const auto config = loadTelegramConfig(file);
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->allowedChatIds, (std::vector<std::string>{"7"}));

    std::filesystem::remove_all(dir, error);
    EXPECT_FALSE(loadTelegramConfig(file).has_value());
}

} // namespace

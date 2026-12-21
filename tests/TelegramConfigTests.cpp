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
    EXPECT_EQ(config->reportTimes, (std::vector<std::chrono::seconds>{std::chrono::hours{18}}));
}

TEST(TelegramConfigTest, ParsesArrayOfMixedChatIds) {
    const auto config = parseTelegramConfig(
        R"({"token":"t","allowedChatIds":[1,"-100123","42"],"dailyReportTime":"00:05"})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->allowedChatIds, (std::vector<std::string>{"1", "-100123", "42"}));
    EXPECT_EQ(config->reportTimes, (std::vector<std::chrono::seconds>{std::chrono::seconds{300}}));
}

TEST(TelegramConfigTest, DefaultsDailyReportTimeWhenMissing) {
    const auto config = parseTelegramConfig(R"({"token":"t","allowedChatIds":[1]})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->reportTimes, (std::vector<std::chrono::seconds>{std::chrono::hours{21}}));
    EXPECT_EQ(config->topAppsPerHour, 3u);
}

TEST(TelegramConfigTest, ParsesScheduleTimesSortedAndUnique) {
    const auto config = parseTelegramConfig(
        R"({"token":"t","allowedChatIds":[1],"schedule":{"times":["21:00","09:00","21:00"],"topAppsPerHour":5}})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->reportTimes,
              (std::vector<std::chrono::seconds>{std::chrono::hours{9}, std::chrono::hours{21}}));
    EXPECT_EQ(config->topAppsPerHour, 5u);
}

TEST(TelegramConfigTest, ScheduleTakesPrecedenceOverLegacyDailyTime) {
    const auto config = parseTelegramConfig(
        R"({"token":"t","allowedChatIds":[1],"dailyReportTime":"18:00","schedule":{"times":["07:30"]}})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->reportTimes,
              (std::vector<std::chrono::seconds>{std::chrono::hours{7} + std::chrono::minutes{30}}));
    EXPECT_EQ(config->topAppsPerHour, 3u);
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
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":"09:00"})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"times":[]}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"times":["9:00"]}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"times":["25:00"]}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"times":[9]}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"topAppsPerHour":0}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"topAppsPerHour":11}})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":"t","allowedChatIds":[1],"schedule":{"topAppsPerHour":"3"}})")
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

TEST(TelegramConfigTest, ParsesRelayConfigWithoutToken) {
    const auto config = parseTelegramConfig(
        R"({"relay":{"url":"https://cam-relay.user.workers.dev","secret":"s3cret"},"allowedChatIds":[1]})");
    ASSERT_TRUE(config.has_value());
    EXPECT_TRUE(config->token.empty());
    ASSERT_TRUE(config->relay.has_value());
    EXPECT_EQ(config->relay->url, "https://cam-relay.user.workers.dev");
    EXPECT_EQ(config->relay->secret, "s3cret");
    EXPECT_EQ(config->allowedChatIds, (std::vector<std::string>{"1"}));
}

TEST(TelegramConfigTest, RelayTakesPrecedenceButTokenStillAllowed) {
    const auto config = parseTelegramConfig(
        R"({"token":"t","relay":{"url":"https://example.com:8443/api","secret":"s"},"allowedChatIds":1})");
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->token, "t");
    ASSERT_TRUE(config->relay.has_value());
    EXPECT_EQ(config->relay->url, "https://example.com:8443/api");
}

TEST(TelegramConfigTest, RejectsInvalidRelayConfig) {
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":{"url":"http://example.com","secret":"s"},"allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":{"url":"https://","secret":"s"},"allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":{"url":"https://example.com","secret":""},"allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":{"url":"https://example.com"},"allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":{"secret":"s"},"allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"relay":"https://example.com","allowedChatIds":[1]})")
                     .has_value());
    EXPECT_FALSE(parseTelegramConfig(
                     R"({"token":123,"allowedChatIds":[1]})")
                     .has_value());
}

TEST(RelayUrlTest, ParsesHostPortAndBasePath) {
    EXPECT_EQ(parseRelayUrl("https://cam-relay.user.workers.dev"),
              (RelayEndpoint{"cam-relay.user.workers.dev", 443, ""}));
    EXPECT_EQ(parseRelayUrl("https://cam-relay.user.workers.dev/"),
              (RelayEndpoint{"cam-relay.user.workers.dev", 443, ""}));
    EXPECT_EQ(parseRelayUrl("https://example.com:8443/api/"),
              (RelayEndpoint{"example.com", 8443, "/api"}));
    EXPECT_EQ(parseRelayUrl("HTTPS://Example.COM/prefix/sub"),
              (RelayEndpoint{"Example.COM", 443, "/prefix/sub"}));
}

TEST(RelayUrlTest, RejectsInvalidUrls) {
    EXPECT_FALSE(parseRelayUrl("").has_value());
    EXPECT_FALSE(parseRelayUrl("https://").has_value());
    EXPECT_FALSE(parseRelayUrl("http://example.com").has_value());
    EXPECT_FALSE(parseRelayUrl("example.com").has_value());
    EXPECT_FALSE(parseRelayUrl("https://user@example.com").has_value());
    EXPECT_FALSE(parseRelayUrl("https://example.com?x=1").has_value());
    EXPECT_FALSE(parseRelayUrl("https://example.com#frag").has_value());
    EXPECT_FALSE(parseRelayUrl("https://example.com:0").has_value());
    EXPECT_FALSE(parseRelayUrl("https://example.com:70000").has_value());
    EXPECT_FALSE(parseRelayUrl("https://example.com:abc").has_value());
    EXPECT_FALSE(parseRelayUrl("https://:443").has_value());
    EXPECT_FALSE(parseRelayUrl("https://exa mple.com").has_value());
}

} // namespace

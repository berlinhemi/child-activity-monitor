#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>

#include <windows.h>

#include "JsonBotStateStore.h"

namespace {

using namespace childmonitor::domain;
using childmonitor::infrastructure::JsonBotStateStore;

class JsonBotStateStoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        static std::atomic<int> counter{0};
        dir_ = std::filesystem::temp_directory_path() /
               ("cam-bot-state-test-" + std::to_string(::GetCurrentProcessId()) + "-" +
                std::to_string(counter.fetch_add(1)));
        std::error_code error;
        std::filesystem::remove_all(dir_, error);
        std::filesystem::create_directories(dir_, error);
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(dir_, error);
    }

    void writeFile(const std::string& content) const {
        std::ofstream out(file_, std::ios::binary);
        out << content;
    }

    std::filesystem::path dir_;
    std::filesystem::path file_ = dir_ / "bot-state.json";
};

TEST_F(JsonBotStateStoreTest, RoundTripsScheduledReportMark) {
    JsonBotStateStore store(file_);
    EXPECT_FALSE(store.lastScheduledReport().has_value());

    const ScheduledReportMark mark{std::chrono::year{2026} / std::chrono::month{12} /
                                       std::chrono::day{19},
                                   std::chrono::hours{9} + std::chrono::minutes{30}};
    store.setLastScheduledReport(mark);

    const auto loaded = store.lastScheduledReport();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, mark);
    EXPECT_FALSE(std::filesystem::exists(dir_ / "bot-state.json.tmp"));
}

TEST_F(JsonBotStateStoreTest, ReadsLegacyDateOnlyFileAsWholeDaySent) {
    writeFile(R"({"lastScheduledReportDate":"2026-12-20"})");
    JsonBotStateStore store(file_);

    const auto loaded = store.lastScheduledReport();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->reportDate,
              std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{20});
    EXPECT_EQ(loaded->slotTime, std::chrono::seconds{23 * 3600 + 59 * 60 + 59});
}

TEST_F(JsonBotStateStoreTest, IgnoresMalformedOrIncompleteFiles) {
    writeFile("not json");
    JsonBotStateStore store(file_);
    EXPECT_FALSE(store.lastScheduledReport().has_value());

    writeFile(R"({"lastScheduledReport":{"reportDate":"2026-12-19"}})");
    EXPECT_FALSE(store.lastScheduledReport().has_value());

    writeFile(R"({"lastScheduledReport":{"reportDate":"2026-12-19","slotTime":"25:00"}})");
    EXPECT_FALSE(store.lastScheduledReport().has_value());

    writeFile(R"({"lastScheduledReportDate":"bad-date"})");
    EXPECT_FALSE(store.lastScheduledReport().has_value());
}

} // namespace

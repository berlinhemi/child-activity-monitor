#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

#include <windows.h>

#include "JsonlStorage.h"

namespace {

using namespace childmonitor::domain;
using childmonitor::infrastructure::JsonlStorage;

std::chrono::system_clock::time_point utcPoint(int year, unsigned month, unsigned day, int hour,
                                               int minute, int second, int millis = 0) {
    using namespace std::chrono;
    return sys_days{std::chrono::year{year} / std::chrono::month{month} /
                    std::chrono::day{day}} +
           hours{hour} + minutes{minute} + seconds{second} + milliseconds{millis};
}

std::string readWholeFile(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

class JsonlStorageTest : public ::testing::Test {
protected:
    void SetUp() override {
        static std::atomic<int> counter{0};
        dir_ = std::filesystem::temp_directory_path() /
               ("cam-jsonl-test-" + std::to_string(::GetCurrentProcessId()) + "-" +
                std::to_string(counter.fetch_add(1)));
        std::error_code error;
        std::filesystem::remove_all(dir_, error);
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(dir_, error);
    }

    std::filesystem::path dir_;
};

TEST_F(JsonlStorageTest, RoundTripsActivityIntervals) {
    JsonlStorage storage(dir_);

    const ActivityInterval first{utcPoint(2026, 12, 19, 10, 0, 0, 250),
                                 utcPoint(2026, 12, 19, 10, 5, 0, 500),
                                 ProcessInfo{1234, "notepad.exe", "Untitled - Notepad"}};
    const ActivityInterval second{utcPoint(2026, 12, 19, 10, 5, 0, 500),
                                  utcPoint(2026, 12, 19, 10, 7, 0, 0),
                                  ProcessInfo{1234, "notepad.exe", "Untitled - Notepad"}};

    storage.appendActivityInterval(first);
    storage.appendActivityInterval(second);

    const auto loaded =
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::December / 19);
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded[0], first);
    EXPECT_EQ(loaded[1], second);
}

TEST_F(JsonlStorageTest, WritesIsoUtcLineToDayFileOfIntervalStart) {
    JsonlStorage storage(dir_);

    // Spans midnight UTC: goes into the file of its start date.
    const ActivityInterval interval{utcPoint(2026, 12, 19, 23, 30, 0),
                                    utcPoint(2026, 12, 20, 0, 30, 0),
                                    ProcessInfo{42, "game.exe", "Game"}};
    storage.appendActivityInterval(interval);

    const std::filesystem::path dayFile = dir_ / "activity-2026-12-19.jsonl";
    ASSERT_TRUE(std::filesystem::exists(dayFile));
    const std::string content = readWholeFile(dayFile);
    EXPECT_NE(content.find("\"start\":\"2026-12-19T23:30:00.000Z\""), std::string::npos);
    EXPECT_NE(content.find("\"end\":\"2026-12-20T00:30:00.000Z\""), std::string::npos);
    EXPECT_NE(content.find("\"pid\":42"), std::string::npos);
    EXPECT_NE(content.find("\"exeName\":\"game.exe\""), std::string::npos);
    EXPECT_FALSE(std::filesystem::exists(dir_ / "activity-2026-12-20.jsonl"));

    // Another day has nothing.
    EXPECT_TRUE(storage
                    .loadActivityIntervals(std::chrono::year{2026} / std::chrono::December / 20)
                    .empty());
}

TEST_F(JsonlStorageTest, RoundTripsSessions) {
    JsonlStorage storage(dir_);

    const Session boot{utcPoint(2026, 12, 19, 8, 0, 0, 125), SessionEvent::Boot};
    const Session shutdown{utcPoint(2026, 12, 19, 21, 15, 30), SessionEvent::Shutdown};
    const Session sleep{utcPoint(2026, 12, 19, 22, 0, 0), SessionEvent::Sleep};
    const Session resume{utcPoint(2026, 12, 20, 7, 0, 0, 1), SessionEvent::Resume};

    for (const Session& session : {boot, shutdown, sleep, resume}) {
        storage.appendSession(session);
    }

    const auto loaded = storage.loadSessions();
    ASSERT_EQ(loaded.size(), 4u);
    EXPECT_EQ(loaded[0], boot);
    EXPECT_EQ(loaded[1], shutdown);
    EXPECT_EQ(loaded[2], sleep);
    EXPECT_EQ(loaded[3], resume);

    const std::string content = readWholeFile(dir_ / "sessions.jsonl");
    EXPECT_NE(content.find("\"event\":\"Boot\""), std::string::npos);
    EXPECT_NE(content.find("\"timestamp\":\"2026-12-19T08:00:00.125Z\""), std::string::npos);
}

TEST_F(JsonlStorageTest, PreservesUtf8WindowTitle) {
    JsonlStorage storage(dir_);

    // "Блокнот - Блокнот" in UTF-8.
    const std::string title = "\xD0\x91\xD0\xBB\xD0\xBE\xD0\xBA\xD0\xBD\xD0\xBE\xD1\x82 - "
                              "\xD0\x91\xD0\xBB\xD0\xBE\xD0\xBA\xD0\xBD\xD0\xBE\xD1\x82";
    const ActivityInterval interval{utcPoint(2026, 1, 2, 3, 4, 5),
                                    utcPoint(2026, 1, 2, 3, 4, 6),
                                    ProcessInfo{7, "notepad.exe", title}};
    storage.appendActivityInterval(interval);

    const auto loaded =
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::January / 2);
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded[0].process.windowTitle, title);
}

TEST_F(JsonlStorageTest, SkipsMalformedAndInvalidLines) {
    JsonlStorage storage(dir_);

    const std::filesystem::path dayFile = dir_ / "activity-2026-03-04.jsonl";
    {
        std::ofstream out(dayFile, std::ios::binary);
        out << "\n";
        out << "not a json at all\n";
        out << "{\"start\":\"2026-03-04T10:00:00.000Z\"}\n"; // missing fields
        out << "{\"start\":\"bad\",\"end\":\"bad\",\"pid\":1,\"exeName\":\"a\","
               "\"windowTitle\":\"b\"}\n";
        out << "{\"start\":\"2026-03-04T10:00:00.000Z\",\"end\":\"2026-03-04T10:01:00.000Z\","
               "\"pid\":5,\"exeName\":\"app.exe\",\"windowTitle\":\"ok\"}\n";
        out << "{\"start\":\"2026-03-04T10:01:00.000Z\",\"end\":\"2026-03-04T10:02:00.0"; // truncated
    }

    const auto loaded =
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::March / 4);
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded[0].process.exeName, "app.exe");
    EXPECT_EQ(loaded[0].start, utcPoint(2026, 3, 4, 10, 0, 0));
    EXPECT_EQ(loaded[0].end, utcPoint(2026, 3, 4, 10, 1, 0));

    // Same resilience for sessions.jsonl.
    {
        std::ofstream out(dir_ / "sessions.jsonl", std::ios::binary);
        out << "garbage\n";
        out << "{\"timestamp\":\"2026-03-04T10:00:00.000Z\",\"event\":\"Teleport\"}\n";
        out << "{\"timestamp\":\"2026-03-04T10:00:00.000Z\",\"event\":\"Sleep\"}\n";
    }
    const auto sessions = storage.loadSessions();
    ASSERT_EQ(sessions.size(), 1u);
    EXPECT_EQ(sessions[0].event, SessionEvent::Sleep);
}

TEST_F(JsonlStorageTest, MissingFilesAndEmptyStorageYieldEmptyResults) {
    JsonlStorage storage(dir_ / "nested" / "data");

    EXPECT_TRUE(storage.loadSessions().empty());
    EXPECT_TRUE(
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::May / 5).empty());
    EXPECT_TRUE(std::filesystem::is_directory(dir_ / "nested" / "data"));
}

TEST_F(JsonlStorageTest, AppendsToExistingContent) {
    JsonlStorage storage(dir_);

    const ActivityInterval first{utcPoint(2026, 6, 1, 9, 0, 0), utcPoint(2026, 6, 1, 9, 30, 0),
                                 ProcessInfo{1, "a.exe", "A"}};
    storage.appendActivityInterval(first);

    // A second storage instance on the same directory must not wipe earlier data.
    JsonlStorage second(dir_);
    const ActivityInterval other{utcPoint(2026, 6, 1, 9, 30, 0), utcPoint(2026, 6, 1, 10, 0, 0),
                                 ProcessInfo{2, "b.exe", "B"}};
    second.appendActivityInterval(other);

    const auto loaded =
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::June / 1);
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded[0], first);
    EXPECT_EQ(loaded[1], other);
}

TEST_F(JsonlStorageTest, PruneBeforeDeletesOldActivityFilesAndKeepsRecent) {
    JsonlStorage storage(dir_);

    const ActivityInterval oldInterval{utcPoint(2026, 12, 1, 9, 0, 0),
                                       utcPoint(2026, 12, 1, 9, 30, 0),
                                       ProcessInfo{1, "old.exe", "Old"}};
    const ActivityInterval midInterval{utcPoint(2026, 12, 10, 9, 0, 0),
                                       utcPoint(2026, 12, 10, 9, 30, 0),
                                       ProcessInfo{2, "mid.exe", "Mid"}};
    const ActivityInterval recentInterval{utcPoint(2026, 12, 19, 9, 0, 0),
                                          utcPoint(2026, 12, 19, 9, 30, 0),
                                          ProcessInfo{3, "new.exe", "New"}};
    storage.appendActivityInterval(oldInterval);
    storage.appendActivityInterval(midInterval);
    storage.appendActivityInterval(recentInterval);
    {
        std::ofstream out(dir_ / "notes.txt", std::ios::binary);
        out << "keep me\n";
    }

    storage.pruneBefore(utcPoint(2026, 12, 13, 0, 0, 0));

    EXPECT_FALSE(std::filesystem::exists(dir_ / "activity-2026-12-01.jsonl"));
    EXPECT_FALSE(std::filesystem::exists(dir_ / "activity-2026-12-10.jsonl"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "activity-2026-12-19.jsonl"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "notes.txt"));
    const auto kept =
        storage.loadActivityIntervals(std::chrono::year{2026} / std::chrono::December / 19);
    ASSERT_EQ(kept.size(), 1u);
    EXPECT_EQ(kept[0], recentInterval);
}

TEST_F(JsonlStorageTest, PruneBeforeFiltersSessionsAtomically) {
    JsonlStorage storage(dir_);

    const Session oldBoot{utcPoint(2026, 12, 1, 8, 0, 0), SessionEvent::Boot};
    const Session keptSleep{utcPoint(2026, 12, 13, 0, 0, 0), SessionEvent::Sleep};
    const Session keptResume{utcPoint(2026, 12, 19, 8, 0, 0), SessionEvent::Resume};
    storage.appendSession(oldBoot);
    storage.appendSession(keptSleep);
    storage.appendSession(keptResume);

    storage.pruneBefore(utcPoint(2026, 12, 13, 0, 0, 0));

    const auto sessions = storage.loadSessions();
    ASSERT_EQ(sessions.size(), 2u);
    EXPECT_EQ(sessions[0], keptSleep);
    EXPECT_EQ(sessions[1], keptResume);
    EXPECT_FALSE(std::filesystem::exists(dir_ / "sessions.jsonl.tmp"));
}

TEST_F(JsonlStorageTest, PruneBeforeIsNoopWhenNothingIsOld) {
    JsonlStorage storage(dir_);

    const Session boot{utcPoint(2026, 12, 19, 8, 0, 0), SessionEvent::Boot};
    storage.appendSession(boot);
    const ActivityInterval interval{utcPoint(2026, 12, 19, 9, 0, 0),
                                    utcPoint(2026, 12, 19, 9, 30, 0),
                                    ProcessInfo{1, "a.exe", "A"}};
    storage.appendActivityInterval(interval);
    const std::string before = readWholeFile(dir_ / "sessions.jsonl");

    storage.pruneBefore(utcPoint(2026, 12, 13, 0, 0, 0));

    EXPECT_EQ(readWholeFile(dir_ / "sessions.jsonl"), before);
    EXPECT_TRUE(std::filesystem::exists(dir_ / "activity-2026-12-19.jsonl"));
}

} // namespace
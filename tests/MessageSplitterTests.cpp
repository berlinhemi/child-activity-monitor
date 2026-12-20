#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "MessageSplitter.h"

namespace {

using namespace childmonitor::application;

std::string join(const std::vector<std::string>& chunks) {
    std::string result;
    for (const auto& chunk : chunks) {
        result += chunk;
    }
    return result;
}

TEST(MessageSplitterTest, ShortTextIsSingleChunk) {
    const auto chunks = splitMessage("hello", 4096);
    ASSERT_EQ(chunks.size(), 1u);
    EXPECT_EQ(chunks[0], "hello");
}

TEST(MessageSplitterTest, EmptyOrZeroLimitGivesNoChunks) {
    EXPECT_TRUE(splitMessage("", 4096).empty());
    EXPECT_TRUE(splitMessage("text", 0).empty());
}

TEST(MessageSplitterTest, SplitsAtLineBoundariesWithoutLosingText) {
    const std::string text = "line1\nline2\nline3\nline4\nline5\n";
    const auto chunks = splitMessage(text, 12);
    ASSERT_GT(chunks.size(), 1u);
    for (const auto& chunk : chunks) {
        EXPECT_LE(chunk.size(), 12u);
        EXPECT_FALSE(chunk.empty());
    }
    EXPECT_EQ(join(chunks), text);
    EXPECT_EQ(chunks[0], "line1\nline2\n");
}

TEST(MessageSplitterTest, HardSplitsLongLineAtUtf8Boundary) {
    // "Я" is 2 bytes in UTF-8: 10 characters = 20 bytes; limit 5 must yield chunks of 2 characters (4 bytes).
    std::string text;
    for (int i = 0; i < 10; ++i) {
        text += "Я";
    }
    const auto chunks = splitMessage(text, 5);
    ASSERT_EQ(chunks.size(), 5u);
    for (const auto& chunk : chunks) {
        EXPECT_EQ(chunk, "ЯЯ");
    }
    EXPECT_EQ(join(chunks), text);
}

TEST(MessageSplitterTest, LongLineFollowedByShortLines) {
    const std::string longLine(30, 'x');
    const std::string text = longLine + "\nshort\n";
    const auto chunks = splitMessage(text, 12);
    EXPECT_GT(chunks.size(), 1u);
    for (const auto& chunk : chunks) {
        EXPECT_LE(chunk.size(), 12u);
    }
    EXPECT_EQ(join(chunks), text);
}

} // namespace

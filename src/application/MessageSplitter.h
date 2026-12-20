#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace childmonitor::application {

/// Splits `text` into chunks of at most `maxLength` bytes, preferring line
/// boundaries; a single line longer than the limit is hard-split at a UTF-8
/// code point boundary. Concatenating the chunks yields the original text.
/// Returns an empty vector for empty input or a zero limit.
std::vector<std::string> splitMessage(const std::string& text, std::size_t maxLength = 4096);

} // namespace childmonitor::application

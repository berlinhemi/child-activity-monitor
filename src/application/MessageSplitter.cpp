#include "MessageSplitter.h"

namespace childmonitor::application {

std::vector<std::string> splitMessage(const std::string& text, std::size_t maxLength) {
    std::vector<std::string> chunks;
    if (text.empty() || maxLength == 0) {
        return chunks;
    }
    if (text.size() <= maxLength) {
        chunks.push_back(text);
        return chunks;
    }

    std::string current;
    const auto flush = [&chunks, &current] {
        if (!current.empty()) {
            chunks.push_back(current);
            current.clear();
        }
    };

    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t lineEnd = text.find('\n', pos);
        const std::size_t next = (lineEnd == std::string::npos) ? text.size() : lineEnd + 1;
        std::string line = text.substr(pos, next - pos);
        pos = next;

        if (current.size() + line.size() <= maxLength) {
            current += line;
            continue;
        }
        flush();

        while (line.size() > maxLength) {
            std::size_t cut = maxLength;
            // Do not cut inside a UTF-8 sequence: step back over continuation bytes.
            while (cut > 0 && (static_cast<unsigned char>(line[cut]) & 0xC0u) == 0x80u) {
                --cut;
            }
            if (cut == 0) {
                cut = maxLength;
            }
            chunks.push_back(line.substr(0, cut));
            line.erase(0, cut);
        }
        current = line;
    }
    flush();
    return chunks;
}

} // namespace childmonitor::application

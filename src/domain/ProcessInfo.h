#pragma once

#include <cstdint>
#include <string>

namespace childmonitor::domain {

/// Active process and its foreground window at the moment of sampling.
struct ProcessInfo {
    std::uint32_t pid = 0;
    std::string exeName;
    std::string windowTitle;

    bool operator==(const ProcessInfo&) const = default;
};

} // namespace childmonitor::domain

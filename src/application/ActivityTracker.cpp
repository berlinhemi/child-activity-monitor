#include "ActivityTracker.h"

namespace childmonitor::application {

ActivityTracker::ActivityTracker(domain::IProcessMonitor& processMonitor,
                                 domain::IInputMonitor& inputMonitor,
                                 domain::IStorage& storage,
                                 std::chrono::seconds idleThreshold)
    : processMonitor_(processMonitor),
      inputMonitor_(inputMonitor),
      storage_(storage),
      idleThreshold_(idleThreshold) {}

void ActivityTracker::sample(TimePoint now) {
    const auto active = processMonitor_.activeProcess();
    if (!active) {
        closeOpenInterval(now);
        return;
    }

    const std::chrono::seconds idle = inputMonitor_.secondsSinceLastInput();
    if (idle >= idleThreshold_) {
        closeOpenInterval(now - idle);
        return;
    }

    if (open_ && open_->process == *active) {
        open_->end = now;
        return;
    }

    closeOpenInterval(now);
    open_ = domain::ActivityInterval{now, now, *active};
}

void ActivityTracker::flush(TimePoint now) {
    closeOpenInterval(now);
}

void ActivityTracker::closeOpenInterval(TimePoint end) {
    if (!open_) {
        return;
    }
    if (end < open_->start) {
        end = open_->start;
    }
    open_->end = end;
    if (open_->end > open_->start) {
        storage_.appendActivityInterval(*open_);
    }
    open_.reset();
}

} // namespace childmonitor::application
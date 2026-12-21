#include "BotService.h"

#include <thread>
#include <utility>

#include "BotCommandParser.h"
#include "MessageSplitter.h"

namespace childmonitor::application {
namespace {

constexpr std::size_t kMaxMessageLength = 4096;

} // namespace

BotService::BotService(domain::ITelegramApi& api, domain::IStorage& storage,
                       domain::IBotStateStore& stateStore, const domain::ILocalTime& localTime,
                       std::vector<std::string> allowedChatIds, ReportSchedule schedule,
                       std::size_t topAppsPerHour, Clock clock, Sleeper sleeper,
                       int pollTimeoutSeconds, std::chrono::seconds pollPause)
    : api_(api),
      storage_(storage),
      stateStore_(stateStore),
      localTime_(localTime),
      allowedChatIds_(std::move(allowedChatIds)),
      topAppsPerHour_(topAppsPerHour),
      scheduler_(localTime, std::move(schedule), stateStore.lastScheduledReport()),
      clock_(clock ? std::move(clock) : Clock{[] { return std::chrono::system_clock::now(); }}),
      sleeper_(sleeper ? std::move(sleeper)
                       : Sleeper{[](std::chrono::seconds duration) {
                             std::this_thread::sleep_for(duration);
                         }}),
      pollTimeoutSeconds_(pollTimeoutSeconds),
      pollPause_(pollPause) {}

bool BotService::isAllowed(const std::string& chatId) const {
    for (const auto& allowed : allowedChatIds_) {
        if (allowed == chatId) {
            return true;
        }
    }
    return false;
}

bool BotService::sendChunks(const std::string& chatId, const std::string& text) {
    for (const auto& chunk : splitMessage(text, kMaxMessageLength)) {
        if (!api_.sendMessage(chatId, chunk)) {
            return false;
        }
    }
    return true;
}

std::string BotService::buildReportText(std::chrono::year_month_day localDate,
                                        TimePoint now) const {
    const domain::UtcRange range = localTime_.localDayRange(localDate);
    std::vector<HourSlot> slots;
    for (const auto& hour : localTime_.localDayHours(localDate)) {
        slots.push_back(HourSlot{hour.startUtc, hour.endUtc});
    }
    const DailyReport report =
        buildDailyReport(storage_, localDate, range.startUtc, range.endUtc, now, slots);
    return formatHourlyReport(
        report, [this](TimePoint timePoint) { return localTime_.formatClock(timePoint); },
        topAppsPerHour_);
}

void BotService::handleUpdate(const domain::BotUpdate& update, TimePoint now) {
    if (!isAllowed(update.chatId)) {
        return;
    }
    const auto command = parseBotCommand(update.text);
    if (!command) {
        if (looksLikeCommand(update.text)) {
            sendChunks(update.chatId, botHelpText());
        }
        return;
    }
    if (command->kind == BotCommandKind::Help) {
        sendChunks(update.chatId, botHelpText());
        return;
    }
    const std::chrono::year_month_day date =
        command->date ? *command->date : localTime_.localDateOf(now);
    sendChunks(update.chatId, buildReportText(date, now));
}

void BotService::tick() {
    for (const auto& update : api_.pollUpdates(nextOffset_, pollTimeoutSeconds_)) {
        if (update.updateId >= nextOffset_) {
            nextOffset_ = update.updateId + 1;
        }
        handleUpdate(update, clock_());
    }

    const TimePoint now = clock_();
    if (const auto due = scheduler_.dueReport(now)) {
        bool allSent = true;
        for (const auto& chatId : allowedChatIds_) {
            allSent = sendChunks(chatId, buildReportText(due->reportDate, now)) && allSent;
        }
        if (allSent && !allowedChatIds_.empty()) {
            const domain::ScheduledReportMark mark{due->reportDate, due->slotTime};
            scheduler_.markSent(mark);
            stateStore_.setLastScheduledReport(mark);
        }
    }
}

void BotService::run(const std::atomic<bool>& stop) {
    while (!stop.load()) {
        tick();
        sleeper_(pollPause_);
    }
}

} // namespace childmonitor::application

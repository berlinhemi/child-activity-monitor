include(GoogleTest)

add_executable(jsonl_storage_tests JsonlStorageTests.cpp)
target_link_libraries(jsonl_storage_tests PRIVATE infrastructure GTest::gtest_main)
target_compile_definitions(jsonl_storage_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(application_tests
  ActivityTrackerTests.cpp
  SessionSynchronizerTests.cpp
  ActivityStatisticsTests.cpp
  MonitorServiceTests.cpp
  DailyReportTests.cpp
  BotCommandParserTests.cpp
  MessageSplitterTests.cpp
  ReportSchedulerTests.cpp
  BotServiceTests.cpp)
target_link_libraries(application_tests PRIVATE application GTest::gmock_main)

add_executable(local_time_tests LocalTimeTests.cpp)
target_link_libraries(local_time_tests PRIVATE infrastructure GTest::gtest_main)

add_executable(single_instance_tests SingleInstanceTests.cpp)
target_link_libraries(single_instance_tests PRIVATE infrastructure GTest::gtest_main)
target_compile_definitions(single_instance_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(telegram_config_tests TelegramConfigTests.cpp)
target_link_libraries(telegram_config_tests PRIVATE infrastructure GTest::gtest_main)
target_compile_definitions(telegram_config_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(bot_state_tests JsonBotStateStoreTests.cpp)
target_link_libraries(bot_state_tests PRIVATE infrastructure GTest::gtest_main)
target_compile_definitions(bot_state_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

if(MSVC)
  target_compile_options(jsonl_storage_tests PRIVATE /W4 /permissive-)
  target_compile_options(application_tests PRIVATE /W4 /permissive-)
  target_compile_options(local_time_tests PRIVATE /W4 /permissive-)
  target_compile_options(single_instance_tests PRIVATE /W4 /permissive-)
  target_compile_options(telegram_config_tests PRIVATE /W4 /permissive-)
  target_compile_options(bot_state_tests PRIVATE /W4 /permissive-)
endif()

gtest_discover_tests(jsonl_storage_tests)
gtest_discover_tests(application_tests)
gtest_discover_tests(local_time_tests)
gtest_discover_tests(single_instance_tests)
gtest_discover_tests(telegram_config_tests)
gtest_discover_tests(bot_state_tests)
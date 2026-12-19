include(GoogleTest)

add_executable(jsonl_storage_tests JsonlStorageTests.cpp)
target_link_libraries(jsonl_storage_tests PRIVATE infrastructure GTest::gtest_main)
target_compile_definitions(jsonl_storage_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(application_tests
  ActivityTrackerTests.cpp
  SessionSynchronizerTests.cpp
  ActivityStatisticsTests.cpp
  MonitorServiceTests.cpp)
target_link_libraries(application_tests PRIVATE application GTest::gmock_main)

if(MSVC)
  target_compile_options(jsonl_storage_tests PRIVATE /W4 /permissive-)
  target_compile_options(application_tests PRIVATE /W4 /permissive-)
endif()

gtest_discover_tests(jsonl_storage_tests)
gtest_discover_tests(application_tests)
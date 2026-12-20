cmake_minimum_required(VERSION 3.16)
project(child-activity-monitor LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "child-activity-monitor is a Windows-only project")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Source files and user-facing report strings are UTF-8.
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

include(FetchContent)

# --- dependencies: always pinned to release tags, never to branches ---
FetchContent_Declare(nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.12.0
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(nlohmann_json)

# --- domain: pure data structures and interfaces (no WinAPI, no Telegram) ---
add_library(domain INTERFACE)
target_include_directories(domain INTERFACE "${SRC_DIR}/domain")
target_compile_features(domain INTERFACE cxx_std_20)

# --- application: all business logic; depends on domain interfaces only ---
add_library(application STATIC
  "${SRC_DIR}/application/ActivityTracker.cpp"
  "${SRC_DIR}/application/SessionSynchronizer.cpp"
  "${SRC_DIR}/application/ActivityStatistics.cpp"
  "${SRC_DIR}/application/MonitorService.cpp"
  "${SRC_DIR}/application/DailyReport.cpp"
  "${SRC_DIR}/application/BotCommandParser.cpp"
  "${SRC_DIR}/application/MessageSplitter.cpp"
  "${SRC_DIR}/application/ReportScheduler.cpp"
  "${SRC_DIR}/application/BotService.cpp")
target_include_directories(application PUBLIC "${SRC_DIR}/application")
target_link_libraries(application PUBLIC domain)

# --- infrastructure: WinAPI / JSONL / Telegram adapters ---
add_library(infrastructure STATIC
  "${SRC_DIR}/infrastructure/WinProcessMonitor.cpp"
  "${SRC_DIR}/infrastructure/WinInputMonitor.cpp"
  "${SRC_DIR}/infrastructure/WinSessionProvider.cpp"
  "${SRC_DIR}/infrastructure/JsonlStorage.cpp"
  "${SRC_DIR}/infrastructure/LocalTime.cpp"
  "${SRC_DIR}/infrastructure/SingleInstanceGuard.cpp"
  "${SRC_DIR}/infrastructure/TelegramConfig.cpp"
  "${SRC_DIR}/infrastructure/JsonBotStateStore.cpp"
  "${SRC_DIR}/infrastructure/WinHttpTelegramApi.cpp")
target_include_directories(infrastructure PUBLIC "${SRC_DIR}/infrastructure")
target_link_libraries(infrastructure PUBLIC domain PRIVATE advapi32 winhttp nlohmann_json::nlohmann_json)
target_compile_definitions(infrastructure PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

# --- executable: composition root ---
add_executable(child-activity-monitor "${SRC_DIR}/main.cpp")
target_link_libraries(child-activity-monitor PRIVATE application infrastructure)
target_compile_definitions(child-activity-monitor PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

if(MSVC)
  target_compile_options(application PRIVATE /W4 /permissive-)
  target_compile_options(infrastructure PRIVATE /W4 /permissive-)
  target_compile_options(child-activity-monitor PRIVATE /W4 /permissive-)
  # Keep a regular main() as the entry point for the windowless Release build.
  target_link_options(child-activity-monitor PRIVATE
    "$<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>")
endif()

# Run mode: Release is a windowless background process (Windows subsystem),
# Debug/development is a console app with debug output.
set_target_properties(child-activity-monitor PROPERTIES
  WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>")

# --- tests (GoogleTest, pinned to a release tag) ---
include(CTest)
if(BUILD_TESTING)
  # Single shared CRT for the MSVC build (gtest and our targets both /MD).
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(googletest)
  add_subdirectory(tests)
endif()

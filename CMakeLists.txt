cmake_minimum_required(VERSION 3.16)
project(child-activity-monitor LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "child-activity-monitor is a Windows-only project")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

# --- domain: pure data structures and interfaces (no WinAPI, no Telegram) ---
add_library(domain INTERFACE)
target_include_directories(domain INTERFACE "${SRC_DIR}/domain")
target_compile_features(domain INTERFACE cxx_std_20)

# --- application: all business logic; depends on domain interfaces only ---
# (target is added when the first application sources appear)

# --- infrastructure: WinAPI / JSONL / Telegram adapters ---
add_library(infrastructure STATIC
  "${SRC_DIR}/infrastructure/WinProcessMonitor.cpp"
  "${SRC_DIR}/infrastructure/WinInputMonitor.cpp"
  "${SRC_DIR}/infrastructure/WinSessionProvider.cpp")
target_include_directories(infrastructure PUBLIC "${SRC_DIR}/infrastructure")
target_link_libraries(infrastructure PUBLIC domain PRIVATE advapi32)
target_compile_definitions(infrastructure PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

# --- executable: composition root ---
add_executable(child-activity-monitor "${SRC_DIR}/main.cpp")
target_link_libraries(child-activity-monitor PRIVATE domain infrastructure)

if(MSVC)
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

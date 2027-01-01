cmake_minimum_required(VERSION 3.21...4.5)

set(PROJECT_VERSION_MAJOR 0)
set(PROJECT_VERSION_MINOR 6)
set(PROJECT_VERSION_PATCH 0)
set(PROJECT_VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH})

project(
        "TimedAction"
        VERSION ${PROJECT_VERSION}
        DESCRIPTION "A header-only C++23 job scheduler with cron, time zones and no dependencies."
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# There are no C++ modules, the scan would need 'clang-scan-deps', which is a separate package on many Linux systems.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(GNUInstallDirs)

message(NOTICE "${PROJECT_NAME}: ${PROJECT_VERSION}")

set(TIMED_ACTION_LIBS "TimedActionLib")
add_subdirectory(${TIMED_ACTION_LIBS})

# The demo, the examples, the tests and the code style check are only needed to develop TimedAction itself.
# Projects which include TimedAction (CPM, FetchContent, add_subdirectory) just get the library.
option(TIMED_ACTION_BUILD_DEMO "Build the TimedAction demo executable" ${PROJECT_IS_TOP_LEVEL})
option(TIMED_ACTION_BUILD_EXAMPLES "Build the TimedAction examples" ${PROJECT_IS_TOP_LEVEL})
option(TIMED_ACTION_BUILD_TESTS "Build the TimedAction tests" ${PROJECT_IS_TOP_LEVEL})
option(TIMED_ACTION_INSTALL "Install the TimedAction headers and the package for find_package" ${PROJECT_IS_TOP_LEVEL})

if(TIMED_ACTION_INSTALL)
    include("cmake/Install.cmake")
endif()

if(TIMED_ACTION_BUILD_DEMO OR TIMED_ACTION_BUILD_EXAMPLES OR TIMED_ACTION_BUILD_TESTS)
    include("cmake/ClangTidy.cmake")
    include("cmake/CodeCoverage.cmake")
endif()

if(TIMED_ACTION_BUILD_TESTS)
    enable_testing()
    include(CTest)
    add_subdirectory("tests")
    timed_action_add_coverage_target()
endif()

if(TIMED_ACTION_BUILD_EXAMPLES)
    add_subdirectory("examples")
endif()

if(TIMED_ACTION_BUILD_DEMO)
    add_executable(${PROJECT_NAME} main.cpp)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${TIMED_ACTION_LIBS})
    timed_action_enable_clang_tidy(${PROJECT_NAME})
endif()

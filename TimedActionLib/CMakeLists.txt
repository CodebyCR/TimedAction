# The library only consists of headers, so there is a single target without sources.
file(GLOB_RECURSE TIMED_ACTION_HEADERS CONFIGURE_DEPENDS "*.hpp")

add_library(TimedActionLib INTERFACE ${TIMED_ACTION_HEADERS})
add_library(TimedAction::TimedActionLib ALIAS TimedActionLib)

target_compile_features(TimedActionLib INTERFACE cxx_std_23)

# Allows: #include "TimedActionLib/Cron/Cron.hpp"
target_include_directories(TimedActionLib
        INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

# The scheduler and the jobs use threads
find_package(Threads REQUIRED)
target_link_libraries(TimedActionLib INTERFACE Threads::Threads)

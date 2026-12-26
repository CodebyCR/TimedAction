

# Add CronDebugger library
set(LIBRARY_CRON_DEBUGGER "TimedAction_CronDebugger")
add_subdirectory("CronDebugger")


set(CRON_SOURCES
    "LocalTime.hpp"
    "CronPart.hpp"
    "Cron.hpp"
    "CronInterpreter.hpp"
    "CronCapsule.hpp"
    "WeekdayPart.hpp"
    "YearPart.hpp")

add_library(${LIBRARY_CRON} INTERFACE ${CRON_SOURCES})


target_include_directories( ${LIBRARY_CRON}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/CronDebugger)
set(CRON_SOURCES
    "LocalTime.hpp"
    "LocalTimeZoneObserver.hpp"
    "CronPart.hpp"
    "Cron.hpp"
    "CronInterpreter.hpp"
    "CronCapsule.hpp"
    "TimeZone.hpp"
    "TimeZoneData.hpp"
    "TimeZoneLiterals.hpp"
    "WeekdayPart.hpp"
    "When.hpp"
    "YearPart.hpp")

add_library(${LIBRARY_CRON} INTERFACE ${CRON_SOURCES})


target_include_directories( ${LIBRARY_CRON}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR})
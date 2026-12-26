set(UTILITY_LIBRARY "TimedAction_Utilities")
add_subdirectory("Utilities")

set(LIBRARY_INTERFACES "TimedAction_Interfaces")
add_subdirectory("Interfaces")

set(LIBRARY_EXCEPTION "TimedAction_Exception")
add_subdirectory("Exception")

set(LIBRARY_CRON "TimedAction_Cron")
add_subdirectory("Cron")

set(LIBRARY_TIMED_ACTION "TimedAction_Types")
add_subdirectory("TimedAction_Types")

set(LIBRARY_CONTAINER "TimedAction_Container")
add_subdirectory("Container")

set(LIBRARY_EXECUTION_TIMER "TimedAction_ExecutionTimer")
add_subdirectory("ExecutionTimer")

set(LIBRARY_SCHEDULER "TimedAction_Scheduler")
add_subdirectory("Scheduler")

set(LIBRARY_NOTIFICATION "TimedAction_Notification")
add_subdirectory("Notification")

set(TIMED_ACTION_LIBS "TimedActionLib")
add_library(${TIMED_ACTION_LIBS} INTERFACE)
add_library(TimedAction::${TIMED_ACTION_LIBS} ALIAS ${TIMED_ACTION_LIBS})

target_compile_features(${TIMED_ACTION_LIBS} INTERFACE cxx_std_23)

# Allows: #include "TimedActionLib/Cron/Cron.hpp"
target_include_directories(${TIMED_ACTION_LIBS}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/..)

# The scheduler and the jobs use threads
find_package(Threads REQUIRED)

target_link_libraries(${TIMED_ACTION_LIBS}
        INTERFACE
        Threads::Threads
        ${UTILITY_LIBRARY}
        ${LIBRARY_INTERFACES}
        ${LIBRARY_CRON}
        ${LIBRARY_TIMED_ACTION}
        ${LIBRARY_CONTAINER}
        ${LIBRARY_EXECUTION_TIMER}
        ${LIBRARY_SCHEDULER}
        ${LIBRARY_NOTIFICATION}
        )

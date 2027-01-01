# Each example is a single source file, the tests only check that it runs without an error
foreach(EXAMPLE CronJob ExecutionTimes JobControl DenyWeekend WatchFolder)
    add_executable(${EXAMPLE} "${EXAMPLE}.cpp")
    target_link_libraries(${EXAMPLE} PRIVATE TimedActionLib)
    timed_action_enable_clang_tidy(${EXAMPLE})

    if(TIMED_ACTION_BUILD_TESTS)
        add_test(NAME "Example_${EXAMPLE}" COMMAND ${EXAMPLE})
    endif()
endforeach()

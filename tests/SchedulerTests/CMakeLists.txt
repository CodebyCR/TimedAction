## SchedulerTests Tests

# Create an executable for your tests
add_executable(SchedulerTests
        "CallbackTest.cpp"
        "CatchUpTest.cpp"
        "DenyListTest.cpp"
        "SchedulerTimeZoneTest.cpp"
        "ExecutionTimerTest.cpp"
        "HotFolderTest.cpp"
        "NotificationTest.cpp"
        "RetryTest.cpp"
        "SchedulerOptionsTest.cpp"
        "SchedulerTest.cpp"
        "SystemClockTest.cpp"
        "ThreadPoolTest.cpp")

# Link your library and Google Test
target_link_libraries(SchedulerTests PRIVATE TimedActionLib gtest gtest_main)
timed_action_enable_clang_tidy(SchedulerTests)

# Add a test
add_test(NAME SchedulerTests COMMAND SchedulerTests)

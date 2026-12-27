# Uses all functions of the scheduler at the same time, set TIMED_ACTION_ENDURANCE_SECONDS to run it longer
add_executable(EnduranceTest "EnduranceTest.cpp")

target_link_libraries(EnduranceTest PRIVATE TimedActionLib gtest gtest_main)
timed_action_enable_clang_tidy(EnduranceTest)

add_test(NAME EnduranceTest COMMAND EnduranceTest)

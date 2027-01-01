# Runs for hours over New Year, see ReadMe.md. Not part of the normal build and not run by ctest:
#   cmake --build <build folder> --target NewYearTest
add_executable(NewYearTest EXCLUDE_FROM_ALL "NewYearTest.cpp")

target_link_libraries(NewYearTest PRIVATE TimedActionLib)
timed_action_enable_clang_tidy(NewYearTest)

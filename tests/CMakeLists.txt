# Google Test is only needed for the tests, the library itself has no dependencies.
# Keep the version in sync with MODULE.bazel.
include("${PROJECT_SOURCE_DIR}/cmake/CPM.cmake")

CPMAddPackage(
        NAME googletest
        GITHUB_REPOSITORY google/googletest
        VERSION 1.18.0
        SYSTEM YES
        EXCLUDE_FROM_ALL YES
        OPTIONS
        "BUILD_GMOCK OFF"
        "INSTALL_GTEST OFF"
        "gtest_force_shared_crt ON")

add_subdirectory("CronTests")
add_subdirectory("SchedulerTests")
add_subdirectory("UtilitiesTests")
add_subdirectory("EnduranceTest")
add_subdirectory("NewYearTest")

# Builds and runs all tests: cmake --build <build folder> --target run_tests
add_custom_target(run_tests
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        DEPENDS CronTests SchedulerTests UtilitiesTest EnduranceTest)

# Code coverage with the source based coverage of Clang (llvm-cov).
#
# Usage:
#   timed_action_add_coverage_target()   Adds the target 'coverage', which runs all tests of the folder 'tests'
#                                        and creates the report in <build folder>/coverage:
#                                        html/index.html, coverage.json and coverage.lcov for other tools.
#
# Options:
#   TIMED_ACTION_COVERAGE   Measure the code coverage of the tests (default: OFF).

option(TIMED_ACTION_COVERAGE "Measure the code coverage of the tests" OFF)

if(TIMED_ACTION_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "TIMED_ACTION_COVERAGE needs Clang or Apple Clang, but the compiler is ${CMAKE_CXX_COMPILER_ID}.")
    endif()

    # The tools have to match the compiler version, so search next to the compiler first.
    get_filename_component(COMPILER_REAL_PATH "${CMAKE_CXX_COMPILER}" REALPATH)
    get_filename_component(COMPILER_FOLDER "${COMPILER_REAL_PATH}" DIRECTORY)

    if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        # /usr/bin/clang++ is only a proxy for the selected Xcode toolchain
        execute_process(COMMAND xcrun --find llvm-cov
                OUTPUT_VARIABLE XCODE_LLVM_COV
                OUTPUT_STRIP_TRAILING_WHITESPACE)
        get_filename_component(COMPILER_FOLDER "${XCODE_LLVM_COV}" DIRECTORY)
    endif()

    find_program(LLVM_COV_EXECUTABLE NAMES llvm-cov HINTS "${COMPILER_FOLDER}" REQUIRED)
    find_program(LLVM_PROFDATA_EXECUTABLE NAMES llvm-profdata HINTS "${COMPILER_FOLDER}" REQUIRED)
    message(STATUS "Code coverage: ${LLVM_COV_EXECUTABLE}")
endif()

function(timed_action_add_coverage_target)
    if(NOT TIMED_ACTION_COVERAGE)
        return()
    endif()

    set(COVERAGE_FOLDER "${PROJECT_BINARY_DIR}/coverage")

    # The library is header-only: a header which isn't included by any test would be missing in the report.
    # This source file includes all headers, so untested headers are reported with 0 %.
    file(GLOB_RECURSE LIBRARY_HEADERS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/TimedActionLib/*.hpp")
    list(FILTER LIBRARY_HEADERS EXCLUDE REGEX "/tests/")

    set(BASELINE_CONTENT "")
    foreach(HEADER IN LISTS LIBRARY_HEADERS)
        string(APPEND BASELINE_CONTENT "#include \"${HEADER}\"\n")
    endforeach()

    set(BASELINE_SOURCE "${COVERAGE_FOLDER}/CoverageBaseline.cpp")
    file(CONFIGURE OUTPUT "${BASELINE_SOURCE}" CONTENT "${BASELINE_CONTENT}" @ONLY)

    # All tests in a single executable: llvm-cov can't merge the same header functions of multiple executables,
    # if they are unused in one of them ("functions have mismatched data").
    file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/*.cpp")
    # A program of its own with a main function, see tests/NewYearTest/README.md
    list(FILTER TEST_SOURCES EXCLUDE REGEX "/tests/(NewYearTest|InstallTest)/")
    add_executable(CoverageTests EXCLUDE_FROM_ALL ${TEST_SOURCES} "${BASELINE_SOURCE}")
    target_link_libraries(CoverageTests PRIVATE TimedActionLib gtest gtest_main)
    target_compile_options(CoverageTests PRIVATE -O0 -g -fprofile-instr-generate -fcoverage-mapping)
    target_link_options(CoverageTests PRIVATE -fprofile-instr-generate)

    set(RAW_PROFILE "${COVERAGE_FOLDER}/coverage.profraw")
    set(PROFILE_DATA "${COVERAGE_FOLDER}/coverage.profdata")
    # Only the library, without the tests, Google Test and the generated baseline
    set(COVERAGE_ARGUMENTS
            "$<TARGET_FILE:CoverageTests>"
            "-instr-profile=${PROFILE_DATA}"
            -sources "${PROJECT_SOURCE_DIR}/TimedActionLib")

    add_custom_target(coverage
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${RAW_PROFILE}" "${COVERAGE_FOLDER}/html"
            COMMAND ${CMAKE_COMMAND} -E env "LLVM_PROFILE_FILE=${RAW_PROFILE}" $<TARGET_FILE:CoverageTests> --gtest_brief=1
            COMMAND ${LLVM_PROFDATA_EXECUTABLE} merge -sparse "${RAW_PROFILE}" -o "${PROFILE_DATA}"
            COMMAND ${LLVM_COV_EXECUTABLE} show -format=html "-output-dir=${COVERAGE_FOLDER}/html"
                    ${COVERAGE_ARGUMENTS}
            COMMAND ${LLVM_COV_EXECUTABLE} export -format=lcov ${COVERAGE_ARGUMENTS} > "${COVERAGE_FOLDER}/coverage.lcov"
            COMMAND ${LLVM_COV_EXECUTABLE} export -format=text ${COVERAGE_ARGUMENTS} > "${COVERAGE_FOLDER}/coverage.json"
            COMMAND ${LLVM_COV_EXECUTABLE} report ${COVERAGE_ARGUMENTS}
            COMMAND ${CMAKE_COMMAND} -E echo "HTML report: ${COVERAGE_FOLDER}/html/index.html"
            WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
            DEPENDS CoverageTests
            COMMENT "Run all tests and measure the code coverage"
            VERBATIM)
endfunction()

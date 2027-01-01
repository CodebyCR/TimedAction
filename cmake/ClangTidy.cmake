# Runs clang-tidy (configured by .clang-tidy) while compiling the targets of this project.
#
# Usage:
#   timed_action_enable_clang_tidy(<target>)
#
# Options:
#   TIMED_ACTION_CLANG_TIDY   Run clang-tidy during the build (default: ON).
#                             The build fails on violations of the code style rules.
#   TIMED_ACTION_CLANG_TIDY_STRICT   The build also fails on all other warnings (default: OFF, used by the CI).

option(TIMED_ACTION_CLANG_TIDY "Run clang-tidy during the build" ON)
option(TIMED_ACTION_CLANG_TIDY_STRICT "Treat all warnings of clang-tidy as errors" OFF)

if(TIMED_ACTION_CLANG_TIDY)
    find_program(CLANG_TIDY_EXECUTABLE
            NAMES clang-tidy
            HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)

    if(CLANG_TIDY_EXECUTABLE)
        message(STATUS "clang-tidy: ${CLANG_TIDY_EXECUTABLE}")
    else()
        message(WARNING "clang-tidy not found, the code style is not checked. "
                "Install it (macOS: 'brew install llvm') or set -DTIMED_ACTION_CLANG_TIDY=OFF.")
    endif()
endif()

function(timed_action_enable_clang_tidy target)
    if(TIMED_ACTION_CLANG_TIDY AND CLANG_TIDY_EXECUTABLE)
        set_target_properties(${target} PROPERTIES
                CXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE};--quiet$<$<BOOL:${TIMED_ACTION_CLANG_TIDY_STRICT}>:;--warnings-as-errors=*>")
    endif()
endfunction()

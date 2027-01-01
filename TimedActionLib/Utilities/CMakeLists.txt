
set(UTILITY_SOURCES
        "Console.hpp"
        "DateFormat.hpp"
        "Dispatcher.hpp"
        "StringUtils.hpp"
        "Logger.hpp"
        "ConfigJSON.hpp"
        "Environment.hpp")

add_library(${UTILITY_LIBRARY} INTERFACE ${UTILITY_SOURCES} )


target_include_directories( ${UTILITY_LIBRARY}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR} )
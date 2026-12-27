set(CONTAINER_SOURCES
        "Action.hpp"
        "CancelToken.hpp"
        "JobOptions.hpp")

add_library(${LIBRARY_CONTAINER} INTERFACE ${CONTAINER_SOURCES} )


target_include_directories( ${LIBRARY_CONTAINER}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR} )
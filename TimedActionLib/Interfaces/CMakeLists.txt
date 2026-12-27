set(INTERFACE_SOURCES
        "Message.hpp"
        "ActionCapsule.hpp"
        "Watchable.hpp"
        "Timeable.hpp"
        "Schedulable.hpp"
        )

add_library(${LIBRARY_INTERFACES} INTERFACE ${INTERFACE_SOURCES} )


target_include_directories( ${LIBRARY_INTERFACES}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR} )
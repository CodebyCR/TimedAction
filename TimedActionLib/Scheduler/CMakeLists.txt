
set(SCHEDULER_SOURCES
        "DenyList.hpp"
        "ExecutionHistory.hpp"
        "HotFolder.hpp"
        "TaskQueue.hpp"
        "ThreadPool.hpp"
        "TimeTable.hpp"
        "Watcher.hpp"
        "Scheduler.hpp")

add_library(${LIBRARY_SCHEDULER} INTERFACE ${SCHEDULER_SOURCES} )


target_include_directories( ${LIBRARY_SCHEDULER}
        INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR} )
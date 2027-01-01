# Installs the headers and the package files, so other projects can use the library with:
#
#   find_package(TimedAction REQUIRED)
#   target_link_libraries(your_target PRIVATE TimedAction::TimedActionLib)

include(CMakePackageConfigHelpers)

set(TIMED_ACTION_PACKAGE_FOLDER "${CMAKE_INSTALL_LIBDIR}/cmake/TimedAction")

install(DIRECTORY "${PROJECT_SOURCE_DIR}/TimedActionLib"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp")

install(TARGETS TimedActionLib
        EXPORT TimedActionTargets)

install(EXPORT TimedActionTargets
        NAMESPACE TimedAction::
        DESTINATION "${TIMED_ACTION_PACKAGE_FOLDER}")

configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/TimedActionConfig.cmake.in"
        "${PROJECT_BINARY_DIR}/TimedActionConfig.cmake"
        INSTALL_DESTINATION "${TIMED_ACTION_PACKAGE_FOLDER}")

# Until 1.0.0 each minor version can contain breaking changes.
# The library has no compiled parts, so it doesn't depend on the architecture.
write_basic_package_version_file(
        "${PROJECT_BINARY_DIR}/TimedActionConfigVersion.cmake"
        COMPATIBILITY SameMinorVersion
        ARCH_INDEPENDENT)

install(FILES
        "${PROJECT_BINARY_DIR}/TimedActionConfig.cmake"
        "${PROJECT_BINARY_DIR}/TimedActionConfigVersion.cmake"
        DESTINATION "${TIMED_ACTION_PACKAGE_FOLDER}")

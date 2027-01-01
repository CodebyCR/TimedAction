# A commit of main, because version 0.5.0 can't be installed yet.
# With the next release: REF "${VERSION}", and "version" instead of "version-date" in the vcpkg.json.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO CodebyCR/TimedAction
    REF c2c98fa502e442bc4b3659e534e1df76e8aa8807
    SHA512 773d8de1a95a4020a1be55f6426db9ea1635c02359ec03498d7093c734b1d111a4508768642d3d8541556310277f5e7a252e1ea18777faa50f0647ae291fbe82
    HEAD_REF main
)

# The library has no compiled parts
set(VCPKG_BUILD_TYPE release)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DTIMED_ACTION_BUILD_DEMO=OFF
        -DTIMED_ACTION_BUILD_EXAMPLES=OFF
        -DTIMED_ACTION_BUILD_TESTS=OFF
        -DTIMED_ACTION_INSTALL=ON
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME TimedAction CONFIG_PATH lib/cmake/TimedAction)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/lib")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/License")

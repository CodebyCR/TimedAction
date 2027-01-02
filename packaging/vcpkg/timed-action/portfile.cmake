# With each release: update the version in the vcpkg.json and the SHA512 of the archive
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO CodebyCR/TimedAction
    REF "${VERSION}"
    SHA512 2ef6e25dc4dece8258cad07f48359afb9c92d9dcc8e872ddfe3a2bb5f37a028d6c928170b3044b9077db469b54c7fed5d3523a3fcbb20a7848b3dcba02f609dc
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
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.md")

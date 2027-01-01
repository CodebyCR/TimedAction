# A project of its own that uses the installed library. It isn't part of the other tests:
#
#   cmake --install build --prefix <folder>
#   cmake -S tests/InstallTest -B build-install -DCMAKE_PREFIX_PATH=<folder>
#   cmake --build build-install
#   ctest --test-dir build-install

cmake_minimum_required(VERSION 3.21...4.5)
project(InstallTest LANGUAGES CXX)

find_package(TimedAction 0.5 REQUIRED)

add_executable(InstallTest "InstallTest.cpp")
target_link_libraries(InstallTest PRIVATE TimedAction::TimedActionLib)

enable_testing()
add_test(NAME InstallTest COMMAND InstallTest)

cmake_minimum_required(VERSION 3.19)
project(git_commit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 QUIET COMPONENTS Widgets)
if ( NOT Qt6_FOUND )
    message(FATAL_ERROR "The Qt 6 development package is not installed. Debian / Ubuntu: sudo apt install qt6-base-dev")
endif()

add_compile_options(-Wall -Wextra)

# All programs in one folder: a dialog starts another one (git-diff-dialog, git-log-dialog) from its own folder, also in the build.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

add_subdirectory(tools)
add_subdirectory(blame)
add_subdirectory(branch)
add_subdirectory(clone)
add_subdirectory(commit)
add_subdirectory(diff)
add_subdirectory(push)
add_subdirectory(pull)
add_subdirectory(repobrowser)
add_subdirectory(switch)
add_subdirectory(tag)
add_subdirectory(log)

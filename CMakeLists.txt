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

add_subdirectory(tools)
add_subdirectory(commit)
add_subdirectory(push)
add_subdirectory(pull)
add_subdirectory(log)

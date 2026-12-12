cmake_minimum_required(VERSION 3.19)
project(git_commit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_compile_options(-Wall -Wextra)

add_subdirectory(tools)
add_subdirectory(commit)
add_subdirectory(push)
add_subdirectory(pull)
add_subdirectory(log)

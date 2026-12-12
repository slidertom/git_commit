cmake_minimum_required(VERSION 3.19)
project(git-commit-dialog LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(git-commit-dialog
    src/main.cpp
    src/CommitDialog.cpp
    src/MessageEdit.cpp
    src/RunDialog.cpp
    src/diff_window.cpp
    src/git_util.cpp
    src/recent_messages.cpp
)
target_compile_options(git-commit-dialog PRIVATE -Wall -Wextra)
target_link_libraries(git-commit-dialog PRIVATE Qt6::Widgets)

install(TARGETS git-commit-dialog RUNTIME DESTINATION bin)
install(FILES git-commit-dialog.desktop DESTINATION share/applications)

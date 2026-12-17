find_package(KF6SyntaxHighlighting QUIET)
if ( NOT KF6SyntaxHighlighting_FOUND )
    message(FATAL_ERROR "The KSyntaxHighlighting development package is not installed. Debian / Ubuntu: sudo apt install libkf6syntaxhighlighting-dev")
endif()

add_executable(git-blame-dialog
    main.cpp
    BlameData.cpp
    BlameView.cpp
    BlameWindow.cpp
)
target_link_libraries(git-blame-dialog PRIVATE git_dialog_tools KF6::SyntaxHighlighting)

install(TARGETS git-blame-dialog RUNTIME DESTINATION bin)
install(FILES git-blame-dialog.desktop DESTINATION share/applications)

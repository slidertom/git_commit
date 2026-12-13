find_package(KF6SyntaxHighlighting QUIET)
if ( NOT KF6SyntaxHighlighting_FOUND )
    message(FATAL_ERROR "The KSyntaxHighlighting development package is not installed. Debian / Ubuntu: sudo apt install libkf6syntaxhighlighting-dev")
endif()

add_executable(git-diff-dialog
    main.cpp
    DiffColors.cpp
    DiffDocument.cpp
    DiffFile.cpp
    DiffModel.cpp
    DiffView.cpp
    DiffWindow.cpp
    LineDiffBar.cpp
    LinePainter.cpp
    LocatorBar.cpp
    SyntaxFormats.cpp
)
target_link_libraries(git-diff-dialog PRIVATE git_dialog_tools KF6::SyntaxHighlighting)

install(TARGETS git-diff-dialog RUNTIME DESTINATION bin)
install(FILES git-diff-dialog.desktop DESTINATION share/applications)

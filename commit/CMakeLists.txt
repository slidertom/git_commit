add_executable(git-commit-dialog
    main.cpp
    CommitDialog.cpp
    MessageEdit.cpp
    diff_window.cpp
    recent_messages.cpp
)
target_link_libraries(git-commit-dialog PRIVATE git_dialog_tools)

install(TARGETS git-commit-dialog RUNTIME DESTINATION bin)
install(FILES git-commit-dialog.desktop DESTINATION share/applications)

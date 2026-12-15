add_executable(git-branch-dialog
    main.cpp
)
target_link_libraries(git-branch-dialog PRIVATE git_dialog_tools)

install(TARGETS git-branch-dialog RUNTIME DESTINATION bin)
install(FILES git-branch-dialog.desktop DESTINATION share/applications)

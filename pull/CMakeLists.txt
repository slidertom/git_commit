add_executable(git-pull-dialog
    main.cpp
    PullDialog.cpp
)
target_link_libraries(git-pull-dialog PRIVATE git_dialog_tools)

install(TARGETS git-pull-dialog RUNTIME DESTINATION bin)
install(FILES git-pull-dialog.desktop DESTINATION share/applications)

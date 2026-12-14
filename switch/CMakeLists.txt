add_executable(git-switch-dialog
    main.cpp
)
target_link_libraries(git-switch-dialog PRIVATE git_dialog_tools)

install(TARGETS git-switch-dialog RUNTIME DESTINATION bin)
install(FILES git-switch-dialog.desktop DESTINATION share/applications)

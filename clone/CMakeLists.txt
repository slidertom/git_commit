add_executable(git-clone-dialog
    main.cpp
    CloneDialog.cpp
)
target_link_libraries(git-clone-dialog PRIVATE git_dialog_tools)

install(TARGETS git-clone-dialog RUNTIME DESTINATION bin)
install(FILES git-clone-dialog.desktop DESTINATION share/applications)

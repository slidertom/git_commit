add_executable(git-push-dialog
    main.cpp
    PushDialog.cpp
)
target_link_libraries(git-push-dialog PRIVATE git_dialog_tools)

install(TARGETS git-push-dialog RUNTIME DESTINATION bin)
install(FILES git-push-dialog.desktop DESTINATION share/applications)

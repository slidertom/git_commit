add_executable(git-tag-dialog
    main.cpp
)
target_link_libraries(git-tag-dialog PRIVATE git_dialog_tools)

install(TARGETS git-tag-dialog RUNTIME DESTINATION bin)
install(FILES git-tag-dialog.desktop DESTINATION share/applications)

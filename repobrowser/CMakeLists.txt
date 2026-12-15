add_executable(git-repobrowser-dialog
    main.cpp
    RepoBrowserDialog.cpp
)
target_link_libraries(git-repobrowser-dialog PRIVATE git_dialog_tools)

install(TARGETS git-repobrowser-dialog RUNTIME DESTINATION bin)
install(FILES git-repobrowser-dialog.desktop DESTINATION share/applications)

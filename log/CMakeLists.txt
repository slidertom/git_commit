add_executable(git-log-dialog
    main.cpp
    LogDialog.cpp
    LogDelegates.cpp
    LogModel.cpp
    StatChart.cpp
    StatisticsData.cpp
    StatisticsDialog.cpp
)
target_link_libraries(git-log-dialog PRIVATE git_dialog_tools)

install(TARGETS git-log-dialog RUNTIME DESTINATION bin)
install(FILES git-log-dialog.desktop DESTINATION share/applications)

# The code that the dialogs share.
add_library(git_dialog_tools STATIC
    ChooseVersionBox.cpp
    CreateBranchTagDialog.cpp
    diff_dialog.cpp
    DiffFile.cpp
    diff_window.cpp
    file_status.cpp
    git_util.cpp
    RefBrowseDialog.cpp
    RemotesDialog.cpp
    repository.cpp
    RunDialog.cpp
    SwitchDialog.cpp
    widget_util.cpp
)
target_include_directories(git_dialog_tools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(git_dialog_tools PUBLIC Qt6::Widgets)

# git-commit-dialog

A Git commit dialog for Linux, written in C++ with Qt 6. Its layout and functions follow the commit dialog of TortoiseGit.

This project is not related to the TortoiseGit project. It is not affiliated with TortoiseGit and contains no TortoiseGit code.

## Functions

- Shows the changed files of the given files and folders, with a checkbox for each file. Only the checked files go into the commit.
- Columns: path, extension, status, lines added, lines removed.
- "Show Unversioned Files" and "Show Whole Project".
- "Check" links: All, None, Unversioned, Versioned, Added, Deleted, Modified.
- Message field with completion of file names and paths, after three characters or with Ctrl+Space.
- "Amend Last Commit", "Set author date", "Set author".
- A double-click on a file shows its differences. File menu: compare, unified diff, revert, open.
- "Commit", "ReCommit" and "Commit & push". A progress window shows the git commands and their output.

## Use

```
git-commit-dialog [<file or folder>...]
```

Without a path, the dialog is for the current folder.

A file manager can start the program from a menu item with the selected paths. For KDE Dolphin this is a service menu with `Exec=<full path>/git-commit-dialog %F`.

## Build and install

Necessary: git, a C++ compiler, CMake and the Qt 6 development package (Debian: `qt6-base-dev`).

```
sh build.sh      # builds into ~/.cache/git-commit-dialog/build
sh install.sh    # builds, then installs into ~/.local
```

A double-click on a modified file opens the diff window of Kommit (`kommit diff`), so this function needs Kommit.

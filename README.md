# git-commit-dialog

A Git commit dialog for Linux, written in C++ with Qt 6. Its layout and functions follow the commit dialog of TortoiseGit.

This project is not related to the TortoiseGit project. It is not affiliated with TortoiseGit and contains no TortoiseGit code.

Source code: https://github.com/slidertom/git_commit

![The commit dialog for the folder src of a repository](docs/screenshot.png)

## Functions

- Shows the changed files of the given files and folders, with a checkbox for each file. Only the checked files go into the commit.
- Columns: path, extension, status, lines added, lines removed.
- "Show Unversioned Files" and "Show Whole Project".
- "Check" links: All, None, Unversioned, Versioned, Added, Deleted, Modified.
- Message field with completion of file names and paths, after three characters or with Ctrl+Space.
- Recent messages of the repository: "Paste last message" and "Paste recent message..." in the menu of the message field.
- "Amend Last Commit", "Add Signed-off-by", "Set author date", "Set author".
- "new branch": the commit goes to a new branch that starts from the current one.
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

## License

MIT License, see [LICENSE](LICENSE). The license permits commercial and non-commercial use.

## Similar projects

Compared on 2026-12-12, from the README and the commit dialog source of each project. The other two projects were not run.

| | git-commit-dialog | [KortoiseGit](https://github.com/xwize/KortoiseGit) | [dolphin-git-dialogs](https://github.com/ShadowTheAge/dolphin-git-dialogs) |
|---|---|---|---|
| Language | C++, Qt 6 | C++, Qt 6, KDE Frameworks 6 | Python, PyQt6 |
| Scope | Commit dialog only | Port of TortoiseGit: log, push, pull, rebase, merge and more | Commit, log, checkout, merge, resolve, fetch, pull, push |
| Dolphin | Service menu item | Plugin with status icons and menu | Service menu |
| "Whole Project" switch | Yes | No | Yes |
| Check links by status | Yes | No | No |
| Completion of files and paths in the message | Yes | No | No |
| Set author and author date | Yes | No | No |
| Recent messages | Yes | Yes | Yes |
| Add Signed-off-by | Yes | Yes | No |
| New branch at commit | Yes | No | Yes |
| Push | "Commit & push" button | In the menu after the commit | Button after the commit |

# git_commit

Git commit, push and pull dialogs for Linux, written in C++ with Qt 6. Their layout and functions follow the commit, push and pull dialogs of TortoiseGit.

This project is not related to the TortoiseGit project. It is not affiliated with TortoiseGit and contains no TortoiseGit code.

Source code: https://github.com/slidertom/git_commit

## Commit dialog: git-commit-dialog

![The commit dialog for the folder src of a repository](docs/commit-dialog.png)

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

## Push dialog: git-push-dialog

![The push dialog for a repository with two remotes](docs/push-dialog.png)

- Ref: the local branch, the remote branch, "Push all branches".
- Destination: a remote, all remotes of the repository, or an arbitrary URL.
- Options: "Force with lease", "Force", "Include Tags", "Set upstream/track remote branch", "Always push to the selected remote for this local branch", "Always push to the selected remote branch for this local branch", "Recurse submodule", "Push option".
- The remote, the remote branch and the options follow the local branch: its push remote, its upstream, and its TortoiseGit setting `branch.<name>.pushbranch`.
- The dialog keeps the last remote of each repository.
- A progress window shows the git commands and their output.

## Pull dialog: git-pull-dialog

![The pull dialog for a repository with an upstream branch](docs/pull-dialog.png)

- Remote: a remote or an arbitrary URL, and the remote branch.
- Options: "No Fast Forward", "Fast Forward Only", "Squash", "No Commit", "Rebase", "Tags" and "Prune". "Depth" shows for a shallow clone.
- "Tags" and "Prune" have three states: on, off, or the setting of git.
- The remote and the remote branch come from the upstream of the current branch, else from the last pull. "Rebase" comes from `branch.<name>.rebase` or `pull.rebase`.
- The dialog keeps the last remote and "Fast Forward Only" of each repository.
- A progress window shows the git commands and their output.

## Use

```
git-commit-dialog [<file or folder>...]
git-push-dialog [<file or folder>]
git-pull-dialog [<file or folder>]
```

Without a path, a dialog is for the current folder.

A file manager can start the programs from menu items with the selected paths. For KDE Dolphin these are service menus with `Exec=<full path>/git-commit-dialog %F`, `Exec=<full path>/git-push-dialog %f` and `Exec=<full path>/git-pull-dialog %f`.

## Sources

- `commit/`: the commit dialog.
- `push/`: the push dialog.
- `pull/`: the pull dialog.
- `tools/`: the code that the dialogs share: git commands, the progress window, the start in a repository.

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

Compared on 2026-12-12, from the README and the source of each project. The other two projects were not run. Last commit at the time of the compare: KortoiseGit 2026-11-12, dolphin-git-dialogs 2026-12-11.

### Project

| | git_commit | [KortoiseGit](https://github.com/xwize/KortoiseGit) | [dolphin-git-dialogs](https://github.com/ShadowTheAge/dolphin-git-dialogs) |
|---|---|---|---|
| Language | C++, Qt 6 | C++, Qt 6, KDE Frameworks 6 | Python, PyQt6 |
| License | MIT | GPL-2.0-only | MIT |
| Scope | Commit, push and pull dialogs | Port of TortoiseGit: log, push, pull, rebase, merge, stash, switch, branch, tag, reflog, clone, settings | Commit, log, checkout and reset, merge, resolve, fetch, pull, push |
| Dolphin | Service menu items | Plugin with status icons and menu | Service menu |
| Install | `sh install.sh` into `~/.local` | Arch package, or `scripts/install.sh` into `~/.local` | `bash install.sh`, needs `python3-pyqt6` |
| Automatic tests | No | Yes | Yes |

### Commit dialog

| | git_commit | KortoiseGit | dolphin-git-dialogs |
|---|---|---|---|
| Only the files of the clicked paths | Yes | Yes | Yes |
| "Whole Project" switch | Yes | No | Yes |
| Unversioned files, not checked at start | Yes | Yes | Yes |
| Lines added and removed | Yes | Yes | Yes |
| Check links | All, None, Unversioned, Versioned, Added, Deleted, Modified | All, None | All, None |
| Completion of files and paths in the message | Yes | No | No |
| Recent messages | Yes | Yes | Yes |
| Amend | Yes | Yes | Yes |
| Add Signed-off-by | Yes | Yes | No |
| Set author and author date | Yes | No | No |
| New branch at commit | Yes | No | Yes |
| Double-click on a file | Kommit diff window, or unified diff | `git difftool`, conflict editor for a conflict | External diff tool, or built-in diff |
| File menu | Compare, unified diff, revert, open | Compare, revert, add, delete, show log, open, open with, explore, conflict commands | Diff, open, open folder, copy path, discard, delete unversioned |
| ReCommit | Yes | Yes, in the menu after the commit | No |
| Push | "Commit & push" button | In the menu after the commit | Button after the commit |
| Commit method | `git commit --only` with the checked paths | Index steps as TortoiseGit, then `git commit` | `git add`, then `git commit --only` with the checked paths |
| Window size kept | Yes | No | Yes |

### Push dialog

| | git_commit | KortoiseGit | dolphin-git-dialogs |
|---|---|---|---|
| Local branch | List, current branch at the start | Editable list, current branch at the start | List, current branch at the start |
| Remote branch at the start | TortoiseGit setting `pushbranch`, else upstream, else same name | TortoiseGit setting `pushbranch`, else upstream, else same name | Upstream on the selected remote, else same name |
| Push all branches | Yes | No | No |
| All remotes in one push | Yes | No | No |
| Arbitrary URL | Yes | Yes, with URL history | No |
| Button to manage the remotes | No | Yes | No |
| Force with lease | Yes | Yes | Yes |
| Force | Yes | No | No |
| Include tags | Yes | Yes | Yes |
| Set upstream, set at the start for a branch without upstream | Yes | Yes | Yes |
| Always push to the selected remote or remote branch | Yes | No | No |
| Recurse submodule | Yes | No | No |
| Push option | Yes | No | No |
| Checks before the push | A remote or URL is given; question for "Push all branches" | A remote is given; valid branch name; warning for an empty local branch | A remote branch is given; question for a force push |
| After the push | Progress window; after a failure the dialog stays open | Progress window; the buttons after the push are not ported yet | Live output; a hint after a rejected push |

### Pull dialog

| | git_commit | KortoiseGit | dolphin-git-dialogs |
|---|---|---|---|
| Remote | A remote, last remote kept | A remote, last remote kept | A remote |
| Arbitrary URL | Yes | Yes, with URL history | No |
| Link to manage the remotes | No | Yes | No |
| Remote branch at the start | Upstream, else same name | Upstream, else same name | Upstream, else same name |
| Merge, rebase or fast-forward only | Checkboxes "Rebase" and "Fast Forward Only" | Checkboxes "Launch Rebase After Fetch" and "Fast Forward Only" | Three choices: merge, rebase, fast-forward only |
| No Fast Forward | Yes | Yes | No |
| Squash, No Commit | Yes | Yes | No |
| Tags, Prune with three states | Yes | Yes, with the setting of git shown | No |
| Depth for a shallow clone | Yes | Yes | No |
| Stash of local changes before the pull | No | No | Yes, checked at the start |
| After a pull with conflicts | Progress window with the output of git | Not checked | Opens the window to resolve the conflicts |

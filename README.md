# git_commit

Git commit, push, pull, clone, switch, create branch, create tag and log dialogs, a repository browser, a blame window and a diff window for Linux, written in C++ with Qt 6. Their layout and functions follow the commit, push, pull, clone, switch/checkout, create branch/tag and log dialogs and the repository browser of TortoiseGit, its blame window TortoiseGitBlame and its diff window TortoiseGitMerge.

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
- A double-click on a file opens the diff window with its version in HEAD. File menu: compare, unified diff, revert, open.
- "Commit", "ReCommit" and "Commit & push". A progress window shows the git commands and their output.
- The commit method of TortoiseGit: the checked files go into the index (`git add -A`, `git rm --cached` for deleted files), the unchecked files get their HEAD version in the index (`git reset --no-refresh`), then `git commit -F <file>` takes the index. After the commit, unchecked added files, renames and removals go back into the index; staged changes of other unchecked files become unstaged changes. `git commit --only <paths>` compares each file of the repository two times, one after the other: on a share with 27,189 files, that took 95 s, the plain commit 2.5 s.
- "Abort" in the progress window first sends git a stop signal, so git removes its lock files (`.git/index.lock`); after 10 s it ends the process, as TortoiseGit does.
- F5 reads the changes again, as in TortoiseGit, for example after a commit with another program. The check marks of the files stay.

## Push dialog: git-push-dialog

![The push dialog for a repository with two remotes](docs/push-dialog.png)

- Ref: the local branch, the remote branch, "Push all branches".
- Destination: a remote, all remotes of the repository, or an arbitrary URL. "Manage" opens the Manage Remotes dialog.
- Options: "Force with lease", "Force", "Include Tags", "Set upstream/track remote branch", "Always push to the selected remote for this local branch", "Always push to the selected remote branch for this local branch", "Recurse submodule", "Push option".
- The remote, the remote branch and the options follow the local branch: its push remote, its upstream, and its TortoiseGit setting `branch.<name>.pushbranch`.
- The dialog keeps the last remote of each repository.
- A progress window shows the git commands and their output.

## Pull dialog: git-pull-dialog

![The pull dialog for a repository with an upstream branch](docs/pull-dialog.png)

- Remote: a remote or an arbitrary URL, and the remote branch. "Manage Remotes" opens the Manage Remotes dialog.
- Options: "No Fast Forward", "Fast Forward Only", "Squash", "No Commit", "Rebase", "Tags" and "Prune". "Depth" shows for a shallow clone.
- "Tags" and "Prune" have three states: on, off, or the setting of git.
- The remote and the remote branch come from the upstream of the current branch, else from the last pull. "Rebase" comes from `branch.<name>.rebase` or `pull.rebase`.
- The dialog keeps the last remote and "Fast Forward Only" of each repository.
- A progress window shows the git commands and their output.

## Manage Remotes

![The Manage Remotes dialog](docs/remotes-dialog.png)

- The push and the pull dialog open it, as the remote page of the TortoiseGit settings.
- "Add New/Save" adds a remote, or saves the URL, push URL, tag fetch mode, prune and push default of a remote. After an add, it asks for a fetch of the new remote.
- "Rename" and "Remove" use `git remote rename` and `git remote remove`.
- Changes that are not saved cause a question before another remote or the end of the dialog.

## Clone dialog: git-clone-dialog

![The clone dialog with a URL and "Depth"](docs/clone-dialog.png)

- URL: a list of the last 25 URLs. At the start, as in TortoiseGit, the URL in the clipboard (a text that starts with `http://`, `https://`, `git://`, `ssh://` or `git@`, or the command `git clone <url>`), else the last URL. "Browse..." selects the folder of a local repository.
- Directory: the folder of the menu item and the repository name of the URL (`git_commit` for `.../git_commit.git`). A new URL replaces the name. "Browse..." selects another folder.
- Options: "Depth" (a shallow clone), "Recursive" (also the submodules; the dialog keeps it), "Clone into Bare Repo", "No Checkout", "Branch" (a branch or a tag) and "Origin Name" (the name of the remote). As in TortoiseGit, a bare clone has no "Recursive" and no "No Checkout".
- Checks before the clone: a URL and a directory, a valid branch name, and a name for the remote.
- The command is `git clone --progress [--recurse-submodules] [--bare] [--no-checkout] [--branch <name>] [--origin <name>] [--depth <n>] -v -- <url> <directory>`, in a progress window. git makes the folders of the directory that do not exist.
- Not in this dialog: the PuTTY key (Windows) and "From SVN Repository" of TortoiseGit.

## Switch/Checkout dialog: git-switch-dialog

![The switch dialog with a remote branch](docs/switch-dialog.png)

- Switch To: a branch (local and remote branches; "..." opens "Browse References" with the date, the author and the subject of each branch, and a filter), a tag, or a commit ("..." opens the log dialog to select a revision).
- Options: "Create New Branch", "Overwrite working tree changes (force)", "Merge", "Track" (three states: `--track`, `--no-track`, or the default of git) and "Override branch if exists".
- As in TortoiseGit: a remote branch proposes a new local branch with its name; a local branch, a tag or a commit proposes "Branch_<name>". The dialog keeps "Create New Branch" for a tag and for a commit.
- Checks before the switch: a valid branch name, a branch with the same name ("Override branch if exists"), and a tag with the same name.
- The command is `git checkout [-f] [--track|--no-track] [-b|-B <name>] [--merge] --end-of-options <ref> --`, in a progress window.

## Create Branch dialog: git-branch-dialog

![The Create Branch dialog with a remote branch as the base](docs/branch-dialog.png)

- Name of the branch, and "Base On": HEAD (with the current branch), a branch, a tag or a commit, with the same lists and "..." buttons as the switch dialog.
- Options: "Track" (only for a remote branch; three states), "Force" and "Switch to new branch". The dialog keeps "Switch to new branch".
- As in TortoiseGit: a remote branch proposes its name. The description goes into `branch.<name>.description`.
- Checks before the command: a valid name, an existing branch ("Force", but never for the current branch), and a tag with the same name.
- The commands are `git branch [-f] [--track|--no-track] -- <name> <base>`, `git config branch.<name>.description` and, for "Switch to new branch", `git checkout`, in a progress window.

## Create Tag dialog: git-tag-dialog

![The Create Tag dialog with a message and "Push"](docs/tag-dialog.png)

- The Create Branch dialog in its tag form, as in TortoiseGit: the name, "Base On", "Force", "Sign" (only with `user.signingkey`), "Push" (kept) and the message of an annotated tag.
- Checks before the command: a valid name, an existing tag ("Force"), a branch with the same name, and a message for a signed tag.
- The command is `git tag [-f] [-s] [-m <message>] -- <name> <base>`. "Push" then opens the push dialog with the tag (`git-push-dialog <folder> refs/tags/<name>`).

## Repository Browser: git-repobrowser-dialog

![The Repository Browser of a demo repository](docs/repobrowser-dialog.png)

- The folders and files of a revision, without a checkout: the folder tree, and the list with name, extension and size, folders first and numbers in names in their order ("file2" before "file10").
- "Revision:" opens the log dialog to select a revision. F5 reads the revision again.
- The info line: the numbers of files, submodules and folders, or the selected file and its size.
- Menu of an entry, as in TortoiseGit: "Open" (in bold, also a double-click; a folder opens in the browser), "Compare with working tree", "Show log", "Blame...", "Save revision to...", "Revert to this revision", "Prepare diff" and "Diff with ...", "Copy to clipboard", "Copy SHA-1 to clipboard".
- It reads a folder with `git ls-tree -l` when it shows the folder the first time: on a repository with 91,591 commits, the window is ready in 0.5 s.

## Log dialog: git-log-dialog

![The log dialog with all branches of a repository](docs/log-dialog.png)

- The log of a repository, a folder or a file: revision graph, message with the labels of branches and tags, author, date, SHA-1.
- The graph column is as wide as the lanes of the rows on the screen need. A width that you set by hand stays, as in TortoiseGit; a double-click on the edge of the column makes the width automatic again.
- Under the list: the full message and the changed files of the selected revision, with lines added and removed. Files outside the folder of the log are gray.
- Filter: words of the message, the author, the SHA-1 or the refs; "-word" excludes. "From" and "To" limit the dates.
- "All Branches", "Show Whole Project", "Walk Behavior" (First Parent, No Merges, Follow Renames) and "View" (labels of tags, local and remote branches).
- Menu of a revision: compare with the working tree, unified diff, reset, switch ("Switch/Checkout to this..." opens the switch dialog with the revision), create branch and create tag (the Create Branch and the Create Tag dialog with the revision), browse repository, create tag, revert, cherry pick, copy. Two revisions: compare.
- Menu of a changed file: "Compare with base" (in bold, also a double-click) and "Compare with working tree" open the diff window; unified diff, show log, "Blame..." (the blame window of the file in the revision), open, copy paths.
- The revisions come into the list while git reads them. On a repository with 91,591 commits, all revisions are in the list in about 1.5 s.
- Buttons of TortoiseGit: "Refresh" (also F5) reads the log again; "Statistics" opens the statistics window.

## Blame window: git-blame-dialog

![The blame window of a demo file: lines by age, the selected commit, the log and the commit information](docs/blame-dialog.png)

- The text of the file in a revision (HEAD by default), with the commit of each line, as TortoiseGitBlame. Columns at the left: SHA-1 (or the log ID), author, date, file name and original line number (the View menu turns them on and off), then the line numbers. The hash, the author and the date show on the first line of the lines of a commit.
- Colours of TortoiseGitBlame: each line has a colour from white (the oldest revision of the log) to yellow (the newest); the lines of the selected commits are blue. The locator bar at the left shows the colours of the whole file and the visible part. Syntax colours of KSyntaxHighlighting.
- A click on the blame columns selects the commit of the line (Ctrl+click adds more), in the text and in the "Git Log" pane; the "Commit Info" pane shows its SHA-1, author, dates, subject, body and parents. A selection in the log selects the lines. The tooltip of a line shows the revision, the author, the date and the message.
- Menu of a line: "Blame previous revision" (the blame window of the parent that git compared, at the line), "Compare with previous revision" (the diff window), "Show log", copy SHA-1, copy log. Menu of the log: blame previous revision, unified diff, compare, show log, browse repository, switch/checkout, create branch, create tag, and "Copy to clipboard" (full data, SHA-1, authors, subjects, messages).
- View options of TortoiseGitBlame: "Detect moved or copied lines" (`-M`, `-C`, `-C -C`, `-C -C -C`), "Ignore whitespace" (`-w`), "Show complete log", "Follow renames", "Only consider first parents on blame" (`-S` with the first-parent chain), "Color by age", syntax colours, "Wrap long lines". The window keeps them.
- Find (Ctrl+F, F3, Shift+F3: in the author and the text), Go to (Ctrl+G), Next and Previous (the next lines of the selected commits), Copy (from the part with the focus). Esc closes the window.
- The command is `git blame -p [-M|-C ...] [-w] [-S <file>] <revision> -- <path>`; the log pane comes from `git log` of the file, or with the detection of lines from other files, from the commits of the blame.

## Statistics

![The statistics window with the commits by date of a demo repository as pies, one pie for each year](docs/statistics-dialog.png)

- The "Statistics" button of the log dialog opens it, as in TortoiseGit. It covers the revisions that the log shows, also with a filter.
- Graph types: "Statistics" (numbers: time units, authors, commits, file changes, changed lines; average, min and max for each time unit; the most and the least active author), "Commits by date", "Commits by author", "Percent of authorship", "Changed lines including added/deleted files by date", "Changed lines not including added/deleted files by date".
- Graph styles: pie (one pie for each time unit), stacked line, line, stacked bar, bar. The graph has the rules, the sizes, the fonts and the author colours of the TortoiseGit graph: tick steps 1, 2, 5, 10 ..., no grid lines, an average line for bars and lines, and a legend that ends with "..." and the last author when not all names fit.
- The time unit (day, week, month, quarter of year, year) comes from the time of the revisions, as in TortoiseGit. The x axis has only the units with commits, with the labels of TortoiseGit: "2009" for a year, "1/09" for a quarter or a month, "5/09" for a week (the year first for a locale with the year first).
- Tooltips: "<author>: 12 commits (35%)" on a bar, a slice or a point, and "Average: ..." on the average line.
- Options: "Authors case sensitive", "Use committer names", "Use commit dates" (on by default, as in TortoiseGit), "Sort by commit count", and "# authors shown individually": the other authors are one group "Others". The names come through `.mailmap`. The window keeps the graph type and the style for the next time.
- "File > Save graph as..." saves the graph as a PNG, JPG or BMP picture.
- The numbers of the commits show at once. The file changes and the changed lines come from `git log --numstat` in the background: on the repository with 91,591 commits this takes about 35 s, and the window shows the progress.

## Diff window: git-diff-dialog

![The diff window with two revisions of a file](docs/diff-dialog.png)

- Two versions of a file side by side, with the colours, line marks ("-", "+") and gray filler lines of TortoiseGitMerge. "One-Pane View" (Ctrl+D) shows the removed and the added lines in one pane.
- Inline diff: the changed characters of a modified line, or the changed words with "Inline Diff Word-wise".
- Syntax colours of KSyntaxHighlighting.
- Locator bar with the changes of the whole file; the mouse over it shows a preview of these rows, as the map of Kommit. Line diff bar: the left and the right line of the caret or the mouse, one above the other.
- Compare: "Compare Whitespaces", "Ignore Whitespace Changes", "Ignore All Whitespaces", "Ignore Line Endings", "Ignore Case Changes".
- "Collapse Unchanged Lines" (Ctrl+L): a double-click on a marker shows its lines again. "Show Whitespaces" (Ctrl+T), "Switch Left and Right" (Ctrl+U), "Reload" (F5).
- Keys of TortoiseGitMerge: next and previous difference (F7, Shift+F7, Ctrl+Down, Ctrl+Up), inline difference (Ctrl+Alt+Right, Ctrl+Alt+Left), find (Ctrl+F, F3, Shift+F3), go to line (Ctrl+G).
- A double-click marks all places of a word. Copy and select all.
- Status bar: encoding (ASCII, UTF-8, UTF-8 BOM, UTF-16 BOM, ANSI), line ends and the numbers of removed and added lines.
- The compare is `git diff --no-index` of the two versions. On a file with 9,618 lines, the window is ready in 0.9 s; the diff window of Kommit needs 2.8 s.

Possible to do, functions of TortoiseGitMerge that the diff window does not have yet:

- Moved blocks: marks for lines that moved to another place of the file.
- Regex filters and "Ignore comments".
- Edit and save of the working tree file: use of a block of the other side, undo, save.
- Word wrap.
- Image diff, as TortoiseGitIDiff.

## Use

```
git-commit-dialog [<file or folder>...]
git-push-dialog [<file or folder> [<local ref>]]
git-pull-dialog [<file or folder>]
git-clone-dialog [<folder>]
git-switch-dialog [<file or folder> [<revision>]]
git-branch-dialog [<file or folder> [<revision>]]
git-tag-dialog [<file or folder> [<revision>]]
git-repobrowser-dialog [<file or folder> [<revision>]]
git-blame-dialog <file> [<revision> [<line>]]
git-log-dialog [<file or folder>]
git-diff-dialog <folder> <revision>:<path>|<file> <revision>:<path>|<file>
```

Without a path, a dialog is for the current folder. The clone dialog makes the clone in a new folder in the folder. For git-diff-dialog, `<path>` is the path from the root folder of the repository, and `<file>` is a file of the working tree.

A file manager can start the programs from menu items with the selected paths. For KDE Dolphin these are service menus with `Exec=<full path>/git-commit-dialog %F`, `Exec=<full path>/git-push-dialog %f`, `Exec=<full path>/git-pull-dialog %f`, `Exec=<full path>/git-clone-dialog %f` (for folders: `MimeType=inode/directory;`), `Exec=<full path>/git-switch-dialog %f`, `Exec=<full path>/git-branch-dialog %f`, `Exec=<full path>/git-tag-dialog %f`, `Exec=<full path>/git-repobrowser-dialog %f`, `Exec=<full path>/git-blame-dialog %f` (for files: `MimeType=all/allfiles;`) and `Exec=<full path>/git-log-dialog %f`. The diff window of a changed file is `git-diff-dialog <folder> HEAD:<path> <file>`.

## Sources

- `commit/`: the commit dialog.
- `push/`: the push dialog.
- `pull/`: the pull dialog.
- `clone/`: the clone dialog.
- `switch/`: the switch dialog program.
- `branch/`: the Create Branch dialog program.
- `tag/`: the Create Tag dialog program.
- `repobrowser/`: the Repository Browser.
- `blame/`: the blame window.
- `log/`: the log dialog.
- `diff/`: the diff window.
- `tools/`: the code that the dialogs share: git commands, the progress window, the reader of a file of a revision or of the working tree (with its encoding), the unified diff window, the Manage Remotes dialog, the switch and the Create Branch/Tag dialog, the choice of a branch, a tag or a commit, "Browse References", the start of the diff window, the start in a repository.

## Build and install

Necessary: git, a C++ compiler, CMake, the Qt 6 development package and the development package of KSyntaxHighlighting (KDE Frameworks 6, MIT license). Debian / Ubuntu:

```
sudo apt install git g++ cmake qt6-base-dev libkf6syntaxhighlighting-dev
```

```
./build.sh      # builds into ~/.cache/git-commit-dialog/build
./install.sh    # builds, then installs into ~/.local
```

## License

MIT License, see [LICENSE](LICENSE). The license permits commercial and non-commercial use.

## Similar projects

Compared on 2026-12-12, from the README and the source of each project. The other two projects were not run. Last commit at the time of the compare: KortoiseGit 2026-11-12, dolphin-git-dialogs 2026-12-11.

### Project

| | git_commit | [KortoiseGit](https://github.com/xwize/KortoiseGit) | [dolphin-git-dialogs](https://github.com/ShadowTheAge/dolphin-git-dialogs) |
|---|---|---|---|
| Language | C++, Qt 6 | C++, Qt 6, KDE Frameworks 6 | Python, PyQt6 |
| License | MIT | GPL-2.0-only | MIT |
| Scope | Commit, push, pull, clone, switch, create branch, create tag and log dialogs, repository browser, blame window, diff window | Port of TortoiseGit: log, push, pull, rebase, merge, stash, switch, branch, tag, reflog, clone, settings | Commit, log, checkout and reset, merge, resolve, fetch, pull, push |
| Dolphin | Service menu items | Plugin with status icons and menu | Service menu |
| Install | `./install.sh` into `~/.local` | Arch package, or `scripts/install.sh` into `~/.local` | `bash install.sh`, needs `python3-pyqt6` |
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
| Double-click on a file | Own diff window: HEAD and the working tree file | `git difftool`, conflict editor for a conflict | External diff tool, or built-in diff |
| File menu | Compare, unified diff, revert, open | Compare, revert, add, delete, show log, open, open with, explore, conflict commands | Diff, open, open folder, copy path, discard, delete unversioned |
| ReCommit | Yes | Yes, in the menu after the commit | No |
| Push | "Commit & push" button | In the menu after the commit | Button after the commit |
| Commit method | Index steps as TortoiseGit, then `git commit` | Index steps as TortoiseGit, then `git commit` | `git add`, then `git commit --only` with the checked paths |
| Window size kept | Yes | No | Yes |

### Push dialog

| | git_commit | KortoiseGit | dolphin-git-dialogs |
|---|---|---|---|
| Local branch | List, current branch at the start | Editable list, current branch at the start | List, current branch at the start |
| Remote branch at the start | TortoiseGit setting `pushbranch`, else upstream, else same name | TortoiseGit setting `pushbranch`, else upstream, else same name | Upstream on the selected remote, else same name |
| Push all branches | Yes | No | No |
| All remotes in one push | Yes | No | No |
| Arbitrary URL | Yes | Yes, with URL history | No |
| Button to manage the remotes | Yes | Yes | No |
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
| Link to manage the remotes | Yes | Yes | No |
| Remote branch at the start | Upstream, else same name | Upstream, else same name | Upstream, else same name |
| Merge, rebase or fast-forward only | Checkboxes "Rebase" and "Fast Forward Only" | Checkboxes "Launch Rebase After Fetch" and "Fast Forward Only" | Three choices: merge, rebase, fast-forward only |
| No Fast Forward | Yes | Yes | No |
| Squash, No Commit | Yes | Yes | No |
| Tags, Prune with three states | Yes | Yes, with the setting of git shown | No |
| Depth for a shallow clone | Yes | Yes | No |
| Stash of local changes before the pull | No | No | Yes, checked at the start |
| After a pull with conflicts | Progress window with the output of git | Not checked | Opens the window to resolve the conflicts |

### Log dialog

| | git_commit | KortoiseGit | dolphin-git-dialogs |
|---|---|---|---|
| Load | git log into the list while git runs, all revisions | git log into the list while git runs | git log in parts in a thread, the last 5,000 at the start |
| Revision graph, ref labels | Yes | Yes | Yes |
| Filter | Message, author, SHA-1, refs; "-word" excludes | Subject, messages, paths, authors, e-mails, SHA-1, refs, notes; regular expression | Message, author, SHA, refs, files |
| From and To dates | Yes | Yes | No |
| All branches, whole project | Yes | Not checked | Yes |
| Walk behavior | First Parent, No Merges, Follow Renames | First Parent, No merges, Follow renames, Full history, Compressed Graph, Show labeled commits only | No |
| View | Labels of tags, local and remote branches | Labels, hide or gray unrelated paths | No |
| Changed files | Status and line counts; files outside the path gray | Status list | Status and line counts, diff view |
| Menu of a revision | Compare with working tree, unified diff, reset, switch, create branch, create tag, revert, cherry pick, copy | Not checked | Checkout, reset, merge, copy |
| "Working tree changes" row | No | No | No |

### Diff window compared with Kommit Diff

Compared on 2026-12-13 with the diff window of [Kommit](https://invent.kde.org/sdk/kommit) 1.8.1 (`kommit diff`): from its source and from both windows with the same two revisions of a file.

| | git_commit (git-diff-dialog) | Kommit Diff |
|---|---|---|
| License | MIT | GPL-3.0-or-later |
| Views | Two panes, or one pane (Ctrl+D); "Switch Left and Right" (Ctrl+U) | Two panes only |
| Changes inside a line | Yes, by character or by word | No: the full block has one colour |
| Colours of a change | TortoiseGitMerge: removed lines orange, added lines yellow, gray filler lines | A changed block is blue on both sides; only blocks with removed or added lines only have other colours |
| Line marks | "-" and "+" next to the line numbers | Line numbers only |
| White space | Compare, ignore changes, ignore all | No option: white space at the start and the end of a line is always ignored, so a change of the indent does not show |
| Other compare options | Ignore line endings, ignore case | No |
| Next and previous difference | F7, Shift+F7, Ctrl+Down, Ctrl+Up; inline: Ctrl+Alt+Right, Ctrl+Alt+Left | No |
| Find, go to line | Ctrl+F, F3, Shift+F3, Ctrl+G; a double-click marks a word | No |
| Overview of the file | Locator bar with a preview of the rows under the mouse | Bar with a preview of the rows under the mouse |
| Line diff bar (left and right line one above the other) | Yes | No |
| Collapse of equal lines | Yes (Ctrl+L) | No |
| Syntax colours | Yes, KSyntaxHighlighting | Yes, KSyntaxHighlighting |
| White space marks | Yes (Ctrl+T), on at the start | "View hidden chars", off at the start |
| Pane title | Path and revision, or "Working Tree" | File name only |
| Status bar | Encoding, line ends, tab size, numbers of removed and added lines | Empty |
| More than one file | One file | "Show Tree" panel for a folder or a commit |
| Binary file | Message | Not checked |
| Edit, moved blocks, word wrap | No | No |
| Ready on a file with 9,618 lines | 0.9 s | 2.8 s |

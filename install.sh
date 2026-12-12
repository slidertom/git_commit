#!/bin/sh
# Builds the dialogs and installs them for the current user:
#   ~/.local/bin/git-commit-dialog, git-push-dialog, git-pull-dialog, git-log-dialog
#   ~/.local/share/applications/git-*-dialog.desktop  (the names and the icons of the windows)
# Usage: ./install.sh
set -e
. "$(dirname -- "$0")/build.sh"
cmake --install "$build" --prefix "$HOME/.local"

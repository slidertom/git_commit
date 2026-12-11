#!/bin/sh
# Builds git-commit-dialog and installs it for the current user:
#   ~/.local/bin/git-commit-dialog
#   ~/.local/share/applications/git-commit-dialog.desktop  (the name and the icon of the window)
# Usage: sh install.sh
set -e
. "$(dirname -- "$0")/build.sh"
cmake --install "$build" --prefix "$HOME/.local"

#!/bin/sh
# Builds the dialogs. Necessary: a C++ compiler, CMake and the Qt 6 development package (Debian / Ubuntu: qt6-base-dev).
# Usage: ./build.sh
# The build folder is not in the source folder: the source folder can be on a share without execute permission.
set -e
src=$(cd -- "$(dirname -- "$0")" && pwd)
build=$HOME/.cache/git-commit-dialog/build
cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel

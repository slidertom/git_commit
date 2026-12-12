#ifndef __REPOSITORY_H__
#define __REPOSITORY_H__
#pragma once

#include <optional>

#include <QDir>
#include <QString>

class QFileInfo;

// The start of a dialog for a path that the file manager gives.
namespace repository
{
    // The root folder of the repository of path: of the path itself for a folder, of its folder for a file.
    // Outside a repository, it shows the error of git and gives no value.
    std::optional<QDir> Open(const QFileInfo &path);

    // A settings key for the repository with the root folder sTop. The path itself is not a correct key: it has "/".
    QString SettingsKey(const QString &sTop);
}

#endif

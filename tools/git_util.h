#ifndef __GIT_UTIL_H__
#define __GIT_UTIL_H__
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

class QProcess;

// Status of a file in the list of the commit dialog.
enum class EFileStatus
{
    Modified,
    Added,
    Deleted,
    Renamed,
    Conflict,
    Unversioned
};

// One file of the "git status" output.
class CStatusEntry final
{
// Attributes
public:
    QString m_sPath;         // path from the root folder of the repository
    QStringList m_gitPaths;  // paths for the git commands: m_sPath, and for a renamed file also the old path
    EFileStatus m_nStatus {EFileStatus::Modified};
};

// Line counts of one file of the "git diff --numstat" output: numbers, or "-" for a binary file.
class CLineCount final
{
// Attributes
public:
    QVariant m_added;
    QVariant m_removed;
};

// Result of a git command.
class CGitOutput final
{
// Attributes
public:
    bool m_bOk {false};   // git ended with the exit code 0
    QByteArray m_output;  // standard output
    QString m_sError;     // standard error
};

namespace git_util
{
    // Starts "git <args>" in the folder sTop. git reads the paths in args as they are, not as patterns.
    void Start(QProcess &proc, const QString &sTop, const QStringList &args);

    // Runs "git <args>" in the folder sTop and waits for its end.
    CGitOutput Run(const QString &sTop, const QStringList &args);

    // The standard output of "git <args>" without the white space at its start and end.
    // Empty when git gives no output, for example for a configuration key that is not set.
    QString Text(const QString &sTop, const QStringList &args);

    // Reads the output of "git status --porcelain=v2 -z".
    QList<CStatusEntry> ParseStatus(const QByteArray &output);

    // Reads the output of "git diff --numstat -z": path -> line counts.
    QHash<QString, CLineCount> ParseNumstat(const QByteArray &output);
}

#endif

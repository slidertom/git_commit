#ifndef __BLAME_DATA_H__
#define __BLAME_DATA_H__
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// A commit of the blame output.
class CBlameCommit final
{
// Attributes
public:
    QString m_sHash;
    QString m_sAuthor;         // after .mailmap
    QString m_sAuthorMail;     // without "<" and ">"
    qint64 m_nAuthorTime {0};  // seconds since 1970
    QString m_sSummary;
    QString m_sPrevious;       // the parent commit that git compared, empty for a root commit or a boundary commit
    QString m_sPreviousPath;   // the path of the file in m_sPrevious
    int m_nLogIndex {-1};      // index in the log pane, -1 for a commit that the log does not show
};

// A line of the blamed file.
class CBlameLine final
{
// Attributes
public:
    int m_nCommit {0};    // index in CBlameData::m_commits
    int m_nOrigLine {0};  // the line number in the file of the commit, from 1
    QString m_sPath;      // the path of the file in the commit
};

// The result of "git blame --porcelain".
class CBlameData final
{
// Attributes
public:
    QList<CBlameCommit> m_commits;
    QList<CBlameLine> m_lines;

// Operations
public:
    static CBlameData Parse(const QByteArray &output);
};

// A revision of the log pane of the blame window.
class CLogEntry final
{
// Attributes
public:
    QString m_sHash;
    QStringList m_parents;
    QString m_sAuthor;      // names and e-mail addresses after .mailmap, as TortoiseGit shows them
    QString m_sAuthorMail;
    qint64 m_nAuthorTime {0};
    QString m_sCommitter;
    QString m_sCommitterMail;
    qint64 m_nCommitTime {0};
    QString m_sSubject;
    QString m_sBody;

// Operations
public:
    // The format of "git log" for Parse.
    static QString Format();
    // Reads the output of "git log -z --format=<Format()>".
    static QList<CLogEntry> Parse(const QByteArray &output);
};

#endif

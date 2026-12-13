#ifndef __STATISTICS_DATA_H__
#define __STATISTICS_DATA_H__
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// One revision of the statistics.
class CStatCommit final
{
// Attributes
public:
    QString m_sAuthor;          // the names after .mailmap, as TortoiseGit uses them
    QString m_sCommitter;
    qint64 m_nAuthorTime {0};   // seconds since 1970
    qint64 m_nCommitTime {0};
    int m_nFileChanges {0};
    int m_nLinesAll {0};        // changed lines of all files
    int m_nLinesModified {0};   // changed lines without the added and the deleted files
};

// The options of the statistics window of TortoiseGit.
class CStatOptions final
{
// Attributes
public:
    bool m_bCaseSensitive {true};    // "Authors case sensitive"
    bool m_bCommitterNames {false};  // "Use committer names"
    bool m_bCommitDates {false};     // "Use commit dates"
};

// The time unit of the statistics: TortoiseGit takes it from the length of the time of the revisions.
enum class EStatUnit
{
    Day,
    Week,
    Month,
    Quarter,
    Year
};

// The numbers of the statistics for one set of options.
class CStatResult final
{
// Attributes
public:
    EStatUnit m_nUnit {EStatUnit::Day};
    QStringList m_unitLabels;  // one label for each unit from the first to the last revision
    QStringList m_authors;     // the authors, the most active first
    QHash<QString, int> m_commits;                      // commits of each author
    QHash<QString, QList<int>> m_commitsByUnit;         // commits of each author in each unit
    QHash<QString, QList<int>> m_fileChangesByUnit;     // file changes of each author in each unit
    QHash<QString, QList<int>> m_linesAllByUnit;        // changed lines of each author in each unit
    QHash<QString, QList<int>> m_linesModifiedByUnit;   // the same without added and deleted files
    QHash<QString, double> m_authorship;                // percent of authorship of each author
    int m_nFileChanges {0};
    int m_nLinesAll {0};
    int m_nLinesModified {0};
};

namespace stat_data
{
    // commits: in the order of the log, the newest first.
    CStatResult Compute(const QList<CStatCommit> &commits, const CStatOptions &options);
    // "day", "week", "month", "quarter of year" or "year", as TortoiseGit names the units.
    QString UnitName(EStatUnit nUnit);
}

#endif

#include "StatisticsData.h"

#include <algorithm>
#include <cmath>

#include <QDateTime>

static constexpr qint64 SECONDS_IN_DAY = 24 * 3600;
static constexpr qint64 SECONDS_IN_WEEK = 7 * SECONDS_IN_DAY;

// The unit of TortoiseGit for the time from the first to the last revision.
static EStatUnit Unit(qint64 nSeconds)
{
    const double dDays = std::ceil(double(nSeconds) / SECONDS_IN_DAY);
    const double dWeeks = std::ceil(double(nSeconds) / SECONDS_IN_WEEK);
    if ( dDays < 8 )
    {
        return EStatUnit::Day;
    }
    if ( dWeeks < 15 )
    {
        return EStatUnit::Week;
    }
    if ( dWeeks < 80 )
    {
        return EStatUnit::Month;
    }
    return dWeeks < 320 ? EStatUnit::Quarter : EStatUnit::Year;
}

// The number of the unit of a date. The units of a time period have numbers that follow each other.
static int UnitNumber(EStatUnit nUnit, const QDate &date)
{
    switch ( nUnit )
    {
    case EStatUnit::Day:
        return int(date.toJulianDay());
    case EStatUnit::Week:
        // The Julian day 0 is a Monday: the Julian day of each Monday is a multiple of 7.
        return int((date.toJulianDay() - (date.dayOfWeek() - 1)) / 7);
    case EStatUnit::Month:
        return date.year() * 12 + date.month() - 1;
    case EStatUnit::Quarter:
        return date.year() * 4 + (date.month() - 1) / 3;
    case EStatUnit::Year:
        break;
    }
    return date.year();
}

static QString UnitLabel(EStatUnit nUnit, int nNumber)
{
    switch ( nUnit )
    {
    case EStatUnit::Day:
        return QDate::fromJulianDay(nNumber).toString(Qt::ISODate);
    case EStatUnit::Week:
    {
        int nYear = 0;
        const int nWeek = QDate::fromJulianDay(qint64(nNumber) * 7).weekNumber(&nYear);
        return QStringLiteral("%1-W%2").arg(nYear).arg(nWeek, 2, 10, QLatin1Char('0'));
    }
    case EStatUnit::Month:
        return QStringLiteral("%1-%2").arg(nNumber / 12).arg(nNumber % 12 + 1, 2, 10, QLatin1Char('0'));
    case EStatUnit::Quarter:
        return QStringLiteral("%1-Q%2").arg(nNumber / 4).arg(nNumber % 4 + 1);
    case EStatUnit::Year:
        break;
    }
    return QString::number(nNumber);
}

CStatResult stat_data::Compute(const QList<CStatCommit> &commits, const CStatOptions &options)
{
    CStatResult result;
    // A filter of the log that shows no revision.
    if ( commits.isEmpty() )
    {
        return result;
    }
    auto timeOf = [&options](const CStatCommit &commit) { return options.m_bCommitDates ? commit.m_nCommitTime : commit.m_nAuthorTime; };
    const auto [first, last] = std::minmax_element(commits.cbegin(), commits.cend(), [&timeOf](const CStatCommit &a, const CStatCommit &b) { return timeOf(a) < timeOf(b); });
    result.m_nUnit = Unit(timeOf(*last) - timeOf(*first));
    auto unitOf = [&result](qint64 nTime) { return UnitNumber(result.m_nUnit, QDateTime::fromSecsSinceEpoch(nTime).date()); };
    const int nFirstUnit = unitOf(timeOf(*first));
    const int nUnits = unitOf(timeOf(*last)) - nFirstUnit + 1;
    for (int i = 0; i < nUnits; ++i)
    {
        result.m_unitLabels << UnitLabel(result.m_nUnit, nFirstUnit + i);
    }

    QHash<QString, double> contributions;
    double dAllContributions = 0;
    for (qsizetype i = 0; i < commits.size(); ++i)
    {
        const CStatCommit &commit = commits[i];
        const QString sName = options.m_bCommitterNames ? commit.m_sCommitter : commit.m_sAuthor;
        const QString sAuthor = options.m_bCaseSensitive ? sName : sName.toLower();
        if ( !result.m_commits.contains(sAuthor) )
        {
            const QList<int> zeros(nUnits, 0);
            result.m_commitsByUnit[sAuthor] = zeros;
            result.m_fileChangesByUnit[sAuthor] = zeros;
            result.m_linesAllByUnit[sAuthor] = zeros;
            result.m_linesModifiedByUnit[sAuthor] = zeros;
        }
        const int nUnit = unitOf(timeOf(commit)) - nFirstUnit;
        ++result.m_commits[sAuthor];
        ++result.m_commitsByUnit[sAuthor][nUnit];
        result.m_fileChangesByUnit[sAuthor][nUnit] += commit.m_nFileChanges;
        result.m_linesAllByUnit[sAuthor][nUnit] += commit.m_nLinesAll;
        result.m_linesModifiedByUnit[sAuthor][nUnit] += commit.m_nLinesModified;
        result.m_nFileChanges += commit.m_nFileChanges;
        result.m_nLinesAll += commit.m_nLinesAll;
        result.m_nLinesModified += commit.m_nLinesModified;

        // The authorship of TortoiseGit: a newer revision has more weight, half of its distance from the oldest revision
        // (the oldest revision 1), times its file changes (at least 1).
        const qsizetype nDistance = commits.size() - 1 - i;
        const double dContribution = (nDistance == 0 ? 1.0 : nDistance / 2.0) * std::max(1, commit.m_nFileChanges);
        contributions[sAuthor] += dContribution;
        dAllContributions += dContribution;
    }
    for (auto it = contributions.cbegin(); it != contributions.cend(); ++it)
    {
        result.m_authorship[it.key()] = it.value() * 100 / dAllContributions;
    }

    result.m_authors = result.m_commits.keys();
    std::sort(result.m_authors.begin(), result.m_authors.end(), [&result](const QString &a, const QString &b)
    {
        const int nA = result.m_commits[a];
        const int nB = result.m_commits[b];
        return nA != nB ? nA > nB : a < b;
    });
    return result;
}

QString stat_data::UnitName(EStatUnit nUnit)
{
    switch ( nUnit )
    {
    case EStatUnit::Day:
        return QStringLiteral("day");
    case EStatUnit::Week:
        return QStringLiteral("week");
    case EStatUnit::Month:
        return QStringLiteral("month");
    case EStatUnit::Quarter:
        return QStringLiteral("quarter of year");
    case EStatUnit::Year:
        break;
    }
    return QStringLiteral("year");
}

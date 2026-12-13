#include "git_util.h"

#include <QProcess>

// The path of a status record: the text after its first nFields fields. A path can contain spaces.
static QString RecordPath(const QByteArray &record, int nFields)
{
    qsizetype nPos = 0;
    for (int i = 0; i < nFields; ++i)
    {
        nPos = record.indexOf(' ', nPos) + 1;
    }
    return QString::fromUtf8(record.mid(nPos));
}

// Status of an ordinary changed file from its two status letters: index and work tree.
static EFileStatus ChangedStatus(char cIndex, char cWorkTree)
{
    if ( cIndex == 'A' )
    {
        return EFileStatus::Added;
    }
    if ( cIndex == 'D' || cWorkTree == 'D' )
    {
        return EFileStatus::Deleted;
    }
    return EFileStatus::Modified;
}

static QVariant LineCount(const QByteArray &text)
{
    bool bNumber = false;
    const int nCount = text.toInt(&bNumber);
    return bNumber ? QVariant(nCount) : QVariant(QString::fromLatin1(text));
}

void git_util::Start(QProcess &proc, const QString &sTop, const QStringList &args)
{
    proc.setWorkingDirectory(sTop);
    proc.start(QStringLiteral("git"), QStringList{QStringLiteral("--literal-pathspecs")} + args);
}

void git_util::Stop(QProcess &proc)
{
    if ( proc.state() != QProcess::NotRunning )
    {
        proc.kill();
        proc.waitForFinished();
    }
}

CGitOutput git_util::Run(const QString &sTop, const QStringList &args)
{
    QProcess proc;
    Start(proc, sTop, args);
    const bool bOk = proc.waitForFinished(-1) && proc.exitCode() == 0;
    return {bOk, proc.readAllStandardOutput(), QString::fromUtf8(proc.readAllStandardError())};
}

QString git_util::Text(const QString &sTop, const QStringList &args)
{
    return QString::fromUtf8(Run(sTop, args).m_output).trimmed();
}

void git_util::AddConfigCommand(QList<QStringList> &commands, const QString &sTop, const QString &sKey, const QString &sValue)
{
    const QString sOld = Text(sTop, {"config", "--get", sKey});
    if ( sValue == sOld )
    {
        return;
    }
    commands << (sValue.isEmpty() ? QStringList{"config", "--unset", sKey} : QStringList{"config", sKey, sValue});
}

QStringList git_util::Lines(const QString &sTop, const QStringList &args)
{
    return Text(sTop, args).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

QStringList git_util::RemoteBranches(const QString &sTop, const QString &sRemote)
{
    QStringList branches = Lines(sTop, {"for-each-ref", "--format=%(refname:lstrip=3)", "refs/remotes/" + sRemote});
    branches.removeAll(QStringLiteral("HEAD"));
    return branches;
}

QString git_util::UpstreamBranch(const QString &sTop, const QString &sBranch)
{
    // git keeps the upstream branch in branch.<name>.merge as a full ref name.
    static const QLatin1String HEADS_PREFIX("refs/heads/");
    return Text(sTop, {"config", "--get", "branch." + sBranch + ".merge"}).mid(HEADS_PREFIX.size());
}

QList<CStatusEntry> git_util::ParseStatus(const QByteArray &output)
{
    QList<CStatusEntry> entries;
    const QList<QByteArray> records = output.split('\0');
    // Each record ends with \0, so the last element of the list is empty and is not a record.
    for (qsizetype i = 0; i + 1 < records.size(); ++i)
    {
        const QByteArray &record = records[i];
        CStatusEntry entry;
        switch ( record[0] )
        {
        case '1':
            entry.m_sPath = RecordPath(record, 8);
            entry.m_nStatus = ChangedStatus(record[2], record[3]);
            break;
        case '2':
            // The old path of a renamed file is the next record.
            entry.m_sPath = RecordPath(record, 9);
            entry.m_gitPaths << QString::fromUtf8(records[++i]);
            entry.m_nStatus = EFileStatus::Renamed;
            break;
        case 'u':
            entry.m_sPath = RecordPath(record, 10);
            entry.m_nStatus = EFileStatus::Conflict;
            break;
        case '?':
            entry.m_sPath = RecordPath(record, 1);
            entry.m_nStatus = EFileStatus::Unversioned;
            break;
        }
        entry.m_gitPaths.prepend(entry.m_sPath);
        entries << entry;
    }
    return entries;
}

QList<CStatusEntry> git_util::ParseNameStatus(const QByteArray &output)
{
    QList<CStatusEntry> entries;
    const QList<QByteArray> records = output.split('\0');
    // Each record ends with \0, so the last element of the list is empty and is not a record.
    for (qsizetype i = 0; i + 1 < records.size(); ++i)
    {
        // A status letter, then the path. A rename or a copy ("R100", "C75") has the old path and the new path.
        const char cStatus = records[i][0];
        CStatusEntry entry;
        if ( cStatus == 'R' || cStatus == 'C' )
        {
            entry.m_gitPaths << QString::fromUtf8(records[++i]);
            entry.m_nStatus = EFileStatus::Renamed;
        }
        else
        {
            entry.m_nStatus = cStatus == 'A' ? EFileStatus::Added : cStatus == 'D' ? EFileStatus::Deleted : EFileStatus::Modified;
        }
        entry.m_sPath = QString::fromUtf8(records[++i]);
        entry.m_gitPaths.prepend(entry.m_sPath);
        entries << entry;
    }
    return entries;
}

QHash<QString, CLineCount> git_util::ParseNumstat(const QByteArray &output)
{
    QHash<QString, CLineCount> counts;
    const QList<QByteArray> records = output.split('\0');
    for (qsizetype i = 0; i + 1 < records.size(); ++i)
    {
        // "<added>\t<removed>\t<path>". A renamed file has an empty path here; its old and new paths are the next two records.
        const QByteArray &record = records[i];
        const qsizetype nTab1 = record.indexOf('\t');
        const qsizetype nTab2 = record.indexOf('\t', nTab1 + 1);
        QByteArray path = record.mid(nTab2 + 1);
        if ( path.isEmpty() )
        {
            i += 2;
            path = records[i];
        }
        counts.insert(QString::fromUtf8(path), {LineCount(record.left(nTab1)), LineCount(record.mid(nTab1 + 1, nTab2 - nTab1 - 1))});
    }
    return counts;
}

#include "BlameData.h"

#include <algorithm>

#include <QHash>
#include <QStringList>

// The first line of each line group of the porcelain format starts with the 40 hex digits of the commit.
static bool IsHash(const QByteArray &text)
{
    return text.size() == 40 && std::all_of(text.cbegin(), text.cend(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

CBlameData CBlameData::Parse(const QByteArray &output)
{
    CBlameData data;
    QHash<QByteArray, int> commitIndex;
    QStringList lastPaths;  // the last path of each commit: git writes the path only when it changes
    int nCommit = 0;
    int nOrigLine = 0;
    QString sPath;
    for (const QByteArray &row : output.split('\n'))
    {
        if ( row.startsWith('\t') )
        {
            data.m_lines << CBlameLine{nCommit, nOrigLine, sPath};
            continue;
        }
        // The end of the output, and the output of an empty file.
        if ( row.isEmpty() )
        {
            continue;
        }
        const qsizetype nSpace = row.indexOf(' ');
        const QByteArray key = row.left(nSpace);
        const QByteArray value = row.mid(nSpace + 1);
        if ( IsHash(key) )
        {
            // "<hash> <line in the commit> <line in the file> [<lines of the group>]"
            nOrigLine = value.left(value.indexOf(' ')).toInt();
            const auto it = commitIndex.constFind(key);
            if ( it != commitIndex.constEnd() )
            {
                nCommit = it.value();
                sPath = lastPaths[nCommit];
                continue;
            }
            nCommit = int(data.m_commits.size());
            commitIndex.insert(key, nCommit);
            CBlameCommit commit;
            commit.m_sHash = QString::fromLatin1(key);
            data.m_commits << commit;
            lastPaths << QString();
            continue;
        }
        CBlameCommit &commit = data.m_commits[nCommit];
        if ( key == "author" )
        {
            commit.m_sAuthor = QString::fromUtf8(value);
        }
        else if ( key == "author-mail" )
        {
            commit.m_sAuthorMail = QString::fromUtf8(value.mid(1, value.size() - 2));
        }
        else if ( key == "author-time" )
        {
            commit.m_nAuthorTime = value.toLongLong();
        }
        else if ( key == "summary" )
        {
            commit.m_sSummary = QString::fromUtf8(value);
        }
        else if ( key == "previous" )
        {
            // "previous <hash> <path>"
            commit.m_sPrevious = QString::fromLatin1(value.left(40));
            commit.m_sPreviousPath = QString::fromUtf8(value.mid(41));
        }
        else if ( key == "filename" )
        {
            sPath = QString::fromUtf8(value);
            lastPaths[nCommit] = sPath;
        }
    }
    return data;
}

// The fields of a log record: hash, parents, author, author e-mail, author time, committer, committer e-mail, commit time,
// subject, body. %x01 separates the fields; -z separates the records with a zero byte.
QString CLogEntry::Format()
{
    return QStringLiteral("%H%x01%P%x01%aN%x01%aE%x01%at%x01%cN%x01%cE%x01%ct%x01%s%x01%b");
}

QList<CLogEntry> CLogEntry::Parse(const QByteArray &output)
{
    QList<CLogEntry> entries;
    for (const QByteArray &record : output.split('\0'))
    {
        const QList<QByteArray> fields = record.split('\x01');
        // The end of the output.
        if ( fields.size() < 10 )
        {
            continue;
        }
        CLogEntry entry;
        entry.m_sHash = QString::fromLatin1(fields[0]);
        entry.m_parents = QString::fromLatin1(fields[1]).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        entry.m_sAuthor = QString::fromUtf8(fields[2]);
        entry.m_sAuthorMail = QString::fromUtf8(fields[3]);
        entry.m_nAuthorTime = fields[4].toLongLong();
        entry.m_sCommitter = QString::fromUtf8(fields[5]);
        entry.m_sCommitterMail = QString::fromUtf8(fields[6]);
        entry.m_nCommitTime = fields[7].toLongLong();
        entry.m_sSubject = QString::fromUtf8(fields[8]);
        entry.m_sBody = QString::fromUtf8(fields[9]).trimmed();
        entries << entry;
    }
    return entries;
}

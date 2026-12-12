#include "LogModel.h"

#include <algorithm>

#include <QDateTime>
#include <QFont>

// The fields of a record, as Format() writes them.
enum
{
    FIELD_HASH,
    FIELD_PARENTS,
    FIELD_AUTHOR,
    FIELD_EMAIL,
    FIELD_TIME,
    FIELD_REFS,
    FIELD_SUBJECT,
    FIELD_COUNT
};

static const QLatin1String HEADS_PREFIX("refs/heads/");
static const QLatin1String REMOTES_PREFIX("refs/remotes/");
static const QLatin1String TAG_PREFIX("tag: refs/tags/");
static const QLatin1String HEAD_PREFIX("HEAD -> ");

// The ref labels of "%D" with --decorate=full, for example "HEAD -> refs/heads/master, refs/remotes/origin/master, tag: refs/tags/v1".
static QList<CRefLabel> ParseRefs(const QString &sRefs, bool &bHead)
{
    QList<CRefLabel> labels;
    if ( sRefs.isEmpty() )
    {
        return labels;
    }
    for (QString sRef : sRefs.split(QLatin1String(", ")))
    {
        CRefLabel label;
        if ( sRef == QLatin1String("HEAD") )
        {
            // A detached HEAD.
            bHead = true;
            label.m_nKind = ERefKind::CurrentBranch;
            label.m_sName = sRef;
        }
        else if ( sRef.startsWith(HEAD_PREFIX) )
        {
            bHead = true;
            label.m_nKind = ERefKind::CurrentBranch;
            label.m_sName = sRef.mid(HEAD_PREFIX.size() + HEADS_PREFIX.size());
        }
        else if ( sRef.startsWith(TAG_PREFIX) )
        {
            label.m_nKind = ERefKind::Tag;
            label.m_sName = sRef.mid(TAG_PREFIX.size());
        }
        else if ( sRef.startsWith(HEADS_PREFIX) )
        {
            label.m_nKind = ERefKind::LocalBranch;
            label.m_sName = sRef.mid(HEADS_PREFIX.size());
        }
        else if ( sRef.startsWith(REMOTES_PREFIX) )
        {
            label.m_nKind = ERefKind::RemoteBranch;
            label.m_sName = sRef.mid(REMOTES_PREFIX.size());
        }
        else
        {
            label.m_sName = sRef.mid(sRef.indexOf(QLatin1Char('/')) + 1);
        }
        labels << label;
    }
    return labels;
}

QString CLogModel::Format()
{
    // Fields end with \0, records with the character "record separator".
    return QStringLiteral("--format=%H%x00%P%x00%an%x00%ae%x00%at%x00%D%x00%s%x1e");
}

void CLogModel::Clear(bool bFirstParent)
{
    beginResetModel();
    m_commits.clear();
    m_lanes.clear();
    m_nMaxLanes = 0;
    m_bFirstParent = bFirstParent;
    endResetModel();
}

void CLogModel::Append(const QByteArray &records)
{
    QList<CLogCommit> commits;
    for (QByteArray record : records.split('\x1e'))
    {
        // git ends each record with a line end: it is the first character of the next record.
        if ( record.startsWith('\n') )
        {
            record.remove(0, 1);
        }
        const QList<QByteArray> fields = record.split('\0');
        if ( fields.size() < FIELD_COUNT )
        {
            continue;
        }
        CLogCommit commit;
        commit.m_hash = fields[FIELD_HASH];
        QList<QByteArray> parents = fields[FIELD_PARENTS].split(' ');
        parents.removeAll(QByteArray());
        commit.m_nParents = int(parents.size());
        if ( m_bFirstParent )
        {
            parents = parents.mid(0, 1);
        }
        commit.m_sAuthor = QString::fromUtf8(fields[FIELD_AUTHOR]);
        commit.m_sEmail = QString::fromUtf8(fields[FIELD_EMAIL]);
        commit.m_nTime = fields[FIELD_TIME].toLongLong();
        commit.m_refs = ParseRefs(QString::fromUtf8(fields[FIELD_REFS]), commit.m_bHead);
        commit.m_sSubject = QString::fromUtf8(fields[FIELD_SUBJECT]);
        AddGraphRow(commit, parents);
        commits << commit;
    }
    if ( commits.isEmpty() )
    {
        return;
    }
    beginInsertRows(QModelIndex(), int(m_commits.size()), int(m_commits.size() + commits.size() - 1));
    m_commits << commits;
    endInsertRows();
}

void CLogModel::AddGraphRow(CLogCommit &commit, const QList<QByteArray> &parents)
{
    CGraphRow &row = commit.m_graph;
    QList<QByteArray> bottom;
    row.m_nColumn = -1;
    // The lines that wait for the commit end at it; the other lines go on.
    for (qsizetype i = 0; i < m_lanes.size(); ++i)
    {
        if ( m_lanes[i] != commit.m_hash )
        {
            row.m_through << qint16(bottom.size());
            bottom << m_lanes[i];
            continue;
        }
        row.m_through << qint16(-1);
        if ( row.m_nColumn < 0 )
        {
            row.m_nColumn = qint16(i);
        }
    }
    // No line waits for the tip of a branch: it gets a new column at the right.
    if ( row.m_nColumn < 0 )
    {
        row.m_nColumn = qint16(m_lanes.size());
    }

    if ( !parents.isEmpty() )
    {
        // The line of the first parent stays below the commit: it goes after the lines that are left of the commit.
        const qsizetype nLeft = std::count_if(row.m_through.cbegin(), row.m_through.cbegin() + std::min<qsizetype>(row.m_nColumn, row.m_through.size()),
            [](qint16 nPlace) { return nPlace >= 0; });
        bottom.insert(nLeft, parents.first());
        for (qint16 &nPlace : row.m_through)
        {
            if ( nPlace >= nLeft )
            {
                ++nPlace;
            }
        }
        row.m_parents << qint16(nLeft);
    }
    // A line that already waits for another parent takes it; else the parent gets a new line at the right.
    for (qsizetype k = 1; k < parents.size(); ++k)
    {
        qsizetype nPlace = bottom.indexOf(parents[k]);
        if ( nPlace < 0 )
        {
            nPlace = bottom.size();
            bottom << parents[k];
        }
        row.m_parents << qint16(nPlace);
    }

    m_nMaxLanes = std::max({m_nMaxLanes, int(m_lanes.size()) + 1, int(bottom.size())});
    m_lanes = bottom;
}

const CLogCommit &CLogModel::Commit(int nRow) const
{
    return m_commits[nRow];
}

int CLogModel::MaxLanes() const
{
    return m_nMaxLanes;
}

int CLogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_commits.size());
}

int CLogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : COL_COUNT;
}

QVariant CLogModel::data(const QModelIndex &index, int nRole) const
{
    const CLogCommit &commit = m_commits[index.row()];
    if ( nRole == Qt::FontRole && commit.m_bHead )
    {
        // As in TortoiseGit, the HEAD commit is bold.
        QFont font;
        font.setBold(true);
        return font;
    }
    if ( nRole != Qt::DisplayRole )
    {
        return {};
    }
    switch ( index.column() )
    {
    case COL_MESSAGE:
        return commit.m_sSubject;
    case COL_AUTHOR:
        return commit.m_sAuthor;
    case COL_DATE:
        return QDateTime::fromSecsSinceEpoch(commit.m_nTime).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    case COL_HASH:
        return QString::fromLatin1(commit.m_hash.left(10));
    }
    return {};
}

QVariant CLogModel::headerData(int nSection, Qt::Orientation nOrientation, int nRole) const
{
    if ( nOrientation != Qt::Horizontal || nRole != Qt::DisplayRole )
    {
        return {};
    }
    static const char *const titles[] = {"Graph", "Message", "Author", "Date", "SHA-1"};
    return tr(titles[nSection]);
}

void CLogFilter::SetText(const QString &sText)
{
    m_words.clear();
    m_notWords.clear();
    for (const QString &sWord : sText.split(QLatin1Char(' '), Qt::SkipEmptyParts))
    {
        if ( sWord.size() > 1 && sWord.startsWith(QLatin1Char('-')) )
        {
            m_notWords << sWord.mid(1);
            continue;
        }
        m_words << sWord;
    }
    invalidateFilter();
}

void CLogFilter::SetRange(const QDate &from, const QDate &to)
{
    m_from = from;
    m_to = to;
    invalidateFilter();
}

bool CLogFilter::IsActive() const
{
    return !m_words.isEmpty() || !m_notWords.isEmpty() || m_from.isValid() || m_to.isValid();
}

bool CLogFilter::filterAcceptsRow(int nSourceRow, const QModelIndex &/*sourceParent*/) const
{
    const CLogCommit &commit = static_cast<const CLogModel *>(sourceModel())->Commit(nSourceRow);
    const QDate date = QDateTime::fromSecsSinceEpoch(commit.m_nTime).date();
    if ( (m_from.isValid() && date < m_from) || (m_to.isValid() && date > m_to) )
    {
        return false;
    }

    QString sText = commit.m_sSubject + QLatin1Char('\n') + commit.m_sAuthor + QLatin1Char('\n') + QString::fromLatin1(commit.m_hash);
    for (const CRefLabel &label : commit.m_refs)
    {
        sText += QLatin1Char('\n') + label.m_sName;
    }
    const auto contains = [&sText](const QString &sWord) { return sText.contains(sWord, Qt::CaseInsensitive); };
    return std::all_of(m_words.cbegin(), m_words.cend(), contains) && std::none_of(m_notWords.cbegin(), m_notWords.cend(), contains);
}

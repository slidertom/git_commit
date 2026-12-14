#ifndef __LOG_MODEL_H__
#define __LOG_MODEL_H__
#pragma once

#include <QAbstractTableModel>
#include <QByteArray>
#include <QDate>
#include <QList>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>

// The kind of a ref label in the "Message" column. The colour of each kind is the colour of TortoiseGit.
enum class ERefKind
{
    CurrentBranch,
    LocalBranch,
    RemoteBranch,
    Tag,
    Other
};

class CRefLabel final
{
// Attributes
public:
    ERefKind m_nKind {ERefKind::Other};
    QString m_sName;
};

// The lines of the revision graph in one row. A row has a top edge and a bottom edge; the lines at the bottom edge
// of a row are the lines at the top edge of the next row. Each line waits for a commit further down.
class CGraphRow final
{
// Attributes
public:
    qint16 m_nColumn {0};     // the column of the commit, in the order of the top edge
    QList<qint16> m_through;  // for each line at the top edge: its place at the bottom edge, or -1 when it ends at the commit
    QList<qint16> m_parents;  // for each parent of the commit: its line at the bottom edge
    qint16 m_nLanes {0};      // the lanes that the row needs: the lines at its edges and the column of the commit
};

class CLogCommit final
{
// Attributes
public:
    QByteArray m_hash;
    int m_nParents {0};
    QString m_sAuthor;
    QString m_sEmail;
    qint64 m_nTime {0};       // author time, seconds since 1970
    QString m_sSubject;
    QList<CRefLabel> m_refs;
    bool m_bHead {false};
    CGraphRow m_graph;
};

// The revisions of the log, read from the output of "git log" while git writes it.
class CLogModel final : public QAbstractTableModel
{
    Q_OBJECT

// Construction/Destruction
public:
    enum EColumn
    {
        COL_GRAPH,
        COL_MESSAGE,
        COL_AUTHOR,
        COL_DATE,
        COL_HASH,
        COL_COUNT
    };

// Operations
public:
    // The format that Append() reads: "git log --decorate=full" with this format.
    static QString Format();

    // Removes all revisions. bFirstParent: the graph follows only the first parent of a merge.
    void Clear(bool bFirstParent);

    // Adds the complete records of the output of "git log".
    void Append(const QByteArray &records);

    const CLogCommit &Commit(int nRow) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int nRole = Qt::DisplayRole) const override;
    QVariant headerData(int nSection, Qt::Orientation nOrientation, int nRole = Qt::DisplayRole) const override;

private:
    void AddGraphRow(CLogCommit &commit, const QList<QByteArray> &parents);

// Attributes
private:
    QList<CLogCommit> m_commits;
    QList<QByteArray> m_lanes;  // the commits that the lines at the bottom edge of the last row wait for
    bool m_bFirstParent {false};
};

// The filter of the log: the search text and the date range, as in TortoiseGit.
class CLogFilter final : public QSortFilterProxyModel
{
    Q_OBJECT

// Operations
public:
    // Words of sText that must all be in the message, the author, the hash or a ref name. A word with "-" before it must not be there.
    void SetText(const QString &sText);
    void SetRange(const QDate &from, const QDate &to);
    bool IsActive() const;

protected:
    bool filterAcceptsRow(int nSourceRow, const QModelIndex &sourceParent) const override;

// Attributes
private:
    QStringList m_words;
    QStringList m_notWords;
    QDate m_from;  // invalid: no limit
    QDate m_to;    // invalid: no limit
};

#endif

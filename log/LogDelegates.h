#ifndef __LOG_DELEGATES_H__
#define __LOG_DELEGATES_H__
#pragma once

#include <QStyledItemDelegate>

#include "LogModel.h"

class CLogCommit;

// The commit of a row of the revision list, also through the filter.
const CLogCommit &CommitOf(const QModelIndex &index);

// Draws the revision graph, as TortoiseGit: a circle for a commit, a square for a merge.
class CGraphDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

// Construction/Destruction
public:
    using QStyledItemDelegate::QStyledItemDelegate;

// Operations
public:
    static int LaneWidth();
    void paint(QPainter *pPainter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

// Draws the ref labels in front of the subject, with the colours of TortoiseGit.
class CMessageDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

// Construction/Destruction
public:
    using QStyledItemDelegate::QStyledItemDelegate;

// Operations
public:
    // The kinds of labels that show ("View" menu).
    void SetShownKinds(const QList<ERefKind> &kinds);
    void paint(QPainter *pPainter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

// Attributes
private:
    QList<ERefKind> m_shownKinds {ERefKind::CurrentBranch, ERefKind::LocalBranch, ERefKind::RemoteBranch, ERefKind::Tag, ERefKind::Other};
};

#endif

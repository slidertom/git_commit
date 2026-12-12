#include "LogDelegates.h"

#include <QApplication>
#include <QPainter>
#include <QSortFilterProxyModel>

static const int LANE_WIDTH = 14;

const CLogCommit &CommitOf(const QModelIndex &index)
{
    // The view shows the model itself, or the filter when a filter is in use.
    if ( const auto *pFilter = qobject_cast<const QSortFilterProxyModel *>(index.model()) )
    {
        return static_cast<const CLogModel *>(pFilter->sourceModel())->Commit(pFilter->mapToSource(index).row());
    }
    return static_cast<const CLogModel *>(index.model())->Commit(index.row());
}

static QColor LaneColor(int nLane)
{
    static const QColor colors[] = {QColor(0, 120, 215), QColor(214, 39, 40), QColor(44, 160, 44), QColor(148, 103, 189),
        QColor(255, 127, 14), QColor(23, 190, 207), QColor(140, 86, 75), QColor(227, 119, 194)};
    return colors[nLane % int(std::size(colors))];
}

int CGraphDelegate::LaneWidth()
{
    return LANE_WIDTH;
}

void CGraphDelegate::paint(QPainter *pPainter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    QApplication::style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, pPainter, opt.widget);

    const CLogCommit &commit = CommitOf(index);
    const CGraphRow &row = commit.m_graph;
    const QRect &rect = option.rect;
    const auto x = [&rect](int nLane) { return qreal(rect.left() + LANE_WIDTH / 2 + nLane * LANE_WIDTH); };
    const qreal yTop = rect.top();
    const qreal yMid = rect.top() + rect.height() / 2.0;
    const qreal yBottom = rect.bottom() + 1;

    pPainter->save();
    pPainter->setClipRect(rect);
    pPainter->setRenderHint(QPainter::Antialiasing);
    for (qsizetype i = 0; i < row.m_through.size(); ++i)
    {
        const qint16 nPlace = row.m_through[i];
        if ( nPlace < 0 )
        {
            pPainter->setPen(QPen(LaneColor(row.m_nColumn), 2));
            pPainter->drawLine(QPointF(x(int(i)), yTop), QPointF(x(row.m_nColumn), yMid));
            continue;
        }
        pPainter->setPen(QPen(LaneColor(nPlace), 2));
        pPainter->drawLine(QPointF(x(int(i)), yTop), QPointF(x(nPlace), yBottom));
    }
    for (const qint16 nPlace : row.m_parents)
    {
        pPainter->setPen(QPen(LaneColor(nPlace), 2));
        pPainter->drawLine(QPointF(x(row.m_nColumn), yMid), QPointF(x(nPlace), yBottom));
    }

    pPainter->setPen(QPen(LaneColor(row.m_nColumn).darker(130), 1.5));
    pPainter->setBrush(commit.m_bHead ? QBrush(Qt::white) : QBrush(LaneColor(row.m_nColumn)));
    const QRectF dot(x(row.m_nColumn) - 4, yMid - 4, 8, 8);
    if ( commit.m_nParents > 1 )
    {
        pPainter->drawRect(dot);
    }
    else
    {
        pPainter->drawEllipse(dot);
    }
    pPainter->restore();
}

void CMessageDelegate::SetShownKinds(const QList<ERefKind> &kinds)
{
    m_shownKinds = kinds;
}

// Background and text colour of a label, as in TortoiseGit.
static void LabelColors(ERefKind nKind, QColor &background, QColor &text)
{
    text = Qt::black;
    switch ( nKind )
    {
    case ERefKind::CurrentBranch:
        background = QColor(180, 20, 20);
        text = Qt::white;
        break;
    case ERefKind::LocalBranch:
        background = QColor(130, 210, 120);
        break;
    case ERefKind::RemoteBranch:
        background = QColor(255, 205, 160);
        break;
    case ERefKind::Tag:
        background = QColor(250, 230, 90);
        break;
    case ERefKind::Other:
        background = QColor(200, 200, 200);
        break;
    }
}

void CMessageDelegate::paint(QPainter *pPainter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const CLogCommit &commit = CommitOf(index);

    // The labels go first; the subject takes the rest of the cell.
    const QString sSubject = opt.text;
    opt.text.clear();
    QStyle *pStyle = opt.widget ? opt.widget->style() : QApplication::style();
    pStyle->drawControl(QStyle::CE_ItemViewItem, &opt, pPainter, opt.widget);

    pPainter->save();
    pPainter->setFont(opt.font);
    const QFontMetrics metrics(opt.font);
    QRect rect = option.rect.adjusted(2, 0, -2, 0);
    for (const CRefLabel &label : commit.m_refs)
    {
        if ( !m_shownKinds.contains(label.m_nKind) || rect.width() <= 0 )
        {
            continue;
        }
        QColor background, text;
        LabelColors(label.m_nKind, background, text);
        const int nWidth = metrics.horizontalAdvance(label.m_sName) + 8;
        const QRectF box(rect.left(), rect.top() + 2, nWidth, rect.height() - 4);
        pPainter->setRenderHint(QPainter::Antialiasing);
        pPainter->setPen(background.darker(140));
        pPainter->setBrush(background);
        pPainter->drawRoundedRect(box, 3, 3);
        pPainter->setPen(text);
        pPainter->drawText(box, Qt::AlignCenter, label.m_sName);
        rect.setLeft(rect.left() + nWidth + 4);
    }
    const QPalette::ColorRole nRole = (option.state & QStyle::State_Selected) ? QPalette::HighlightedText : QPalette::Text;
    pPainter->setPen(opt.palette.color(nRole));
    pPainter->drawText(rect, Qt::AlignVCenter | Qt::AlignLeft, metrics.elidedText(sSubject, Qt::ElideRight, rect.width()));
    pPainter->restore();
}

#include "DiffView.h"

#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPainter>

#include "LinePainter.h"

CDiffView::CDiffView(const CDiffDocument &doc, int nIndex, QWidget &parent)
    : QWidget(&parent)
    , m_doc(doc)
    , m_nIndex(nIndex)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void CDiffView::SetSide(int nSide)
{
    m_nSide = nSide;
    update();
}

void CDiffView::SetTopRow(int nRow)
{
    m_nTopRow = nRow;
    update();
}

void CDiffView::SetScrollX(int nX)
{
    m_nScrollX = nX;
    update();
}

int CDiffView::VisibleRows() const
{
    return std::max(1, int(height() / m_doc.RowHeight()));
}

int CDiffView::TextWidth() const
{
    return std::max(0, int(width() - m_doc.GutterWidth() - TEXT_MARGIN));
}

CTextPos CDiffView::PosAt(const QPointF &point) const
{
    // Two empty files: an added empty file has no rows.
    if ( m_doc.m_rows.isEmpty() )
    {
        return {};
    }
    const int nRow = std::clamp(m_nTopRow + int(point.y() / m_doc.RowHeight()), 0, int(m_doc.m_rows.size()) - 1);
    const double dColumn = (point.x() - m_doc.GutterWidth() - TEXT_MARGIN + m_nScrollX) / m_doc.CharWidth();
    return {nRow, line_columns::CharAt(m_doc.Text(m_doc.m_rows[nRow], m_nSide), dColumn)};
}

void CDiffView::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const CLinePainter line(painter, m_doc);
    const double dRow = m_doc.RowHeight();
    const double dGutter = m_doc.GutterWidth();
    const double dTextX = dGutter + TEXT_MARGIN - m_nScrollX;
    const QRectF textRect(dGutter, 0, width() - dGutter, height());
    const bool bActive = m_doc.m_nActiveView == m_nIndex;
    const auto [first, last] = m_doc.Selection();

    painter.fillRect(rect(), m_doc.m_colors.m_normal);
    painter.fillRect(QRectF(0, 0, dGutter, height()), m_doc.m_colors.m_gutter);
    for (int i = 0; i * dRow < height() && m_nTopRow + i < m_doc.m_rows.size(); ++i)
    {
        const int nRow = m_nTopRow + i;
        const double dTop = i * dRow;
        const CViewRow &viewRow = m_doc.m_rows[nRow];
        if ( viewRow.m_nHidden > 0 )
        {
            line.PaintMarker(QRectF(0, dTop, width(), dRow), std::max(dTextX, dGutter + TEXT_MARGIN), viewRow.m_nHidden);
            continue;
        }
        const int nSide = m_doc.Side(viewRow, m_nSide);
        const CDiffRow &row = m_doc.m_model.m_rows[viewRow.m_nRow];
        const int nLine = row.m_nLine[nSide];
        painter.fillRect(QRectF(dGutter, dTop, width() - dGutter, dRow), m_doc.m_colors.Background(row.m_nState[nSide]));
        line.PaintGutter(QRectF(0, dTop, dGutter, dRow), nLine, row.m_nState[nSide]);
        if ( nLine < 0 )
        {
            continue;
        }
        CTextRange selection;
        if ( bActive && first.m_nRow <= nRow && nRow <= last.m_nRow )
        {
            selection.m_nStart = nRow == first.m_nRow ? first.m_nChar : 0;
            // A row before the last row of the selection also has its line end in the selection.
            const int nEnd = nRow == last.m_nRow ? last.m_nChar : int(m_doc.m_files[nSide].m_lines[nLine].size()) + 1;
            selection.m_nLength = nEnd - selection.m_nStart;
        }
        painter.save();
        painter.setClipRect(textRect);
        // The inline diff is a part of the two-pane view only, as in TortoiseGitMerge.
        line.PaintText(dTextX, dTop, nSide, nLine, row, m_nSide >= 0, selection);
        painter.restore();
    }

    const int nCaretRow = m_doc.m_caret.m_nRow - m_nTopRow;
    if ( bActive && hasFocus() && nCaretRow >= 0 && nCaretRow * dRow < height() && m_doc.m_caret.m_nRow < m_doc.m_rows.size() )
    {
        const QList<int> columns = line_columns::Columns(m_doc.Text(m_doc.m_rows[m_doc.m_caret.m_nRow], m_nSide));
        const double dX = dTextX + columns[std::min(qsizetype(m_doc.m_caret.m_nChar), columns.size() - 1)] * m_doc.CharWidth();
        painter.setClipRect(textRect);
        painter.setPen(m_doc.m_colors.m_text);
        painter.drawLine(QPointF(dX, nCaretRow * dRow), QPointF(dX, (nCaretRow + 1) * dRow - 1));
    }
}

void CDiffView::mousePressEvent(QMouseEvent *pEvent)
{
    if ( pEvent->button() == Qt::LeftButton )
    {
        emit pressed(m_nIndex, PosAt(pEvent->position()), (pEvent->modifiers() & Qt::ShiftModifier) != 0);
    }
}

void CDiffView::mouseMoveEvent(QMouseEvent *pEvent)
{
    const CTextPos pos = PosAt(pEvent->position());
    emit hovered(pos.m_nRow);
    if ( (pEvent->buttons() & Qt::LeftButton) != 0 )
    {
        emit dragged(m_nIndex, pos);
    }
}

void CDiffView::mouseDoubleClickEvent(QMouseEvent *pEvent)
{
    if ( pEvent->button() == Qt::LeftButton )
    {
        emit doubleClicked(m_nIndex, PosAt(pEvent->position()));
    }
}

void CDiffView::contextMenuEvent(QContextMenuEvent *pEvent)
{
    emit contextMenuWanted(pEvent->globalPos());
}
